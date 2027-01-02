//! Small updates between two releases, without any network code (spec 66).
//!
//! [`make`] compares two release folders and writes a patch folder: the manifest of the
//! new release, and one zstd frame per changed file that uses the old file as its
//! dictionary. [`expand`] rebuilds the changed files from an installed old release and
//! that patch, into a separate staging folder. The install is only read here: the
//! staging folder is then the `--source` of [`crate::repair`], which keeps the backup,
//! the rollback and the one-step replacement.
//!
//! The patch is untrusted data. The manifest is the only thing trusted (pinned by its
//! SHA-256): the size is checked before anything is unpacked, no more than that size is
//! ever written, and a rebuilt file whose SHA-256 is wrong is removed at once.

use super::repair::{canonical_future, has_symlink_in_path};
use super::{Entry, Manifest, build_manifest, hash_file, hex, key, manifest_to_json, scan};
use serde_json::{Value, json};
use sha2::{Digest, Sha256};
use std::collections::BTreeMap;
use std::fs::{self, File, OpenOptions};
use std::io::{self, BufWriter, Read, Write};
use std::path::{Path, PathBuf};
use zstd::zstd_safe::{self, CParameter};

/// Name of the new release's manifest inside a patch folder.
pub const MANIFEST_NAME: &str = "manifest.json";
const FILES_DIR: &str = "files";
const LEVEL: i32 = 9;
/// Largest distance zstd can look back (2 GiB), on both sides.
const MAX_WINDOW_LOG: u32 = 31;

#[derive(Debug, Default, PartialEq, Eq)]
pub struct MakeReport {
    pub unchanged: usize,
    /// Path and size in the patch of each changed or new file.
    pub written: Vec<(String, u64)>,
    /// Files of the old release that the new one no longer has. They stay in an install.
    pub dropped: Vec<String>,
    pub manifest_sha256: String,
}

impl MakeReport {
    pub fn patch_bytes(&self) -> u64 {
        self.written.iter().map(|(_, n)| n).sum()
    }
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct ExpandReport {
    pub up_to_date: usize,
    pub rebuilt: Vec<String>,
    /// These need a full copy of the new release.
    pub failed: Vec<(String, String)>,
}

impl ExpandReport {
    pub fn to_json(&self) -> Value {
        let failed: Vec<Value> = self
            .failed
            .iter()
            .map(|(p, why)| json!({"path": p, "reason": why}))
            .collect();
        json!({"up_to_date": self.up_to_date, "rebuilt": self.rebuilt, "failed": failed})
    }
}

/// `out` must be a new or empty folder that shares nothing with `others`.
fn prepare_output(out: &Path, others: &[&Path]) -> Result<(), String> {
    let o = canonical_future(out)?;
    for other in others {
        let p = fs::canonicalize(other)
            .map_err(|e| format!("cannot read the folder {}: {e}", other.display()))?;
        if o.starts_with(&p) || p.starts_with(&o) {
            return Err(format!(
                "{} and {} must be separate folders, not inside each other",
                out.display(),
                other.display()
            ));
        }
    }
    fs::create_dir_all(out).map_err(|e| format!("cannot create {}: {e}", out.display()))?;
    let mut entries =
        fs::read_dir(out).map_err(|e| format!("cannot read {}: {e}", out.display()))?;
    if entries.next().is_some() {
        return Err(format!("{} is not empty", out.display()));
    }
    Ok(())
}

fn patch_file(patch: &Path, rel: &str) -> PathBuf {
    patch.join(FILES_DIR).join(format!("{rel}.zst"))
}

fn compress(new: &[u8], old: &[u8]) -> io::Result<Vec<u8>> {
    let mut enc = zstd::stream::write::Encoder::with_ref_prefix(Vec::new(), LEVEL, old)?;
    // The window must reach from the end of the new file to the start of the old one.
    let span = (new.len() as u64 + old.len() as u64).max(1);
    let window = (u64::BITS - span.leading_zeros()).clamp(20, MAX_WINDOW_LOG);
    enc.set_parameter(CParameter::WindowLog(window))?;
    enc.set_parameter(CParameter::EnableLongDistanceMatching(true))?;
    enc.set_pledged_src_size(Some(new.len() as u64))?;
    enc.write_all(new)?;
    enc.finish()
}

/// Unpack `frame` over `old` into `to`: at most `size` bytes, which must match `sha256`.
fn unpack(frame: &[u8], old: &[u8], entry: &Entry, to: &mut impl Write) -> Result<(), String> {
    // Also bounds the memory: zstd never reserves more than the announced content.
    if !matches!(zstd_safe::get_frame_content_size(frame), Ok(Some(n)) if n == entry.size) {
        return Err("the patch announces another size than the manifest".to_string());
    }
    let bad = |e: io::Error| format!("the patch does not fit the installed file: {e}");
    let mut dec = zstd::stream::read::Decoder::with_ref_prefix(frame, old).map_err(bad)?;
    dec.window_log_max(MAX_WINDOW_LOG).map_err(bad)?;
    let mut dec = dec.take(entry.size);
    let mut hasher = Sha256::new();
    let mut buf = vec![0u8; 1 << 20];
    loop {
        let n = dec.read(&mut buf).map_err(bad)?;
        if n == 0 {
            break;
        }
        hasher.update(&buf[..n]);
        to.write_all(&buf[..n])
            .map_err(|e| format!("cannot write the rebuilt file: {e}"))?;
    }
    if hex(&hasher.finalize()) != entry.sha256 {
        return Err("the installed file is not the one this patch was made from".to_string());
    }
    Ok(())
}

/// Write to `out` what is needed to go from the release in `old` to the one in `new`.
pub fn make(old: &Path, new: &Path, out: &Path, version: &str) -> Result<MakeReport, String> {
    let manifest = build_manifest(new, version)?;
    let before = build_manifest(old, "old").map_err(|e| format!("old release: {e}"))?;
    prepare_output(out, &[old, new])?;
    let mut left: BTreeMap<String, &Entry> =
        before.files.iter().map(|e| (key(&e.path), e)).collect();
    let mut r = MakeReport::default();
    for e in &manifest.files {
        let base = left.remove(&key(&e.path));
        if base.is_some_and(|b| b.sha256 == e.sha256) {
            r.unchanged += 1;
            continue;
        }
        let read = |root: &Path, rel: &str| {
            fs::read(root.join(rel)).map_err(|err| format!("cannot read {rel}: {err}"))
        };
        let old_bytes = base.map_or(Ok(Vec::new()), |b| read(old, &b.path))?;
        let frame = compress(&read(new, &e.path)?, &old_bytes)
            .map_err(|err| format!("cannot compress {}: {err}", e.path))?;
        // A patch that cannot be used must never leave the PC that made it.
        unpack(&frame, &old_bytes, e, &mut io::sink())
            .map_err(|err| format!("check of {}: {err}", e.path))?;
        let target = patch_file(out, &e.path);
        fs::create_dir_all(target.parent().expect("inside the patch folder"))
            .and_then(|()| fs::write(&target, &frame))
            .map_err(|err| format!("cannot write {}: {err}", target.display()))?;
        r.written.push((e.path.clone(), frame.len() as u64));
    }
    r.dropped = left.values().map(|e| e.path.clone()).collect();
    // Written last: a patch folder without a manifest is an unfinished one.
    let text = manifest_to_json(&manifest);
    r.manifest_sha256 = hex(&Sha256::digest(text.as_bytes()));
    fs::write(out.join(MANIFEST_NAME), text)
        .map_err(|e| format!("cannot write the manifest: {e}"))?;
    Ok(r)
}

fn rebuild(
    base: Option<&PathBuf>,
    patch: &Path,
    staging: &Path,
    entry: &Entry,
) -> Result<(), String> {
    let source = patch_file(patch, &entry.path);
    let frame = match fs::read(&source) {
        Ok(f) => f,
        Err(e) if e.kind() == io::ErrorKind::NotFound => {
            return Err("damaged or missing, and not part of this patch".to_string());
        }
        Err(e) => return Err(format!("cannot read the patch: {e}")),
    };
    let old = base
        .map_or(Ok(Vec::new()), fs::read)
        .map_err(|e| format!("cannot read the installed file: {e}"))?;
    let target = staging.join(&entry.path);
    let write_err = |e: io::Error| format!("cannot write the rebuilt file: {e}");
    fs::create_dir_all(target.parent().expect("inside the staging folder")).map_err(write_err)?;
    let file: File = OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(&target)
        .map_err(write_err)?;
    let mut out = BufWriter::new(file);
    // Forced to disk like a file extracted from the complete archive: the caller activates
    // the rebuilt version right after its verification.
    let done = unpack(&frame, &old, entry, &mut out)
        .and_then(|()| out.flush().map_err(write_err))
        .and_then(|()| out.get_ref().sync_all().map_err(write_err));
    drop(out);
    if done.is_err() {
        // Created just above by this run, so nothing of the player is removed.
        let _ = fs::remove_file(&target);
    }
    done
}

/// Rebuild into `staging` the files of `manifest` that `install` does not have yet.
/// `install` and `patch` are only read.
pub fn expand(
    install: &Path,
    patch: &Path,
    manifest: &Manifest,
    staging: &Path,
    local_dirs: &[String],
) -> Result<ExpandReport, String> {
    let installed =
        scan(install, local_dirs).map_err(|e| format!("cannot read {}: {e}", install.display()))?;
    let on_disk: BTreeMap<String, PathBuf> = installed
        .files
        .into_iter()
        .map(|(rel, full)| (key(&rel), full))
        .collect();
    prepare_output(staging, &[install, patch])?;
    let mut r = ExpandReport::default();
    // One file at a time: the old file and its patch are held in memory.
    for e in &manifest.files {
        let base = on_disk.get(&key(&e.path));
        if let Some(full) = base
            && fs::metadata(full).is_ok_and(|m| m.len() == e.size)
            && hash_file(full).is_ok_and(|(_, h)| h == e.sha256)
        {
            r.up_to_date += 1;
            continue;
        }
        let done = if has_symlink_in_path(install, &e.path) {
            Err("reached through a symbolic link".to_string())
        } else {
            rebuild(base, patch, staging, e)
        };
        match done {
            Ok(()) => r.rebuilt.push(e.path.clone()),
            Err(why) => r.failed.push((e.path.clone(), why)),
        }
    }
    Ok(r)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::repair::{Options, repair};
    use crate::{parse_manifest, verify};
    use tempfile::TempDir;

    fn write(root: &Path, rel: &str, data: &[u8]) {
        let p = root.join(rel);
        fs::create_dir_all(p.parent().unwrap()).unwrap();
        fs::write(p, data).unwrap();
    }

    /// Bytes that do not compress, so that a small patch proves the old file was used.
    fn noise(seed: u64, len: usize) -> Vec<u8> {
        let mut s = seed;
        (0..len)
            .map(|_| {
                s ^= s << 13;
                s ^= s >> 7;
                s ^= s << 17;
                s as u8
            })
            .collect()
    }

    struct Setup {
        dir: TempDir,
        manifest: Manifest,
        report: MakeReport,
    }

    impl Setup {
        /// An old release, a new one, their patch, and an install of the old one.
        fn new() -> Self {
            let dir = TempDir::new().unwrap();
            let d = dir.path();
            let old = noise(1, 300_000);
            let mut new = old.clone();
            new.splice(100_000..100_000, *b"inserted, so everything after it moves");
            for root in ["old", "install"] {
                write(&d.join(root), "Paks/a.ucas", &old);
                write(&d.join(root), "same.dll", b"same");
                write(&d.join(root), "gone.txt", b"gone");
            }
            write(&d.join("install"), "Saved/player.sav", b"mine");
            write(&d.join("new"), "Paks/a.ucas", &new);
            write(&d.join("new"), "same.dll", b"same");
            write(&d.join("new"), "added/empty.txt", b"");
            write(&d.join("new"), "added/new.txt", b"new file");
            let report = make(&d.join("old"), &d.join("new"), &d.join("patch"), "2").unwrap();
            let text = fs::read_to_string(d.join("patch").join(MANIFEST_NAME)).unwrap();
            assert_eq!(
                hex(&Sha256::digest(text.as_bytes())),
                report.manifest_sha256
            );
            Setup {
                manifest: parse_manifest(&text).unwrap(),
                report,
                dir,
            }
        }

        fn p(&self, rel: &str) -> PathBuf {
            self.dir.path().join(rel)
        }

        fn expand(&self) -> Result<ExpandReport, String> {
            let local = ["saved".to_string()];
            let (install, patch) = (self.p("install"), self.p("patch"));
            expand(&install, &patch, &self.manifest, &self.p("staging"), &local)
        }

        fn failure(&self) -> String {
            let r = self.expand().unwrap();
            assert_eq!(r.failed.len(), 1, "{r:?}");
            assert_eq!(r.failed[0].0, "Paks/a.ucas");
            assert!(!self.p("staging/Paks/a.ucas").exists());
            r.failed[0].1.clone()
        }
    }

    #[test]
    fn a_shifted_file_costs_only_what_changed() {
        let s = Setup::new();
        assert_eq!(s.report.unchanged, 1);
        assert_eq!(s.report.dropped, ["gone.txt"]);
        let ucas = s.report.written.iter().find(|w| w.0 == "Paks/a.ucas");
        assert!(ucas.unwrap().1 < 2_000, "{:?}", s.report);
    }

    #[test]
    fn patch_then_repair_gives_the_new_release() {
        let s = Setup::new();
        let r = s.expand().unwrap();
        assert_eq!((r.up_to_date, r.rebuilt.len()), (1, 3), "{r:?}");
        assert!(r.failed.is_empty());
        let (install, local) = (s.p("install"), ["saved".to_string()]);
        let opts = Options::new(&install, true);
        let done = repair(&install, &s.manifest, &s.p("staging"), &local, &opts).unwrap();
        assert!(done.is_complete(), "{done:?}");
        let after = verify(&install, &s.manifest, &local).unwrap();
        assert_eq!((after.ok, after.unknown), (4, vec!["gone.txt".to_string()]));
        assert_eq!(fs::read(s.p("install/Saved/player.sav")).unwrap(), b"mine");
    }

    #[test]
    fn expand_never_writes_to_the_install() {
        let s = Setup::new();
        let before = build_manifest(&s.p("old"), "x").unwrap();
        s.expand().unwrap();
        let after = verify(&s.p("install"), &before, &["saved".to_string()]).unwrap();
        assert!(after.is_clean(), "{after:?}");
    }

    #[test]
    fn a_damaged_install_is_refused() {
        let s = Setup::new();
        let mut bytes = fs::read(s.p("install/Paks/a.ucas")).unwrap();
        bytes[5] ^= 1;
        fs::write(s.p("install/Paks/a.ucas"), bytes).unwrap();
        assert!(s.failure().contains("not the one this patch was made from"));
    }

    #[test]
    fn a_damaged_patch_is_refused() {
        let s = Setup::new();
        let file = patch_file(&s.p("patch"), "Paks/a.ucas");
        let bytes = fs::read(&file).unwrap();
        fs::write(&file, &bytes[..bytes.len() / 2]).unwrap();
        s.failure();
    }

    #[test]
    fn a_patch_of_another_size_is_not_unpacked() {
        let s = Setup::new();
        let bomb = compress(&vec![0; 50_000_000], &[]).unwrap();
        fs::write(patch_file(&s.p("patch"), "Paks/a.ucas"), bomb).unwrap();
        assert!(s.failure().contains("another size"));
    }

    #[test]
    fn a_file_outside_the_patch_needs_a_full_copy() {
        let s = Setup::new();
        fs::write(s.p("install/same.dll"), b"SAME").unwrap();
        let r = s.expand().unwrap();
        assert_eq!(r.failed.len(), 1);
        assert_eq!(r.failed[0].0, "same.dll");
        assert!(r.failed[0].1.contains("not part of this patch"));
    }

    #[test]
    fn output_folders_must_be_new_and_separate() {
        let s = Setup::new();
        let make_to = |out: &str| make(&s.p("old"), &s.p("new"), &s.p(out), "2").unwrap_err();
        assert!(make_to("patch").contains("not empty"));
        assert!(make_to("new/patch").contains("separate"));
        assert!(!s.p("new/patch").exists());
        let into = |out: &str| {
            let out = s.p(out);
            expand(&s.p("install"), &s.p("patch"), &s.manifest, &out, &[]).unwrap_err()
        };
        assert!(into("install/staging").contains("separate"));
        assert!(into("patch/staging").contains("separate"));
        assert!(into("old").contains("not empty"));
    }
}
