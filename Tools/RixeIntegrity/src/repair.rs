//! Targeted repair of an install from a local, known-good copy (spec 44.1, 66).
//!
//! Only files the manifest lists as missing, wrong-sized or corrupted are
//! replaced. The copy comes from a folder the player points to (for example an
//! extracted official release): this tool has no network code. Each file is
//! handled on its own, in this order:
//!
//! 1. the source copy is checked against the manifest (size, then SHA-256);
//! 2. it is written next to the target as a temporary file, whose space is
//!    reserved first, and checked again;
//! 3. the damaged file is kept as a backup (hard link, or a checked copy if that
//!    fails) and added to the rollback manifest;
//! 4. the temporary file is renamed over the target in one step.
//!
//! A file is therefore always either the old one or the verified new one, and
//! an interruption leaves at most a temporary file that the next run reuses.
//! The rollback manifest has the normal manifest format, so the same command
//! puts the replaced files back.
//! Nothing is written unless `Options::apply` is set. Unknown files, player data
//! and links are never touched, and no file of the install is ever deleted.

use super::{
    Entry, Manifest, Report, hash_file, is_local, key, manifest_to_json, scan, sha256_of_file,
    verify,
};
use serde_json::{Value, json};
use std::collections::{BTreeMap, BTreeSet};
use std::fs::{self, File, OpenOptions};
use std::io::{self, Read, Write};
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

/// Suffix of the temporary file written next to a target. Reused by the next run.
pub const TEMP_SUFFIX: &str = ".rixe-repair.tmp";
/// Where replaced files are kept by default (inside the ignored player data folder).
pub const DEFAULT_BACKUP_DIR: &str = "Saved/RepairBackups";
/// Held in the install's default backup folder, independent of custom backup destination.
const LOCK_NAME: &str = "repair.lock";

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

/// How to put the replaced files back: a manifest for `repair` with the backup as source.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Rollback {
    pub manifest: PathBuf,
    pub sha256: String,
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct RepairReport {
    pub applied: bool,
    /// Dry run only: files that would be replaced, with a verified source copy.
    pub planned: Vec<String>,
    pub planned_bytes: u64,
    pub repaired: Vec<String>,
    /// Among `repaired`: files that did not exist before. A rollback leaves them in place.
    pub added: Vec<String>,
    /// Attempted and given up: the original file is untouched.
    pub failed: Vec<(String, String)>,
    /// Not attempted, with the reason; these need a manual action.
    pub skipped: Vec<(String, String)>,
    /// Where the replaced files were kept. Never deleted by this tool.
    pub backup_dir: Option<PathBuf>,
    pub rollback: Option<Rollback>,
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
            "added": self.added,
            "failed": pairs(&self.failed),
            "skipped": pairs(&self.skipped),
            "backup_dir": self.backup_dir.as_ref().map(|p| p.display().to_string()),
            "rollback": self.rollback.as_ref().map(|r| json!({
                "manifest": r.manifest.display().to_string(),
                "sha256": r.sha256,
            })),
            "after": self.after.to_json(),
        })
    }
}

fn temp_path(target: &Path) -> PathBuf {
    let mut name = target.file_name().unwrap_or_default().to_os_string();
    name.push(TEMP_SUFFIX);
    target.with_file_name(name)
}

/// Canonical form of a path whose last parts may not exist yet.
pub(crate) fn canonical_future(path: &Path) -> Result<PathBuf, String> {
    let err = |e: io::Error| format!("cannot use the folder {}: {e}", path.display());
    let mut existing = std::path::absolute(path).map_err(err)?;
    let mut rest = Vec::new();
    while fs::symlink_metadata(&existing).is_err() {
        let (Some(name), Some(parent)) = (existing.file_name(), existing.parent()) else {
            return Err(format!("cannot use the folder {}", path.display()));
        };
        rest.push(name.to_os_string());
        existing = parent.to_path_buf();
    }
    let mut out = fs::canonicalize(&existing).map_err(err)?;
    out.extend(rest.iter().rev());
    Ok(out)
}

/// The install, source and backup folders must not overlap: a repair must never read
/// from the folder it writes to, nor write to the known-good copy. The one exception is
/// a player data folder of the install, where the backups (and so a rollback source) live.
fn check_folders(
    root: &Path,
    source: &Path,
    backup_root: &Path,
    local_dirs: &[String],
) -> Result<(), String> {
    let canon = |p: &Path, what: &str| {
        fs::canonicalize(p)
            .map_err(|e| format!("cannot read the {what} folder {}: {e}", p.display()))
    };
    let (r, s) = (canon(root, "install")?, canon(source, "source")?);
    if !r.is_dir() || !s.is_dir() {
        return Err("the install and source paths must both be folders".to_string());
    }
    let in_player_data = |p: &Path| {
        p.strip_prefix(&r).is_ok_and(|rel| {
            rel.components()
                .any(|c| is_local(&c.as_os_str().to_string_lossy(), local_dirs))
        })
    };
    if r.starts_with(&s) || (s.starts_with(&r) && !in_player_data(&s)) {
        return Err(
            "the source folder and the install folder must be separate, not inside each other"
                .to_string(),
        );
    }
    let b = canonical_future(backup_root)?;
    if b.starts_with(&s) {
        return Err("the backup folder must not be inside the source folder".to_string());
    }
    if b.starts_with(&r) && !in_player_data(&b) {
        return Err(
            "the backup folder must be outside the install, or in its player data folder"
                .to_string(),
        );
    }
    Ok(())
}

/// True if any part of `rel`, below `root`, is a symbolic link or a Windows junction.
/// Writing through one could reach outside the install folder.
pub(crate) fn has_symlink_in_path(root: &Path, rel: &str) -> bool {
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

/// Copy `src` over `temp`. The space is reserved first, so a full disk is found before
/// anything is copied, and a source that grows can never write more than `size`.
fn write_temp(src: &Path, temp: &Path, size: u64) -> io::Result<()> {
    let mut from = File::open(src)?.take(size);
    // Never truncate an existing temporary inode: it may be a hard link to
    // another file. Only unlink the reserved temporary name, then exclusively
    // create a fresh file. The per-install repair lock prevents another repair.
    match fs::symlink_metadata(temp) {
        Ok(meta) if meta.file_type().is_file() => fs::remove_file(temp)?,
        Ok(_) => return Err(io::Error::other("temporary path is not a regular file")),
        Err(e) if e.kind() == io::ErrorKind::NotFound => {}
        Err(e) => return Err(e),
    }
    let mut to = OpenOptions::new().write(true).create_new(true).open(temp)?;
    to.set_len(size)?;
    io::copy(&mut from, &mut to)?;
    to.sync_all()
}

/// Keep `target` as `backup`, and return the size and hash of what was kept.
/// A hard link keeps the old file without copying gigabytes; fall back to a copy.
fn keep_old(target: &Path, backup: &Path) -> Result<(u64, String), String> {
    if let Some(folder) = backup.parent() {
        fs::create_dir_all(folder).map_err(|e| format!("cannot create the backup folder: {e}"))?;
    }
    let read = |p: &Path| hash_file(p).map_err(|e| format!("cannot read the damaged file: {e}"));
    if fs::hard_link(target, backup).is_ok() {
        return read(backup);
    }
    let old = read(target)?;
    fs::copy(target, backup).map_err(|e| format!("cannot back up the damaged file: {e}"))?;
    if read(backup)? != old {
        return Err("the backup copy differs from the damaged file".to_string());
    }
    Ok(old)
}

/// Windows refuses to rename over a read-only file. Returns true if the attribute was set.
#[cfg(windows)]
fn set_read_only(path: &Path, on: bool) -> bool {
    let Ok(mut p) = fs::metadata(path).map(|m| m.permissions()) else {
        return false;
    };
    let was = p.readonly();
    if was != on {
        p.set_readonly(on);
        let _ = fs::set_permissions(path, p);
    }
    was
}

/// Rename `temp` over `target`. If that fails, `target` is as it was.
fn swap_in(temp: &Path, target: &Path) -> io::Result<()> {
    #[cfg(windows)]
    if target.exists() {
        let was_read_only = set_read_only(target, false);
        return fs::rename(temp, target).inspect_err(|_| {
            if was_read_only {
                set_read_only(target, true);
            }
        });
    }
    fs::rename(temp, target)
}

/// Remove the folders of `file` that are now empty, up to and including `top`.
fn remove_empty_folders(file: &Path, top: &Path) {
    for folder in file.ancestors().skip(1).take_while(|f| f.starts_with(top)) {
        if fs::remove_dir(folder).is_err() {
            return; // not empty
        }
    }
}

struct Run<'a> {
    root: &'a Path,
    source: &'a Path,
    backup_root: &'a Path,
    backup_dir: Option<PathBuf>,
    /// The files kept in `backup_dir`, written as a manifest before each rename.
    kept: Manifest,
    _lock: Option<File>,
}

impl Run<'_> {
    /// Stop a second repair from writing at the same time. Released when the run ends.
    fn lock(&mut self) -> Result<(), String> {
        // A backup destination is configurable; the lock must identify the install.
        // Keep the existing default lock location to interoperate with default older runs.
        let why = |e: String| format!("cannot lock the install: {e}");
        let lock_rel = format!("{DEFAULT_BACKUP_DIR}/{LOCK_NAME}");
        let lock_dir = self.root.join(DEFAULT_BACKUP_DIR);
        if has_symlink_in_path(self.root, &lock_rel) {
            return Err("the install lock path contains a symbolic link or junction".to_string());
        }
        fs::create_dir_all(&lock_dir).map_err(|e| why(e.to_string()))?;
        if has_symlink_in_path(self.root, &lock_rel) {
            return Err("the install lock path contains a symbolic link or junction".to_string());
        }
        let file = OpenOptions::new()
            .write(true)
            .create(true)
            .truncate(false)
            .open(lock_dir.join(LOCK_NAME))
            .map_err(|e| why(e.to_string()))?;
        file.try_lock().map_err(|e| match e {
            fs::TryLockError::WouldBlock => "another repair is already running".to_string(),
            fs::TryLockError::Error(e) => why(e.to_string()),
        })?;
        // Do not touch the custom backup destination before holding the install lock.
        fs::create_dir_all(self.backup_root)
            .map_err(|e| format!("cannot use the backup folder: {e}"))?;
        self._lock = Some(file);
        Ok(())
    }

    /// A folder of its own for this run: an earlier backup is never written over.
    fn backup_dir(&mut self) -> Result<PathBuf, String> {
        if let Some(dir) = &self.backup_dir {
            return Ok(dir.clone());
        }
        let now = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map_or(0, |d| d.as_secs());
        'names: for n in 1..1000 {
            let dir = match n {
                1 => self.backup_root.join(format!("repair-{now}")),
                _ => self.backup_root.join(format!("repair-{now}-{n}")),
            };
            // A previous interrupted run can leave a sibling rollback manifest
            // even if its backup folder was removed. Never reuse that name.
            let manifest = Self::rollback_path(&dir);
            for path in [&manifest, &temp_path(&manifest)] {
                match fs::symlink_metadata(path) {
                    Ok(_) => continue 'names,
                    Err(e) if e.kind() == io::ErrorKind::NotFound => {}
                    Err(e) => return Err(format!("cannot inspect the rollback path: {e}")),
                }
            }
            match fs::create_dir(&dir) {
                Ok(()) => {
                    self.backup_dir = Some(dir.clone());
                    return Ok(dir);
                }
                Err(e) if e.kind() == io::ErrorKind::AlreadyExists => {}
                Err(e) => return Err(format!("cannot create the backup folder: {e}")),
            }
        }
        Err("cannot find a free name for the backup folder".to_string())
    }

    fn rollback_path(dir: &Path) -> PathBuf {
        dir.with_extension("rollback.json")
    }

    fn write_rollback(&self, dir: &Path) -> Result<(), String> {
        let path = Self::rollback_path(dir);
        let temp = temp_path(&path);
        // A pre-existing temporary path might be a hard link or other user's
        // file. Create exclusively; never truncate it. Flush our new data before
        // publishing the rollback manifest and the subsequent file replacement.
        let mut file = OpenOptions::new()
            .write(true)
            .create_new(true)
            .open(&temp)
            .map_err(|e| format!("cannot create the rollback temporary file: {e}"))?;
        let written = file
            .write_all(manifest_to_json(&self.kept).as_bytes())
            .and_then(|()| file.sync_all());
        drop(file);
        let result = written.and_then(|()| fs::rename(&temp, &path));
        if result.is_err() {
            let _ = fs::remove_file(&temp);
        }
        result.map_err(|e| format!("cannot write the rollback manifest: {e}"))
    }

    /// Replace one file; returns true if it did not exist before. On any error the
    /// original file is left exactly as it was.
    fn replace_one(&mut self, rel: &str, entry: &Entry) -> Result<bool, String> {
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

        if let Err(e) = write_temp(&src, &temp, entry.size) {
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
        // Only Unix mode bits matter (the executable bit). On Windows this would copy the
        // read-only attribute, and a read-only temporary file blocks the next run.
        #[cfg(unix)]
        if let Ok(meta) = fs::metadata(&src) {
            let _ = fs::set_permissions(&temp, meta.permissions());
        }

        let replaces = fs::symlink_metadata(&target).is_ok();
        let mut backup = None;
        if replaces {
            let dir = self.backup_dir().map_err(discard)?;
            let kept = dir.join(rel);
            let (size, sha256) = keep_old(&target, &kept).map_err(|why| {
                let _ = fs::remove_file(&kept); // the target is still in place
                discard(why)
            })?;
            self.kept.files.push(Entry {
                path: rel.to_string(),
                size,
                sha256,
            });
            backup = Some((dir, kept));
            if let Some((dir, kept)) = &backup
                && let Err(why) = self.write_rollback(dir)
            {
                self.kept.files.pop();
                let _ = fs::remove_file(kept);
                return Err(discard(why));
            }
        }
        if let Err(e) = swap_in(&temp, &target) {
            let mut why = format!("cannot replace the file (is the game running?): {e}");
            // Nothing was replaced: drop the backup made just above, but only while the
            // original is certain to be there.
            if let Some((dir, kept)) = backup
                && fs::symlink_metadata(&target).is_ok()
            {
                self.kept.files.pop();
                let _ = self.write_rollback(&dir);
                match fs::remove_file(&kept) {
                    Ok(()) => remove_empty_folders(&kept, &dir),
                    Err(_) => {
                        why += &format!("; an unused backup of it stays in {}", kept.display())
                    }
                }
            }
            return Err(discard(why));
        }
        Ok(!replaces)
    }
}

/// Additional logical bytes for the manifest files a normal repair would replace.
/// The original files already occupy space and a hard-linked backup retains that
/// allocation. A backup copy instead of a hard link, filesystem metadata, allocation
/// rounding and changes since this read-only scan can require additional space.
/// Unknown files, local data and linked paths are never counted as replacements.
pub fn replacement_bytes(
    root: &Path,
    manifest: &Manifest,
    local_dirs: &[String],
) -> Result<u64, String> {
    let before = verify(root, manifest, local_dirs)?;
    let candidates: BTreeSet<&str> = before
        .missing
        .iter()
        .chain(&before.size_mismatch)
        .chain(&before.hash_mismatch)
        .map(String::as_str)
        .collect();
    if candidates.is_empty() {
        return Ok(0);
    }
    let on_disk: BTreeMap<String, String> = scan(root, local_dirs)
        .map_err(|e| format!("cannot read {}: {e}", root.display()))?
        .files
        .into_keys()
        .map(|rel| (key(&rel), rel))
        .collect();
    manifest.files.iter().try_fold(0u64, |total, entry| {
        if !candidates.contains(entry.path.as_str()) || is_local(&entry.path, local_dirs) {
            return Ok(total);
        }
        let rel = on_disk.get(&key(&entry.path)).unwrap_or(&entry.path);
        if has_symlink_in_path(root, rel) {
            return Ok(total);
        }
        total
            .checked_add(entry.size)
            .ok_or_else(|| "repair replacement sizes overflow".into())
    })
}

/// Repair `root` from `source` according to `manifest`. See the module documentation.
pub fn repair(
    root: &Path,
    manifest: &Manifest,
    source: &Path,
    local_dirs: &[String],
    opts: &Options,
) -> Result<RepairReport, String> {
    check_folders(root, source, &opts.backup_root, local_dirs)?;
    let mut run = Run {
        root,
        source,
        backup_root: &opts.backup_root,
        backup_dir: None,
        kept: Manifest {
            version: format!("before repair to {}", manifest.version),
            files: Vec::new(),
        },
        _lock: None,
    };
    let mut before = verify(root, manifest, local_dirs)?;
    if opts.apply && damaged(&before) > 0 {
        // Checked again under the lock: another run may just have repaired the install.
        run.lock()?;
        before = verify(root, manifest, local_dirs)?;
    }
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
            "unreadable: not touched, close the game and check the file permissions".to_string(),
        ));
    }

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
            skip("a symbolic link or junction is on the path: not touched");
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
            Ok(added) => {
                out.repaired.push(entry.path.clone());
                if added {
                    out.added.push(entry.path.clone());
                }
            }
            Err(why) => out.failed.push((entry.path.clone(), why)),
        }
    }

    if let Some(dir) = run.backup_dir.take() {
        let path = Run::rollback_path(&dir);
        if run.kept.files.is_empty() {
            // Every replacement failed: there is nothing to put back.
            let _ = fs::remove_file(&path);
            let _ = fs::remove_dir(&dir);
        } else {
            let sha256 = sha256_of_file(&path).map_err(|e| {
                format!("cannot read the rollback manifest {}: {e}", path.display())
            })?;
            out.rollback = Some(Rollback {
                manifest: path,
                sha256,
            });
            out.backup_dir = Some(dir);
        }
    }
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
    fn replacement_estimate_counts_missing_and_damaged_not_intact_or_local() {
        let f = fixture();
        assert_eq!(
            replacement_bytes(f.install.path(), &f.manifest, &local()).unwrap(),
            0
        );
        damage(&f);
        write(f.install.path(), "extra.txt", b"unknown must not be copied");
        write(
            f.install.path(),
            "Saved/profile.txt",
            b"local must not be copied",
        );
        assert_eq!(
            replacement_bytes(f.install.path(), &f.manifest, &local()).unwrap(),
            6 + 8 + 9
        );
        assert_eq!(
            read(f.install.path(), "extra.txt"),
            b"unknown must not be copied"
        );
        assert_eq!(
            read(f.install.path(), "Saved/profile.txt"),
            b"local must not be copied"
        );
        assert!(!f.install.path().join(DEFAULT_BACKUP_DIR).exists());
        fs::copy(f.source.path().join(EXE), f.install.path().join(EXE)).unwrap();
        assert_eq!(
            replacement_bytes(f.install.path(), &f.manifest, &local()).unwrap(),
            8 + 9
        );
    }

    #[test]
    fn replacement_estimate_rejects_overflow() {
        let f = fixture();
        let mut m = f.manifest.clone();
        m.files.iter_mut().for_each(|entry| entry.size = u64::MAX);
        assert!(
            replacement_bytes(f.install.path(), &m, &local())
                .unwrap_err()
                .contains("overflow")
        );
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
    fn temporary_hard_link_does_not_change_other_file() {
        let f = fixture();
        fs::remove_file(f.install.path().join(EXE)).unwrap();
        let other = TempDir::new().unwrap();
        let protected = other.path().join("synthetic-profile.txt");
        fs::write(&protected, b"preserve synthetic profile").unwrap();
        let temp = f.install.path().join(format!("{EXE}{TEMP_SUFFIX}"));
        fs::hard_link(&protected, &temp).unwrap();
        let r = run(&f, true);
        assert!(r.is_complete());
        assert_eq!(fs::read(&protected).unwrap(), b"preserve synthetic profile");
        assert_eq!(read(f.install.path(), EXE), b"exe v1");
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

    /// Repair `install` with a rollback manifest, exactly as the printed command does.
    fn roll_back(f: &Fixture, r: &RepairReport) -> RepairReport {
        let back = r.rollback.as_ref().unwrap();
        assert_eq!(sha256_of_file(&back.manifest).unwrap(), back.sha256);
        let text = fs::read_to_string(&back.manifest).unwrap();
        repair(
            f.install.path(),
            &crate::parse_manifest(&text).unwrap(),
            r.backup_dir.as_ref().unwrap(),
            &local(),
            &Options::new(f.install.path(), true),
        )
        .unwrap()
    }

    #[test]
    fn a_rollback_puts_every_replaced_file_back() {
        let f = fixture();
        damage(&f);
        let r = run(&f, true);
        assert_eq!(r.added, vec![B]);
        let back = roll_back(&f, &r);
        assert!(back.is_complete(), "{back:?}");
        assert_eq!(read(f.install.path(), EXE), b"exe longer");
        assert_eq!(read(f.install.path(), A), b"pak dat!");
        assert_eq!(read(f.install.path(), B), b"other pak", "added file stays");
        // and the rollback itself can be undone
        roll_back(&f, &back);
        assert_eq!(read(f.install.path(), EXE), b"exe v1");
        assert_eq!(read(f.install.path(), A), b"pak data");
    }

    #[test]
    fn preexisting_rollback_temporary_hardlink_is_not_written() {
        let f = fixture();
        let data = TempDir::new().unwrap();
        let protected = data.path().join("synthetic-profile.txt");
        fs::write(&protected, b"preserve").unwrap();
        let dir = data.path().join("repair-test");
        fs::create_dir(&dir).unwrap();
        let path = Run::rollback_path(&dir);
        let temp = temp_path(&path);
        fs::hard_link(&protected, &temp).unwrap();
        let run = Run {
            root: f.install.path(),
            source: f.source.path(),
            backup_root: data.path(),
            backup_dir: Some(dir.clone()),
            kept: Manifest {
                version: "synthetic".into(),
                files: Vec::new(),
            },
            _lock: None,
        };
        assert!(run.write_rollback(&dir).is_err());
        assert_eq!(fs::read(&protected).unwrap(), b"preserve");
        assert!(!path.exists());
    }

    #[test]
    fn orphan_rollback_paths_are_not_reused() {
        let f = fixture();
        let data = TempDir::new().unwrap();
        let now = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_secs();
        for n in now.saturating_sub(3)..=now + 10 {
            let orphan = Run::rollback_path(&data.path().join(format!("repair-{n}")));
            fs::write(&orphan, b"old manifest").unwrap();
            let orphan_temp = temp_path(&Run::rollback_path(
                &data.path().join(format!("repair-{n}-2")),
            ));
            fs::write(&orphan_temp, b"old temporary manifest").unwrap();
        }
        let mut run = Run {
            root: f.install.path(),
            source: f.source.path(),
            backup_root: data.path(),
            backup_dir: None,
            kept: Manifest {
                version: "synthetic".into(),
                files: Vec::new(),
            },
            _lock: None,
        };
        let dir = run.backup_dir().unwrap();
        assert!(!Run::rollback_path(&dir).exists());
        assert!(!temp_path(&Run::rollback_path(&dir)).exists());
        run.write_rollback(&dir).unwrap();
    }

    #[test]
    fn two_repairs_in_the_same_second_keep_both_backups() {
        let f = fixture();
        write(f.install.path(), A, b"first bad");
        let one = run(&f, true).backup_dir.unwrap();
        write(f.install.path(), A, b"second bad");
        let two = run(&f, true).backup_dir.unwrap();
        assert_ne!(one, two);
        assert_eq!(read(&one, A), b"first bad");
        assert_eq!(read(&two, A), b"second bad");
    }

    #[test]
    fn a_second_repair_at_the_same_time_is_refused() {
        let f = fixture();
        damage(&f);
        let folder = f.install.path().join(DEFAULT_BACKUP_DIR);
        fs::create_dir_all(&folder).unwrap();
        let lock = File::create(folder.join(LOCK_NAME)).unwrap();
        lock.try_lock().unwrap();
        let opts = Options::new(f.install.path(), true);
        let go = || {
            repair(
                f.install.path(),
                &f.manifest,
                f.source.path(),
                &local(),
                &opts,
            )
        };
        assert!(go().unwrap_err().contains("already running"));
        assert_eq!(read(f.install.path(), A), b"pak dat!");
        drop(lock);
        assert!(go().unwrap().is_complete());
    }

    #[test]
    fn alternate_backup_destination_cannot_bypass_install_lock() {
        let f = fixture();
        damage(&f);
        let lock_folder = f.install.path().join(DEFAULT_BACKUP_DIR);
        fs::create_dir_all(&lock_folder).unwrap();
        let lock = File::create(lock_folder.join(LOCK_NAME)).unwrap();
        lock.try_lock().unwrap();
        let external = TempDir::new().unwrap();
        let mut opts = Options::new(f.install.path(), true);
        opts.backup_root = external.path().join("custom");
        let go = || {
            repair(
                f.install.path(),
                &f.manifest,
                f.source.path(),
                &local(),
                &opts,
            )
        };
        assert!(go().unwrap_err().contains("already running"));
        assert_eq!(read(f.install.path(), A), b"pak dat!");
        assert!(!opts.backup_root.exists());
        drop(lock);
        assert!(go().unwrap().is_complete());
        assert!(opts.backup_root.exists());
    }

    #[test]
    fn a_backup_folder_in_the_source_or_among_the_game_files_is_refused() {
        let f = fixture();
        damage(&f);
        for bad in [
            f.source.path().join("backups"),
            f.source.path().to_path_buf(),
            f.install.path().to_path_buf(),
            f.install.path().join("fps/Content/new/backups"),
            f.install.path().join("fps/Saved/../Content"),
        ] {
            let opts = Options {
                apply: true,
                backup_root: bad.clone(),
            };
            let r = repair(
                f.install.path(),
                &f.manifest,
                f.source.path(),
                &local(),
                &opts,
            );
            assert!(r.is_err(), "accepted {}", bad.display());
        }
        assert_eq!(read(f.install.path(), A), b"pak dat!");
        assert!(!f.source.path().join("backups").exists());

        let outside = TempDir::new().unwrap();
        let opts = Options {
            apply: true,
            backup_root: outside.path().join("not/yet/there"),
        };
        let r = repair(
            f.install.path(),
            &f.manifest,
            f.source.path(),
            &local(),
            &opts,
        )
        .unwrap();
        assert!(r.is_complete());
        assert_eq!(read(&r.backup_dir.unwrap(), A), b"pak dat!");
    }

    #[test]
    fn a_source_that_grows_never_writes_more_than_the_manifest_says() {
        let dir = TempDir::new().unwrap();
        write(dir.path(), "src", b"0123456789");
        write_temp(&dir.path().join("src"), &dir.path().join("temp"), 4).unwrap();
        assert_eq!(read(dir.path(), "temp"), b"0123");
    }

    #[cfg(windows)]
    mod windows {
        use super::*;
        use std::os::windows::fs::OpenOptionsExt;
        use std::process::{Command, Stdio};

        const SHARE_READ: u32 = 1;

        fn nothing_was_left_behind(f: &Fixture) {
            assert!(no_temp_files(f.install.path()));
            let backups = f.install.path().join(DEFAULT_BACKUP_DIR);
            let left: Vec<_> = fs::read_dir(backups)
                .unwrap()
                .map(|e| e.unwrap().file_name().into_string().unwrap())
                .filter(|n| n != LOCK_NAME)
                .collect();
            assert!(left.is_empty(), "{left:?}");
        }

        #[test]
        fn a_junction_on_the_path_is_never_written_through() {
            let f = fixture();
            let outside = TempDir::new().unwrap();
            let link = f.install.path().join("fps").join("Content");
            fs::remove_dir_all(&link).unwrap();
            let made = Command::new("cmd")
                .args(["/C", "mklink", "/J"])
                .arg(&link)
                .arg(outside.path())
                .stdout(Stdio::null())
                .status()
                .unwrap();
            assert!(made.success());
            let r = run(&f, true);
            assert!(r.repaired.is_empty(), "{r:?}");
            assert_eq!(r.skipped.len(), 2);
            assert!(r.skipped.iter().all(|(_, why)| why.contains("junction")));
            assert_eq!(fs::read_dir(outside.path()).unwrap().count(), 0);
            assert!(build_manifest(f.install.path(), "1").is_err());
            fs::remove_dir(link).unwrap();
        }

        #[test]
        fn a_file_held_by_another_program_is_left_alone_and_reported() {
            let f = fixture();
            damage(&f);
            // a.pak cannot even be read; fps.exe can be read but not replaced
            let hold = |rel: &str, share: u32| {
                OpenOptions::new()
                    .read(true)
                    .share_mode(share)
                    .open(f.install.path().join(rel))
                    .unwrap()
            };
            let (a, exe) = (hold(A, 0), hold(EXE, SHARE_READ));
            let r = run(&f, true);
            assert_eq!(r.repaired, vec![B]);
            assert_eq!(r.skipped.len(), 1);
            assert!(r.skipped[0].1.contains("unreadable"), "{r:?}");
            assert_eq!(r.failed.len(), 1);
            assert_eq!(r.failed[0].0, EXE);
            assert!(!r.is_complete());
            assert!(r.rollback.is_none() && r.backup_dir.is_none(), "{r:?}");
            assert!(no_temp_files(f.install.path()));
            drop((a, exe));
            assert_eq!(read(f.install.path(), EXE), b"exe longer");
            assert_eq!(read(f.install.path(), A), b"pak dat!");
            assert!(run(&f, true).is_complete(), "works once it is closed");
        }

        #[test]
        fn a_running_program_is_replaced_without_disturbing_it() {
            let f = fixture();
            // A real program with other bytes than the manifest, waiting on its input.
            let more = Path::new(&std::env::var_os("SystemRoot").unwrap())
                .join("System32")
                .join("sort.exe");
            let old = fs::read(more).unwrap();
            write(f.install.path(), EXE, &old);
            let mut game = Command::new(f.install.path().join(EXE))
                .stdin(Stdio::piped())
                .stdout(Stdio::null())
                .spawn()
                .unwrap();
            let r = run(&f, true);
            let still_running = game.try_wait().unwrap().is_none();
            drop(game.stdin.take());
            game.wait().unwrap();
            // Windows lets a running program be renamed over: the process keeps the old
            // file, which is now the backup.
            assert!(still_running);
            assert!(r.is_complete(), "{r:?}");
            assert_eq!(read(f.install.path(), EXE), b"exe v1");
            assert_eq!(read(&r.backup_dir.unwrap(), EXE), old);
        }

        fn read_only(path: &Path, on: bool) {
            let mut p = fs::metadata(path).unwrap().permissions();
            p.set_readonly(on);
            fs::set_permissions(path, p).unwrap();
        }

        #[test]
        fn read_only_files_are_repaired_and_a_read_only_source_does_not_block_the_next_run() {
            let f = fixture();
            damage(&f);
            read_only(&f.install.path().join(A), true);
            read_only(&f.source.path().join(A), true);
            let r = run(&f, true);
            assert!(r.is_complete(), "{r:?}");
            let now = fs::metadata(f.install.path().join(A)).unwrap();
            assert!(!now.permissions().readonly());
            write(f.install.path(), A, b"bad again");
            assert!(run(&f, true).is_complete());
            read_only(&f.source.path().join(A), false);
        }

        #[test]
        fn a_read_only_file_that_cannot_be_replaced_stays_read_only() {
            let f = fixture();
            damage(&f);
            let exe = f.install.path().join(EXE);
            read_only(&exe, true);
            let held = OpenOptions::new()
                .read(true)
                .share_mode(SHARE_READ)
                .open(&exe)
                .unwrap();
            let r = run(&f, true);
            assert_eq!(r.failed.len(), 1, "{r:?}");
            assert!(fs::metadata(&exe).unwrap().permissions().readonly());
            drop(held);
            assert!(run(&f, true).is_complete());
        }

        #[test]
        fn a_refused_folder_is_reported_and_the_original_kept() {
            let f = fixture();
            damage(&f);
            let paks = f.install.path().join("fps").join("Content").join("Paks");
            let icacls = |args: &[&str]| {
                let done = Command::new("icacls")
                    .arg(&paks)
                    .args(args)
                    .stdout(Stdio::null())
                    .status()
                    .unwrap();
                assert!(done.success());
            };
            // Everyone: no new file in this folder
            icacls(&["/deny", "*S-1-1-0:(WD)"]);
            let r = run(&f, true);
            icacls(&["/remove:d", "*S-1-1-0"]);
            assert_eq!(r.repaired, vec![EXE]);
            assert_eq!(r.failed.len(), 2, "{r:?}");
            assert_eq!(read(f.install.path(), A), b"pak dat!");
            assert!(run(&f, true).is_complete());
        }

        #[test]
        fn a_full_disk_is_found_before_copying_and_the_original_is_kept() {
            let mut f = fixture();
            write(f.install.path(), A, b"pak dat!");
            // A sparse 8 TB source: larger than any free space here, and it uses none.
            const HUGE: u64 = 8 << 40;
            let src = f.source.path().join(A);
            let file = File::create(&src).unwrap();
            let sparse = Command::new("fsutil")
                .args(["sparse", "setflag"])
                .arg(&src)
                .stdout(Stdio::null())
                .status()
                .unwrap();
            assert!(sparse.success());
            file.set_len(HUGE).unwrap();
            drop(file);
            let entry = f.manifest.files.iter_mut().find(|e| e.path == A).unwrap();
            entry.size = HUGE;
            let start = std::time::Instant::now();
            let r = run(&f, true);
            assert!(start.elapsed().as_secs() < 30);
            assert_eq!(r.failed.len(), 1, "{r:?}");
            assert!(r.failed[0].1.contains("temporary copy"), "{r:?}");
            assert_eq!(read(f.install.path(), A), b"pak dat!");
            nothing_was_left_behind(&f);
        }

        #[test]
        fn long_paths_are_repaired() {
            let f = fixture();
            let deep = format!("{}/x.pak", vec!["folder-with-a-long-name"; 14].join("/"));
            let long = |root: &Path| {
                let mut p = fs::canonicalize(root).unwrap(); // \\?\ form
                p.extend(deep.split('/'));
                p
            };
            for root in [f.source.path(), f.install.path()] {
                fs::create_dir_all(long(root).parent().unwrap()).unwrap();
            }
            fs::write(long(f.source.path()), b"deep").unwrap();
            let manifest = build_manifest(f.source.path(), "1").unwrap();
            fs::write(long(f.install.path()), b"bad!").unwrap();
            let opts = Options::new(f.install.path(), true);
            let r = repair(
                f.install.path(),
                &manifest,
                f.source.path(),
                &local(),
                &opts,
            )
            .unwrap();
            assert!(r.is_complete(), "{r:?}");
            assert_eq!(fs::read(long(f.install.path())).unwrap(), b"deep");
        }
    }
}
