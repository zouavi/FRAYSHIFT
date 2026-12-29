//! The command line itself: exit codes, the pinned hash and the printed rollback command.

use std::fs;
use std::path::Path;
use std::process::{Command, Output};
use tempfile::TempDir;

fn tool(args: &[&str]) -> (i32, String) {
    let Output {
        status,
        stdout,
        stderr,
    } = Command::new(env!("CARGO_BIN_EXE_rixe-integrity"))
        .args(args)
        .output()
        .unwrap();
    let text = String::from_utf8_lossy(&stdout) + String::from_utf8_lossy(&stderr);
    (status.code().unwrap(), text.into_owned())
}

struct Setup {
    dir: TempDir,
    pin: String,
}

impl Setup {
    fn new() -> Self {
        let dir = TempDir::new().unwrap();
        for folder in ["source", "install"] {
            fs::create_dir(dir.path().join(folder)).unwrap();
            fs::write(dir.path().join(folder).join("fps.exe"), "good").unwrap();
        }
        let mut s = Setup {
            dir,
            pin: String::new(),
        };
        let (source, manifest) = (s.path("source"), s.path("m.json"));
        let (code, text) = tool(&["manifest", &source, "--version", "1.0.0", "-o", &manifest]);
        assert_eq!(code, 0, "{text}");
        s.pin = text
            .rsplit("sha256: ")
            .next()
            .unwrap()
            .trim_end()
            .to_string();
        fs::write(s.dir.path().join("install/fps.exe"), "bad!").unwrap();
        s
    }

    fn path(&self, name: &str) -> String {
        self.dir.path().join(name).display().to_string()
    }

    fn installed(&self) -> String {
        fs::read_to_string(self.dir.path().join("install/fps.exe")).unwrap()
    }

    fn repair(&self, more: &[&str]) -> (i32, String) {
        let (install, manifest, source) = (
            self.path("install"),
            self.path("m.json"),
            self.path("source"),
        );
        let mut args = vec!["repair", &install, &manifest, "--source", &source];
        args.extend(more);
        tool(&args)
    }
}

#[test]
fn a_repair_needs_the_right_pinned_hash() {
    let s = Setup::new();
    let (code, text) = s.repair(&["--apply"]);
    assert_eq!(code, 2);
    assert!(text.contains("--apply needs --manifest-sha256"), "{text}");
    // An option typed without its value is an error, never "no pin".
    assert_eq!(s.repair(&["--apply", "--manifest-sha256"]).0, 2);
    assert_eq!(s.repair(&["--manifest-sha256", "--apply"]).0, 2);
    assert_eq!(s.repair(&["--manifest-sha256", ""]).0, 2);
    let (code, text) = s.repair(&["--apply", "--manifest-sha256", &"0".repeat(64)]);
    assert_eq!(code, 2);
    assert!(text.contains("refusing to trust it"), "{text}");
    let (install, manifest) = (s.path("install"), s.path("m.json"));
    assert_eq!(
        tool(&["verify", &install, &manifest, "--manifest-sha256"]).0,
        2
    );
    assert_eq!(s.installed(), "bad!");
    assert!(!Path::new(&s.path("install/Saved")).exists());
}

#[test]
fn a_damaged_or_incomplete_manifest_is_refused() {
    let s = Setup::new();
    let whole = fs::read_to_string(s.path("m.json")).unwrap();
    for text in ["", "{}", &whole[..whole.len() / 2]] {
        fs::write(s.path("m.json"), text).unwrap();
        assert_eq!(s.repair(&[]).0, 2, "accepted {text:?}");
    }
    fs::remove_file(s.path("m.json")).unwrap();
    assert_eq!(s.repair(&[]).0, 2);
    assert_eq!(s.installed(), "bad!");
}

#[test]
fn dry_run_repair_and_the_printed_rollback_command() {
    let s = Setup::new();
    let (code, text) = s.repair(&[]);
    assert_eq!(code, 1);
    assert!(text.contains("dry run"), "{text}");
    assert_eq!(s.installed(), "bad!");

    let (code, text) = s.repair(&["--apply", "--manifest-sha256", &s.pin]);
    assert_eq!(code, 0, "{text}");
    assert_eq!(s.installed(), "good");
    let command = text
        .lines()
        .find_map(|l| l.trim().strip_prefix("rixe-integrity "))
        .expect("the rollback command is printed");
    // Quoted parts are paths; the rest is split on spaces.
    let args: Vec<&str> = command
        .split('"')
        .enumerate()
        .flat_map(|(i, part)| match i % 2 {
            1 => vec![part],
            _ => part.split_whitespace().collect(),
        })
        .collect();
    let (code, text) = tool(&args);
    assert_eq!(code, 0, "{text}");
    assert_eq!(s.installed(), "bad!");
}

#[test]
fn diff_expand_and_repair_update_an_install() {
    let dir = TempDir::new().unwrap();
    let p = |name: &str| dir.path().join(name).display().to_string();
    // Long enough for the patch to refer to the old file instead of holding the new one.
    let one: String = (0..3000).map(|i| format!("{} ", i * 7919)).collect();
    let two = one.clone() + "and more";
    for (folder, text) in [("old", &one), ("install", &one), ("new", &two)] {
        fs::create_dir(p(folder)).unwrap();
        fs::write(dir.path().join(folder).join("fps.exe"), text).unwrap();
        fs::write(dir.path().join(folder).join("same.dll"), "same").unwrap();
    }
    let (code, text) = tool(&["diff", &p("old"), &p("new"), &p("patch"), "--version", "2"]);
    assert_eq!(code, 0, "{text}");
    let pin = text.rsplit("sha256: ").next().unwrap().trim_end();
    let expand = |staging: &str, pin: &str| {
        let (install, patch) = (p("install"), p("patch"));
        tool(&[
            "expand",
            &install,
            &patch,
            staging,
            "--manifest-sha256",
            pin,
        ])
    };
    // The pin is required, and a wrong one writes nothing.
    assert_eq!(tool(&["expand", &p("install"), &p("patch"), &p("s")]).0, 2);
    assert_eq!(expand(&p("s"), &"0".repeat(64)).0, 2);
    assert!(!dir.path().join("s").exists());

    let (code, text) = expand(&p("s"), pin);
    assert_eq!(code, 0, "{text}");
    let exe = dir.path().join("install/fps.exe");
    assert_eq!(fs::read_to_string(&exe).unwrap(), one);
    // Run the printed command exactly as a player would copy it.
    let line = text.lines().last().unwrap();
    let args: Vec<&str> = line
        .split('"')
        .flat_map(|part| match part.contains(['\\', '/']) {
            true => vec![part],
            false => part.split_whitespace().collect(),
        })
        .skip(1)
        .collect();
    let (code, text) = tool(&args);
    assert_eq!(code, 0, "{text}");
    assert_eq!(fs::read_to_string(&exe).unwrap(), two);

    // Another base: nothing to install, and the exit code says so.
    fs::write(&exe, "other").unwrap();
    let (code, text) = expand(&p("t"), pin);
    assert_eq!(code, 1, "{text}");
    assert!(text.contains("full copy"), "{text}");
}

#[test]
fn verify_zip_refuses_a_file_that_is_not_a_zip() {
    let s = Setup::new();
    let file = s.path("source") + "/fps.exe";
    let (code, text) = tool(&["verify-zip", &file, &s.path("m.json")]);
    assert_eq!(code, 2, "{text}");
}

/// Killed at any moment, a repair leaves each file whole (old or new), and the next one ends it.
#[test]
fn a_repair_killed_at_any_moment_can_be_run_again() {
    const FILES: usize = 12;
    let old = |i: usize| vec![i as u8; 200_000];
    let new = |i: usize| vec![i as u8 ^ 0xA5; 200_000];
    let dir = TempDir::new().unwrap();
    let p = |name: &str| dir.path().join(name).display().to_string();
    fs::create_dir(p("source")).unwrap();
    for i in 0..FILES {
        fs::write(dir.path().join(format!("source/{i}.pak")), new(i)).unwrap();
    }
    let (code, text) = tool(&[
        "manifest",
        &p("source"),
        "--version",
        "2",
        "-o",
        &p("m.json"),
    ]);
    assert_eq!(code, 0, "{text}");
    let pin = text.rsplit("sha256: ").next().unwrap().trim_end();

    let mut partial = 0;
    for round in 0..FILES {
        let install = dir.path().join(format!("install{round}"));
        fs::create_dir_all(install.join("Saved")).unwrap();
        fs::write(install.join("Saved/career.json"), "mine").unwrap();
        for i in 0..FILES {
            fs::write(install.join(format!("{i}.pak")), old(i)).unwrap();
        }
        let (target, manifest, source) = (install.display().to_string(), p("m.json"), p("source"));
        let args = [
            "repair",
            &target,
            &manifest,
            "--source",
            &source,
            "--apply",
            "--manifest-sha256",
            pin,
        ];
        let is_new = |i: usize| fs::read(install.join(format!("{i}.pak"))).unwrap() == new(i);
        let mut child = Command::new(env!("CARGO_BIN_EXE_rixe-integrity"))
            .args(args)
            .stdout(std::process::Stdio::null())
            .spawn()
            .unwrap();
        // Kill once this many files are replaced, so the moment does not depend on the PC's speed.
        let count = || {
            (0..FILES)
                .filter(|i| {
                    fs::read(install.join(format!("{i}.pak"))).is_ok_and(|data| data == new(*i))
                })
                .count()
        };
        while count() < round && child.try_wait().unwrap().is_none() {}
        let _ = child.kill();
        child.wait().unwrap();

        let done = (0..FILES).filter(|i| is_new(*i)).count();
        for i in 0..FILES {
            let data = fs::read(install.join(format!("{i}.pak"))).unwrap();
            assert!(
                data == old(i) || data == new(i),
                "round {round}: {i}.pak is torn"
            );
        }
        partial += usize::from(done > 0 && done < FILES);

        let (code, text) = tool(&args);
        assert_eq!(code, 0, "round {round}: {text}");
        assert_eq!(count(), FILES, "round {round}");
        assert_eq!(
            fs::read(install.join("Saved/career.json")).unwrap(),
            b"mine"
        );
        let left = fs::read_dir(&install).unwrap().count();
        assert_eq!(left, FILES + 1, "round {round}: a temporary file stays");
    }
    // Otherwise the kills came too early or too late, and this test proved nothing.
    assert!(
        partial >= 4,
        "only {partial} repairs were really cut in the middle"
    );
}
