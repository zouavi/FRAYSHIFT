use rixe_integrity::{
    DEFAULT_LOCAL_DIRS, Report, build_manifest, manifest_to_json, parse_manifest, sha256_of_file,
    verify,
};
use std::path::PathBuf;
use std::process::ExitCode;

const USAGE: &str = "rixe-integrity: read-only integrity check of a RIXE install or release folder

USAGE
  rixe-integrity manifest DIR --version V [-o FILE]
      Hash every file in DIR. Fails if DIR holds private, development-only or
      symlinked paths. Prints to stdout unless -o is given.
  rixe-integrity verify DIR MANIFEST [--manifest-sha256 HEX] [--local-dir NAME]... [--json]
      Compare DIR with MANIFEST. Never writes, repairs or deletes anything.
      --manifest-sha256 pins the manifest to a trusted hash (manifests are not signed yet).
      Player data folders (default: Saved) are ignored; add more with --local-dir.

EXIT CODES  0 clean   1 anomalies found   2 usage or input error";

fn fail(msg: &str) -> ExitCode {
    eprintln!("error: {msg}");
    ExitCode::from(2)
}

fn print_section(title: &str, items: &[String]) {
    if items.is_empty() {
        return;
    }
    println!("{title} ({}):", items.len());
    for i in items.iter().take(50) {
        println!("  {i}");
    }
    if items.len() > 50 {
        println!(
            "  ... and {} more (use --json for the full list)",
            items.len() - 50
        );
    }
}

fn print_report(r: &Report) {
    println!(
        "Checked {} files: {} ok, {} anomalies, {} player files ignored.",
        r.checked,
        r.ok,
        r.anomalies(),
        r.local_ignored
    );
    print_section("Missing", &r.missing);
    print_section("Wrong size", &r.size_mismatch);
    print_section("Corrupted or modified", &r.hash_mismatch);
    print_section("Unreadable", &r.unreadable);
    print_section("Unknown files (kept, not deleted)", &r.unknown);
    print_section("Private or development-only files", &r.private);
    print_section("Symbolic links", &r.symlinks);
    if r.is_clean() {
        println!("Result: clean.");
    } else {
        println!("Result: anomalies found. Diagnostic only, nothing was changed.");
    }
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match args.first().map(String::as_str) {
        Some("manifest") => cmd_manifest(&args[1..]),
        Some("verify") => cmd_verify(&args[1..]),
        Some("-h" | "--help" | "help") => {
            println!("{USAGE}");
            ExitCode::SUCCESS
        }
        _ => {
            eprintln!("{USAGE}");
            ExitCode::from(2)
        }
    }
}

fn cmd_manifest(args: &[String]) -> ExitCode {
    let (mut dir, mut version, mut out) = (None, None, None);
    let mut it = args.iter();
    while let Some(a) = it.next() {
        match a.as_str() {
            "--version" => version = it.next().cloned(),
            "-o" => out = it.next().map(PathBuf::from),
            _ if dir.is_none() && !a.starts_with('-') => dir = Some(PathBuf::from(a)),
            _ => return fail(&format!("unexpected argument {a:?}\n{USAGE}")),
        }
    }
    let (Some(dir), Some(version)) = (dir, version) else {
        return fail(&format!("manifest needs DIR and --version\n{USAGE}"));
    };
    let manifest = match build_manifest(&dir, &version) {
        Ok(m) => m,
        Err(e) => return fail(&format!("not a clean release folder:\n{e}")),
    };
    let text = manifest_to_json(&manifest);
    match out {
        Some(path) => {
            if path.starts_with(&dir) {
                return fail("write the manifest outside DIR so it does not list itself");
            }
            if let Err(e) = std::fs::write(&path, text) {
                return fail(&format!("cannot write {}: {e}", path.display()));
            }
            match sha256_of_file(&path) {
                Ok(h) => println!(
                    "Wrote {} files to {}\nmanifest sha256: {h}",
                    manifest.files.len(),
                    path.display()
                ),
                Err(e) => return fail(&format!("cannot hash manifest: {e}")),
            }
        }
        None => print!("{text}"),
    }
    ExitCode::SUCCESS
}

fn cmd_verify(args: &[String]) -> ExitCode {
    let (mut positional, mut pin, mut json) = (Vec::new(), None, false);
    let mut local: Vec<String> = DEFAULT_LOCAL_DIRS.iter().map(|s| s.to_string()).collect();
    let mut it = args.iter();
    while let Some(a) = it.next() {
        match a.as_str() {
            "--manifest-sha256" => pin = it.next().cloned(),
            "--local-dir" => match it.next() {
                Some(n) => local.push(n.clone()),
                None => return fail("--local-dir needs a name"),
            },
            "--json" => json = true,
            _ if !a.starts_with('-') => positional.push(PathBuf::from(a)),
            _ => return fail(&format!("unexpected argument {a:?}\n{USAGE}")),
        }
    }
    let [dir, manifest_path] = positional.as_slice() else {
        return fail(&format!("verify needs DIR and MANIFEST\n{USAGE}"));
    };
    if let Some(expected) = pin {
        match sha256_of_file(manifest_path) {
            Ok(h) if h.eq_ignore_ascii_case(&expected) => {}
            Ok(h) => {
                return fail(&format!(
                    "manifest sha256 is {h}, expected {expected}: refusing to trust it"
                ));
            }
            Err(e) => return fail(&format!("cannot read manifest: {e}")),
        }
    }
    let text = match std::fs::read_to_string(manifest_path) {
        Ok(t) => t,
        Err(e) => return fail(&format!("cannot read manifest: {e}")),
    };
    let manifest = match parse_manifest(&text) {
        Ok(m) => m,
        Err(e) => return fail(&e),
    };
    let report = match verify(dir, &manifest, &local) {
        Ok(r) => r,
        Err(e) => return fail(&e),
    };
    if json {
        println!(
            "{}",
            serde_json::to_string_pretty(&report.to_json()).expect("report serialises")
        );
    } else {
        println!("Manifest version {}", manifest.version);
        print_report(&report);
    }
    if report.is_clean() {
        ExitCode::SUCCESS
    } else {
        ExitCode::from(1)
    }
}
