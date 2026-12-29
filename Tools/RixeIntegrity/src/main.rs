use rixe_integrity::archive::verify_zip;
use rixe_integrity::patch::{self, ExpandReport, MANIFEST_NAME};
use rixe_integrity::repair::{self, Options, RepairReport};
use rixe_integrity::{
    DEFAULT_LOCAL_DIRS, Manifest, Report, build_manifest, manifest_to_json, parse_manifest,
    sha256_of_file, verify,
};
use sha2::{Digest, Sha256};
use std::path::{Path, PathBuf};
use std::process::ExitCode;

const USAGE: &str =
    "rixe-integrity: integrity check and targeted repair of a RIXE install or release folder

USAGE
  rixe-integrity manifest DIR --version V [-o FILE]
      Hash every file in DIR. Fails if DIR holds private, development-only or
      symlinked paths. Prints to stdout unless -o is given.
  rixe-integrity verify DIR MANIFEST [--manifest-sha256 HEX] [--local-dir NAME]... [--json]
      Compare DIR with MANIFEST. Read-only: never writes, repairs or deletes anything.
      --manifest-sha256 pins the manifest to a trusted hash (manifests are not signed yet).
      Player data folders (default: Saved) are ignored; add more with --local-dir.
  rixe-integrity verify-zip ZIP MANIFEST [--manifest-sha256 HEX] [--json]
      Compare the files inside a release ZIP with MANIFEST, without extracting anything.
  rixe-integrity repair DIR MANIFEST --source SRC [--apply] [--manifest-sha256 HEX]
                        [--local-dir NAME]... [--backup-dir PATH] [--json]
      --apply needs --manifest-sha256: the hash must come from a source you trust, not from
      the same place as the files.
      Replace only the missing, wrong-size or corrupted files listed in MANIFEST, copying
      them from SRC: a separate folder on this machine that holds a known-good copy of the
      same version (for example an extracted official release). There is no network access.
      Without --apply it only shows what would be done and writes nothing.
      Each copy is checked against the manifest before and after it is written, then
      swapped in with one rename. The damaged file is kept under the backup folder
      (default DIR/Saved/RepairBackups) and is never deleted by this tool. A rollback manifest
      is written beside it, and the command that puts the old files back is printed.
      Unknown files, player data folders and symbolic links are never touched.
      To update to a newer version, give the new version's manifest and folder: changed and
      new files are replaced or added, unchanged files are not rewritten, and files the new
      version no longer has stay in place and are listed as unknown.
  rixe-integrity diff OLD NEW PATCH --version V
      Write to the new folder PATCH what is needed to go from the release in OLD to the one
      in NEW: the manifest of NEW, and each changed file compressed against its old copy.
  rixe-integrity expand DIR PATCH STAGING --manifest-sha256 HEX [--local-dir NAME]... [--json]
      Rebuild the changed files from the install in DIR and PATCH, into the new folder
      STAGING. DIR is only read. When every file is rebuilt, the repair command that installs
      them is printed. A file that is damaged or from another version needs a full copy.

EXIT CODES  manifest, verify, verify-zip: 0 clean  1 anomalies found  2 usage or input error
            diff: 0 written  2 error
            expand: 0 every needed file rebuilt  1 a full copy is needed  2 error
            repair: 0 no damaged file left  1 damaged files remain or would be repaired  2 error";

/// The value after an option. A missing one is an error: a pin that was typed but not
/// given must never be ignored.
fn value(it: &mut std::slice::Iter<String>, option: &str) -> Result<String, String> {
    match it.next() {
        Some(v) if !v.is_empty() && !v.starts_with("--") => Ok(v.clone()),
        _ => Err(format!("{option} needs a value")),
    }
}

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

fn print_pairs(title: &str, items: &[(String, String)]) {
    if items.is_empty() {
        return;
    }
    println!("{title} ({}):", items.len());
    for (path, why) in items.iter().take(50) {
        println!("  {path}: {why}");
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
        Some("verify-zip") => cmd_verify_zip(&args[1..]),
        Some("repair") => cmd_repair(&args[1..]),
        Some("diff") => cmd_diff(&args[1..]),
        Some("expand") => cmd_expand(&args[1..]),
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
            "--version" => match value(&mut it, a) {
                Ok(v) => version = Some(v),
                Err(e) => return fail(&e),
            },
            "-o" => match value(&mut it, a) {
                Ok(v) => out = Some(PathBuf::from(v)),
                Err(e) => return fail(&e),
            },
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

/// Read the manifest once, check the optional pinned hash on those exact bytes, then parse them.
fn load_manifest(path: &Path, pin: Option<&str>) -> Result<Manifest, String> {
    let bytes = std::fs::read(path).map_err(|e| format!("cannot read manifest: {e}"))?;
    if let Some(expected) = pin {
        let actual: String = Sha256::digest(&bytes)
            .iter()
            .map(|b| format!("{b:02x}"))
            .collect();
        if !actual.eq_ignore_ascii_case(expected) {
            return Err(format!(
                "manifest sha256 is {actual}, expected {expected}: refusing to trust it"
            ));
        }
    }
    let text = String::from_utf8(bytes).map_err(|_| "manifest is not valid UTF-8".to_string())?;
    parse_manifest(&text)
}

#[derive(Default)]
struct CommonArgs {
    positional: Vec<PathBuf>,
    pin: Option<String>,
    json: bool,
    local: Vec<String>,
    source: Option<PathBuf>,
    backup: Option<PathBuf>,
    apply: bool,
}

/// Shared option parsing; `repair_flags` allows --source, --backup-dir and --apply.
fn parse_common(args: &[String], repair_flags: bool) -> Result<CommonArgs, String> {
    let mut c = CommonArgs {
        local: DEFAULT_LOCAL_DIRS.iter().map(|s| s.to_string()).collect(),
        ..CommonArgs::default()
    };
    let mut it = args.iter();
    while let Some(a) = it.next() {
        match a.as_str() {
            "--manifest-sha256" => c.pin = Some(value(&mut it, a)?),
            "--local-dir" => c.local.push(value(&mut it, a)?),
            "--json" => c.json = true,
            "--source" if repair_flags => c.source = Some(value(&mut it, a)?.into()),
            "--backup-dir" if repair_flags => c.backup = Some(value(&mut it, a)?.into()),
            "--apply" if repair_flags => c.apply = true,
            _ if !a.starts_with('-') => c.positional.push(PathBuf::from(a)),
            _ => return Err(format!("unexpected argument {a:?}\n{USAGE}")),
        }
    }
    Ok(c)
}

fn cmd_verify(args: &[String]) -> ExitCode {
    compare(args, "verify needs DIR and MANIFEST", verify)
}

fn cmd_verify_zip(args: &[String]) -> ExitCode {
    // A release ZIP has no player data to ignore.
    compare(args, "verify-zip needs ZIP and MANIFEST", |zip, m, _| {
        verify_zip(zip, m)
    })
}

fn compare(
    args: &[String],
    usage: &str,
    check: impl Fn(&Path, &Manifest, &[String]) -> Result<Report, String>,
) -> ExitCode {
    let c = match parse_common(args, false) {
        Ok(c) => c,
        Err(e) => return fail(&e),
    };
    let [dir, manifest_path] = c.positional.as_slice() else {
        return fail(&format!("{usage}\n{USAGE}"));
    };
    let manifest = match load_manifest(manifest_path, c.pin.as_deref()) {
        Ok(m) => m,
        Err(e) => return fail(&e),
    };
    let report = match check(dir, &manifest, &c.local) {
        Ok(r) => r,
        Err(e) => return fail(&e),
    };
    if c.json {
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

fn megabytes(bytes: u64) -> String {
    format!("{:.1} MB", bytes as f64 / 1_000_000.0)
}

fn print_repair(root: &Path, version: &str, r: &RepairReport) {
    println!("Manifest version {version}");
    if r.applied {
        println!("Mode: repair applied.");
    } else {
        println!("Mode: dry run. Nothing was written. Add --apply to repair.");
    }
    print_section(
        &format!("Would repair, {} to copy", megabytes(r.planned_bytes)),
        &r.planned,
    );
    print_section("Repaired", &r.repaired);
    print_pairs(
        "Could not repair (the original file is untouched)",
        &r.failed,
    );
    print_pairs("Skipped, needs a manual action", &r.skipped);
    if let Some(dir) = &r.backup_dir {
        println!(
            "Replaced files are kept in {} (this tool never deletes them).",
            dir.display()
        );
    }
    if let (Some(back), Some(dir)) = (&r.rollback, &r.backup_dir) {
        println!(
            "To put them back:\n  rixe-integrity repair \"{}\" \"{}\" --source \"{}\" --manifest-sha256 {} --apply",
            root.display(),
            back.manifest.display(),
            dir.display(),
            back.sha256
        );
        print_section("Added files, which that command leaves in place", &r.added);
    }
    let a = &r.after;
    println!(
        "Install now: {} files checked, {} ok, {} damaged, {} unknown kept, {} private, {} player files ignored.",
        a.checked,
        a.ok,
        repair::damaged(a),
        a.unknown.len(),
        a.private.len(),
        a.local_ignored
    );
    if r.is_complete() {
        println!("Result: no damaged file left.");
    } else if r.applied {
        println!("Result: some damaged files remain. See the lists above.");
    } else {
        println!("Result: damaged files found.");
    }
}

fn cmd_repair(args: &[String]) -> ExitCode {
    let c = match parse_common(args, true) {
        Ok(c) => c,
        Err(e) => return fail(&e),
    };
    let ([dir, manifest_path], Some(source)) = (c.positional.as_slice(), c.source.as_deref())
    else {
        return fail(&format!(
            "repair needs DIR, MANIFEST and --source SRC\n{USAGE}"
        ));
    };
    if c.apply && c.pin.is_none() {
        return fail(
            "--apply needs --manifest-sha256 HEX: manifests are not signed, so the hash from a \
             trusted source is what proves this one is the right one",
        );
    }
    let manifest = match load_manifest(manifest_path, c.pin.as_deref()) {
        Ok(m) => m,
        Err(e) => return fail(&e),
    };
    let mut opts = Options::new(dir, c.apply);
    if let Some(backup) = &c.backup {
        opts.backup_root = backup.clone();
    }
    let report = match repair::repair(dir, &manifest, source, &c.local, &opts) {
        Ok(r) => r,
        Err(e) => return fail(&e),
    };
    if c.json {
        println!(
            "{}",
            serde_json::to_string_pretty(&report.to_json()).expect("report serialises")
        );
    } else {
        print_repair(dir, &manifest.version, &report);
    }
    if report.is_complete() {
        ExitCode::SUCCESS
    } else {
        ExitCode::from(1)
    }
}

fn cmd_diff(args: &[String]) -> ExitCode {
    let (mut dirs, mut version) = (Vec::new(), None);
    let mut it = args.iter();
    while let Some(a) = it.next() {
        match a.as_str() {
            "--version" => match value(&mut it, a) {
                Ok(v) => version = Some(v),
                Err(e) => return fail(&e),
            },
            _ if !a.starts_with('-') => dirs.push(PathBuf::from(a)),
            _ => return fail(&format!("unexpected argument {a:?}\n{USAGE}")),
        }
    }
    let ([old, new, out], Some(version)) = (dirs.as_slice(), version) else {
        return fail(&format!(
            "diff needs OLD, NEW, PATCH and --version\n{USAGE}"
        ));
    };
    let r = match patch::make(old, new, out, &version) {
        Ok(r) => r,
        Err(e) => return fail(&e),
    };
    println!(
        "{} files unchanged, {} in the patch, {}.",
        r.unchanged,
        r.written.len(),
        megabytes(r.patch_bytes())
    );
    for (path, bytes) in &r.written {
        println!("  {path}: {}", megabytes(*bytes));
    }
    print_section(
        "No longer in the new release (kept in an install)",
        &r.dropped,
    );
    println!("manifest sha256: {}", r.manifest_sha256);
    ExitCode::SUCCESS
}

fn print_expand(dir: &Path, manifest: &Path, staging: &Path, pin: &str, r: &ExpandReport) {
    println!(
        "{} files already up to date, {} rebuilt.",
        r.up_to_date,
        r.rebuilt.len()
    );
    print_section("Rebuilt", &r.rebuilt);
    print_pairs("Not rebuilt", &r.failed);
    if !r.failed.is_empty() {
        println!("Result: use a full copy of the new release as the repair source.");
    } else if r.rebuilt.is_empty() {
        println!("Result: nothing to install.");
    } else {
        println!(
            "Result: complete. The install was not changed. To install:\n  rixe-integrity repair \"{}\" \"{}\" --source \"{}\" --manifest-sha256 {pin} --apply",
            dir.display(),
            manifest.display(),
            staging.display()
        );
    }
}

fn cmd_expand(args: &[String]) -> ExitCode {
    let c = match parse_common(args, false) {
        Ok(c) => c,
        Err(e) => return fail(&e),
    };
    let ([dir, patch_dir, staging], Some(pin)) = (c.positional.as_slice(), c.pin.as_deref()) else {
        return fail(&format!(
            "expand needs DIR, PATCH, STAGING and --manifest-sha256 HEX\n{USAGE}"
        ));
    };
    let manifest_path = patch_dir.join(MANIFEST_NAME);
    let manifest = match load_manifest(&manifest_path, Some(pin)) {
        Ok(m) => m,
        Err(e) => return fail(&e),
    };
    let r = match patch::expand(dir, patch_dir, &manifest, staging, &c.local) {
        Ok(r) => r,
        Err(e) => return fail(&e),
    };
    if c.json {
        println!(
            "{}",
            serde_json::to_string_pretty(&r.to_json()).expect("report serialises")
        );
    } else {
        print_expand(dir, &manifest_path, staging, pin, &r);
    }
    if r.failed.is_empty() {
        ExitCode::SUCCESS
    } else {
        ExitCode::from(1)
    }
}
