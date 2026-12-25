//! Targeted repair of an install from a local, known-good copy (spec 44.1, 66).
//!
//! Only files the manifest lists as missing, wrong-sized or corrupted are
//! replaced. The copy comes from a folder the player points to (for example an
//! extracted official release): this tool has no network code. Each file is
//! handled on its own, in this order:
//!
//! 1. the source copy is checked against the manifest (size, then SHA-256);
//! 2. it is written next to the target as a temporary file and checked again;
//! 3. the damaged file is kept as a backup (hard link, or a copy if that fails);
//! 4. the temporary file is renamed over the target in one step.
//!
//! A file is therefore always either the old one or the verified new one, and
//! an interruption leaves at most a temporary file that the next run reuses.
//! Nothing is written unless `Options::apply` is set. Unknown files, player data
//! folders and symbolic links are never touched, and nothing is ever deleted.

use super::{Entry, Manifest, Report, hash_file, is_local, key, scan, verify};
use serde_json::{Value, json};
use std::collections::{BTreeMap, BTreeSet};
use std::fs::{self, File, OpenOptions};
use std::io;
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

/// Suffix of the temporary file written next to a target. Reused by the next run.
pub const TEMP_SUFFIX: &str = ".rixe-repair.tmp";
/// Where replaced files are kept by default (inside the ignored player data folder).
pub const DEFAULT_BACKUP_DIR: &str = "Saved/RepairBackups";

#[derive(Debug, Clone)]
pub struct Options {
    /// Without this, nothing is written: the report only lists what would be repaired.
    pub apply: bool,
    /// Replaced files are kept under `backup_root/repair-<unix time>/<path>`.
    pub backup_root: PathBuf,
}

impl Options {
    pub fn new(root: &Path, apply: bool) -> Self {
        Self {
            apply,
            backup_root: root.join(DEFAULT_BACKUP_DIR),
        }
    }
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct RepairReport {
    pub applied: bool,
    /// Dry run only: files that would be replaced, with a verified source copy.
    pub planned: Vec<String>,
    pub planned_bytes: u64,
    pub repaired: Vec<String>,
    /// Attempted and rolled back: the original file is untouched.
    pub failed: Vec<(String, String)>,
    /// Not attempted, with the reason; these need a manual action.
    pub skipped: Vec<(String, String)>,
    /// Where the replaced files were kept. Never deleted by this tool.
    pub backup_dir: Option<PathBuf>,
    /// State of the install when the command ended (re-verified after a real repair).
    pub after: Report,
}

/// Files that are missing, wrong-sized, corrupted or unreadable.
pub fn damaged(r: &Report) -> usize {
    r.missing.len() + r.size_mismatch.len() + r.hash_mismatch.len() + r.unreadable.len()
}

impl RepairReport {
    /// No damaged file is left. Unknown or private files do not count: they are
    /// reported by `verify` and are never repaired or removed.
    pub fn is_complete(&self) -> bool {
        damaged(&self.after) == 0
    }

    pub fn to_json(&self) -> Value {
        let pairs = |v: &[(String, String)]| -> Vec<Value> {
            v.iter()
                .map(|(p, why)| json!({"path": p, "reason": why}))
                .collect()
        };
        json!({
            "applied": self.applied,
            "complete": self.is_complete(),
            "planned": self.planned,
            "planned_bytes": self.planned_bytes,
            "repaired": self.repaired,
            "failed": pairs(&self.failed),
            "skipped": pairs(&self.skipped),
            "backup_dir": self.backup_dir.as_ref().map(|p| p.display().to_string()),
            "after": self.after.to_json(),
        })
    }
}

fn temp_path(target: &Path) -> PathBuf {
    let mut name = target.file_name().unwrap_or_default().to_os_string();
    name.push(TEMP_SUFFIX);
    target.with_file_name(name)
}

/// The two folders must be separate: a repair must never read from the folder it writes to.
fn check_folders(root: &Path, source: &Path) -> Result<(), String> {
    let canon = |p: &Path, what: &str| {
        fs::canonicalize(p)
            .map_err(|e| format!("cannot read the {what} folder {}: {e}", p.display()))
    };
    let (r, s) = (canon(root, "install")?, canon(source, "source")?);
    if !r.is_dir() || !s.is_dir() {
        return Err("the install and source paths must both be folders".to_string());
    }
    if r == s || r.starts_with(&s) || s.starts_with(&r) {
        return Err(
            "the source folder and the install folder must be separate, not inside each other"
                .to_string(),
        );
    }
    Ok(())
}

/// True if any part of `rel`, below `root`, is a symbolic link. Writing through one
/// could reach outside the install folder.
fn has_symlink_in_path(root: &Path, rel: &str) -> bool {
    let mut p = root.to_path_buf();
    for part in rel.split('/') {
        p.push(part);
        match fs::symlink_metadata(&p) {
            Ok(m) if m.file_type().is_symlink() => return true,
            Ok(_) => {}
            Err(_) => return false, // nothing deeper exists yet
        }
    }
    false
}

struct Run<'a> {
    root: &'a Path,
    source: &'a Path,
    backup_root: &'a Path,
    run_id: String,
    backup_dir: Option<PathBuf>,
}

impl Run<'_> {
    /// Replace one file. On any error the original file is left exactly as it was.
    fn replace_one(&mut self, rel: &str, entry: &Entry) -> Result<(), String> {
        let src = self.source.join(&entry.path);
        let target = self.root.join(rel);
        let parent = target.parent().ok_or("the file has no parent folder")?;
        fs::create_dir_all(parent).map_err(|e| format!("cannot create the folder: {e}"))?;

        let temp = temp_path(&target);
        if fs::symlink_metadata(&temp).is_ok_and(|m| !m.is_file()) {
            return Err("the temporary file name is already used by something else".to_string());
        }
        let discard = |why: String| {
            let _ = fs::remove_file(&temp);
            why
        };

        let write = || -> io::Result<()> {
            let mut from = File::open(&src)?;
            let mut to = OpenOptions::new()
                .write(true)
                .create(true)
                .truncate(true)
                .open(&temp)?;
            io::copy(&mut from, &mut to)?;
            to.sync_all()
        };
        if let Err(e) = write() {
            return Err(discard(format!("cannot write the temporary copy: {e}")));
        }
        match hash_file(&temp) {
            Ok((size, sha)) if size == entry.size && sha == entry.sha256 => {}
            Ok(_) => {
                return Err(discard(
                    "the copy does not match the manifest after writing (the source changed or is damaged)"
                        .to_string(),
                ));
            }
            Err(e) => return Err(discard(format!("cannot re-read the temporary copy: {e}"))),
        }
        if let Ok(meta) = fs::metadata(&src) {
            let _ = fs::set_permissions(&temp, meta.permissions());
        }

        if fs::symlink_metadata(&target).is_ok() {
            let dir = self
                .backup_dir
                .get_or_insert_with(|| self.backup_root.join(format!("repair-{}", self.run_id)));
            let backup = dir.join(rel);
            if let Some(folder) = backup.parent()
                && let Err(e) = fs::create_dir_all(folder)
            {
                return Err(discard(format!("cannot create the backup folder: {e}")));
            }
            // A hard link keeps the old file without copying gigabytes; fall back to a copy.
            if fs::hard_link(&target, &backup).is_err()
                && let Err(e) = fs::copy(&target, &backup)
            {
                return Err(discard(format!("cannot back up the damaged file: {e}")));
            }
        }
        fs::rename(&temp, &target).map_err(|e| {
            discard(format!(
                "cannot replace the file (is the game running?): {e}"
            ))
        })
    }
}

/// Repair `root` from `source` according to `manifest`. See the module documentation.
pub fn repair(
    root: &Path,
    manifest: &Manifest,
    source: &Path,
    local_dirs: &[String],
    opts: &Options,
) -> Result<RepairReport, String> {
    check_folders(root, source)?;
    let before = verify(root, manifest, local_dirs)?;
    let on_disk: BTreeMap<String, String> = scan(root, local_dirs)
        .map_err(|e| format!("cannot read {}: {e}", root.display()))?
        .files
        .into_keys()
        .map(|rel| (key(&rel), rel))
        .collect();
    let by_key: BTreeMap<String, &Entry> =
        manifest.files.iter().map(|e| (key(&e.path), e)).collect();

    let candidates: BTreeSet<&String> = before
        .missing
        .iter()
        .chain(&before.size_mismatch)
        .chain(&before.hash_mismatch)
        .collect();

    let mut out = RepairReport {
        applied: opts.apply,
        ..RepairReport::default()
    };
    for path in &before.unreadable {
        out.skipped.push((
            path.clone(),
            "unreadable: not touched, check the file permissions".to_string(),
        ));
    }
    let run_id = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .map_or(0, |d| d.as_secs())
        .to_string();
    let mut run = Run {
        root,
        source,
        backup_root: &opts.backup_root,
        run_id,
        backup_dir: None,
    };

    for path in candidates {
        let Some(entry) = by_key.get(&key(path)) else {
            continue;
        };
        let mut skip = |why: &str| out.skipped.push((entry.path.clone(), why.to_string()));
        if is_local(&entry.path, local_dirs) {
            skip("inside a player data folder: never repaired");
            continue;
        }
        let rel = on_disk
            .get(&key(&entry.path))
            .cloned()
            .unwrap_or_else(|| entry.path.clone());
        if has_symlink_in_path(root, &rel) {
            skip("a symbolic link is on the path: not touched");
            continue;
        }
        let src = source.join(&entry.path);
        match fs::metadata(&src) {
            Ok(m) if m.is_file() && m.len() == entry.size => {}
            Ok(m) if m.is_file() => {
                skip("the copy in the source folder has the wrong size");
                continue;
            }
            _ => {
                skip("no copy in the source folder");
                continue;
            }
        }
        if !opts.apply {
            match hash_file(&src) {
                Ok((_, sha)) if sha == entry.sha256 => {
                    out.planned.push(entry.path.clone());
                    out.planned_bytes += entry.size;
                }
                Ok(_) => skip("the copy in the source folder does not match the manifest"),
                Err(e) => skip(&format!("cannot read the copy in the source folder: {e}")),
            }
            continue;
        }
        match run.replace_one(&rel, entry) {
            Ok(()) => out.repaired.push(entry.path.clone()),
            Err(why) => out.failed.push((entry.path.clone(), why)),
        }
    }

    out.backup_dir = run.backup_dir.filter(|d| d.exists());
    out.after = if opts.apply {
        verify(root, manifest, local_dirs)?
    } else {
        before
    };
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{DEFAULT_LOCAL_DIRS, build_manifest};
    use tempfile::TempDir;

    fn write(root: &Path, rel: &str, data: &[u8]) {
        let p = root.join(rel);
        fs::create_dir_all(p.parent().unwrap()).unwrap();
        fs::write(p, data).unwrap();
    }

    fn read(root: &Path, rel: &str) -> Vec<u8> {
        fs::read(root.join(rel)).unwrap()
    }

    const EXE: &str = "fps.exe";
    const A: &str = "fps/Content/Paks/a.pak";
    const B: &str = "fps/Content/Paks/b.pak";

    struct Fixture {
        source: TempDir,
        install: TempDir,
        manifest: Manifest,
    }

    /// A source folder, its manifest, and an identical install.
    fn fixture() -> Fixture {
        let source = TempDir::new().unwrap();
        write(source.path(), EXE, b"exe v1");
        write(source.path(), A, b"pak data");
        write(source.path(), B, b"other pak");
        let manifest = build_manifest(source.path(), "1.0.0").unwrap();
        let install = TempDir::new().unwrap();
        for e in &manifest.files {
            write(install.path(), &e.path, &read(source.path(), &e.path));
        }
        Fixture {
            source,
            install,
            manifest,
        }
    }

    fn local() -> Vec<String> {
        DEFAULT_LOCAL_DIRS.iter().map(|s| s.to_string()).collect()
    }

    fn run(f: &Fixture, apply: bool) -> RepairReport {
        repair(
            f.install.path(),
            &f.manifest,
            f.source.path(),
            &local(),
            &Options::new(f.install.path(), apply),
        )
        .unwrap()
    }

    /// Same size but other bytes (a.pak), missing (b.pak), other size (exe).
    fn damage(f: &Fixture) {
        write(f.install.path(), A, b"pak dat!");
        fs::remove_file(f.install.path().join(B)).unwrap();
        write(f.install.path(), EXE, b"exe longer");
    }

    fn no_temp_files(root: &Path) -> bool {
        scan(root, &[])
            .unwrap()
            .files
            .keys()
            .all(|k| !k.ends_with(TEMP_SUFFIX))
    }

    #[test]
    fn dry_run_lists_the_plan_and_changes_nothing() {
        let f = fixture();
        damage(&f);
        let r = run(&f, false);
        assert!(!r.applied);
        assert_eq!(r.planned, vec![EXE, A, B]);
        assert_eq!(r.planned_bytes, 6 + 8 + 9);
        assert!(r.repaired.is_empty() && r.failed.is_empty() && r.skipped.is_empty());
        assert!(!r.is_complete(), "damage remains after a dry run");
        assert_eq!(read(f.install.path(), A), b"pak dat!");
        assert!(!f.install.path().join(B).exists());
        assert_eq!(read(f.install.path(), EXE), b"exe longer");
        assert!(r.backup_dir.is_none());
        assert!(!f.install.path().join(DEFAULT_BACKUP_DIR).exists());
        assert!(no_temp_files(f.install.path()));
    }

    #[test]
    fn repairs_missing_corrupted_and_resized_files_and_keeps_backups() {
        let f = fixture();
        damage(&f);
        let r = run(&f, true);
        assert_eq!(r.repaired, vec![EXE, A, B]);
        assert!(r.failed.is_empty() && r.skipped.is_empty(), "{r:?}");
        assert!(r.is_complete() && r.after.is_clean(), "{:?}", r.after);
        for e in &f.manifest.files {
            assert_eq!(
                read(f.install.path(), &e.path),
                read(f.source.path(), &e.path)
            );
        }
        let backup = r.backup_dir.expect("backups were made");
        assert_eq!(read(&backup, A), b"pak dat!");
        assert_eq!(read(&backup, EXE), b"exe longer");
        assert!(
            !backup.join(B).exists(),
            "a missing file has nothing to back up"
        );
        assert!(no_temp_files(f.install.path()));
    }

    #[test]
    fn a_clean_install_is_left_alone() {
        let f = fixture();
        damage(&f);
        run(&f, true);
        let again = run(&f, true);
        assert!(again.repaired.is_empty() && again.planned.is_empty());
        assert!(again.backup_dir.is_none());
        assert!(again.is_complete());
    }

    #[test]
    fn a_source_copy_that_does_not_match_the_manifest_is_never_used() {
        let f = fixture();
        write(f.install.path(), A, b"pak dat!"); // damaged install
        write(f.source.path(), A, b"pak DATA"); // source: same size, wrong bytes
        let dry = run(&f, false);
        assert!(dry.planned.is_empty());
        assert_eq!(dry.skipped.len(), 1);
        assert!(dry.skipped[0].1.contains("does not match"), "{dry:?}");

        let r = run(&f, true);
        assert!(r.repaired.is_empty());
        assert_eq!(r.failed.len(), 1);
        assert!(r.failed[0].1.contains("does not match"), "{:?}", r.failed);
        assert_eq!(read(f.install.path(), A), b"pak dat!", "original untouched");
        assert!(no_temp_files(f.install.path()), "temporary file removed");
        assert!(r.backup_dir.is_none());
        assert!(!r.is_complete());
    }

    #[test]
    fn missing_or_wrong_sized_source_copies_are_skipped_with_a_reason() {
        let f = fixture();
        damage(&f);
        fs::remove_file(f.source.path().join(B)).unwrap();
        write(f.source.path(), A, b"short");
        let r = run(&f, true);
        assert_eq!(r.repaired, vec![EXE]);
        let reason = |p: &str| {
            r.skipped
                .iter()
                .find(|(path, _)| path == p)
                .map(|(_, why)| why.clone())
                .unwrap()
        };
        assert!(reason(B).contains("no copy"));
        assert!(reason(A).contains("wrong size"));
        assert_eq!(read(f.install.path(), A), b"pak dat!");
        assert!(!r.is_complete());
    }

    #[test]
    fn player_data_unknown_files_and_backups_are_never_touched_or_deleted() {
        let f = fixture();
        damage(&f);
        write(f.install.path(), "fps/Saved/Config/career.txt", b"xp");
        write(f.install.path(), "extra.dll", b"unknown");
        let r = run(&f, true);
        assert!(r.is_complete());
        assert_eq!(read(f.install.path(), "fps/Saved/Config/career.txt"), b"xp");
        assert_eq!(read(f.install.path(), "extra.dll"), b"unknown");
        assert_eq!(r.after.unknown, vec!["extra.dll"]);
        // the backup folder sits in the ignored player data folder
        assert!(r.after.private.is_empty());
        assert!(f.install.path().join(DEFAULT_BACKUP_DIR).exists());
    }

    #[test]
    fn manifest_entries_inside_player_data_folders_are_refused() {
        let mut f = fixture();
        let abc = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
        f.manifest.files.push(Entry {
            path: "Saved/Config/x.ini".into(),
            size: 3,
            sha256: abc.into(),
        });
        write(f.source.path(), "Saved/Config/x.ini", b"abc");
        let r = run(&f, true);
        assert!(r.repaired.is_empty());
        assert_eq!(r.skipped.len(), 1);
        assert!(r.skipped[0].1.contains("player data"), "{r:?}");
        assert!(!f.install.path().join("Saved/Config/x.ini").exists());
    }

    #[cfg(unix)]
    #[test]
    fn a_symbolic_link_on_the_path_is_never_written_through() {
        let f = fixture();
        let outside = TempDir::new().unwrap();
        fs::remove_dir_all(f.install.path().join("fps/Content")).unwrap();
        std::os::unix::fs::symlink(outside.path(), f.install.path().join("fps/Content")).unwrap();
        let r = run(&f, true);
        assert!(r.repaired.is_empty(), "{r:?}");
        assert_eq!(r.skipped.len(), 2);
        assert!(
            r.skipped
                .iter()
                .all(|(_, why)| why.contains("symbolic link"))
        );
        assert_eq!(fs::read_dir(outside.path()).unwrap().count(), 0);
    }

    #[test]
    fn a_stale_temporary_file_from_an_interrupted_run_is_reused() {
        let f = fixture();
        fs::remove_file(f.install.path().join(EXE)).unwrap();
        write(
            f.install.path(),
            &format!("{EXE}{TEMP_SUFFIX}"),
            b"half written garbage that is longer than the real file",
        );
        let r = run(&f, true);
        assert_eq!(r.repaired, vec![EXE]);
        assert_eq!(read(f.install.path(), EXE), b"exe v1");
        assert!(no_temp_files(f.install.path()));
        assert!(r.after.is_clean(), "{:?}", r.after);
    }

    #[test]
    fn the_source_and_install_folders_must_be_separate() {
        let f = fixture();
        let local = local();
        let opts = Options::new(f.install.path(), false);
        let same = repair(
            f.install.path(),
            &f.manifest,
            f.install.path(),
            &local,
            &opts,
        );
        assert!(same.unwrap_err().contains("separate"));

        fs::create_dir(f.install.path().join("src")).unwrap();
        let inside = repair(
            f.install.path(),
            &f.manifest,
            &f.install.path().join("src"),
            &local,
            &opts,
        );
        assert!(inside.is_err());

        fs::create_dir(f.source.path().join("child")).unwrap();
        let above = repair(
            &f.source.path().join("child"),
            &f.manifest,
            f.source.path(),
            &local,
            &opts,
        );
        assert!(above.is_err());
        let nowhere = repair(
            &f.install.path().join("nope"),
            &f.manifest,
            f.source.path(),
            &local,
            &opts,
        );
        assert!(nowhere.is_err());
    }

    #[test]
    fn updating_replaces_only_changed_files_and_keeps_removed_ones() {
        let f = fixture();
        // version 2: a.pak changed, c.pak added, b.pak removed, exe unchanged
        let v2 = TempDir::new().unwrap();
        write(v2.path(), EXE, b"exe v1");
        write(v2.path(), A, b"pak data, second version");
        write(v2.path(), "fps/Content/Paks/c.pak", b"new pak");
        let manifest2 = build_manifest(v2.path(), "2.0.0").unwrap();
        let r = repair(
            f.install.path(),
            &manifest2,
            v2.path(),
            &local(),
            &Options::new(f.install.path(), true),
        )
        .unwrap();
        assert_eq!(r.repaired, vec![A, "fps/Content/Paks/c.pak"]);
        assert!(
            !r.repaired.iter().any(|p| p == EXE),
            "unchanged file rewritten"
        );
        assert_eq!(read(f.install.path(), A), b"pak data, second version");
        assert_eq!(read(&r.backup_dir.clone().unwrap(), A), b"pak data");
        assert_eq!(
            read(f.install.path(), B),
            b"other pak",
            "removed file is kept"
        );
        assert_eq!(r.after.unknown, vec![B]);
        assert!(r.is_complete());
    }

    #[cfg(unix)]
    #[test]
    fn file_permissions_follow_the_source_copy() {
        use std::os::unix::fs::PermissionsExt;
        let f = fixture();
        fs::set_permissions(f.source.path().join(EXE), fs::Permissions::from_mode(0o755)).unwrap();
        fs::remove_file(f.install.path().join(EXE)).unwrap();
        run(&f, true);
        let mode = fs::metadata(f.install.path().join(EXE))
            .unwrap()
            .permissions()
            .mode();
        assert_eq!(mode & 0o777, 0o755);
    }

    #[test]
    fn report_serialises() {
        let f = fixture();
        damage(&f);
        let v = run(&f, false).to_json();
        assert_eq!(v["applied"], false);
        assert_eq!(v["complete"], false);
        assert_eq!(v["planned"].as_array().unwrap().len(), 3);
        assert!(v["after"]["missing"].is_array());
    }
}
