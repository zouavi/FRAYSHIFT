//! Integrity manifest builder, verifier and targeted repair for a RIXE install folder.
//!
//! Complements `Tools/release/check_windows_zip.py` (which only checks archive
//! paths) by hashing the real file contents of an extracted or installed build.
//! `build_manifest` and `verify` are read-only diagnostics: they never write into,
//! repair or delete the checked folder (spec 44.1, diagnostic mode). Repair lives
//! in the separate, opt-in [`repair`] module. Manifests are not signed yet: pin
//! them with a trusted SHA-256 instead (see `sha256_of_file`).

use rayon::prelude::*;
use serde_json::{Value, json};
use sha2::{Digest, Sha256};
use std::collections::{BTreeMap, BTreeSet};
use std::fs::{self, File};
use std::io::{self, Read};
use std::path::{Path, PathBuf};

pub mod archive;
pub mod patch;
pub mod repair;

pub const FORMAT: u64 = 1;

/// Folders that must never ship (same list as `check_windows_zip.py`).
const PRIVATE_DIRS: &[&str] = &[
    ".git",
    ".idea",
    ".vs",
    "intermediate",
    "saved",
    "deriveddatacache",
    "appdata",
    "crashreports",
];
const PRIVATE_SUFFIXES: &[&str] = &[".log", ".sav", ".dmp", ".pem", ".key", ".pfx", ".p12"];
const PRIVATE_NAMES: &[&str] = &["career.txt", "id_rsa", "id_ed25519", "credentials.json"];
// Same explicit private-preview media exclusion as the release contents checker.
// No media content is required to validate the declared manifest digest.
const PRIVATE_PREVIEW_MEDIA_SHA256: &str =
    "c0ebdd96f527b41258dac3f0fbc65cec82595a6cb0abbc3c336e802f25150943";
// Detached local-player artifacts, kept in parity with the release ZIP checker.
const PLAYER_DIRS: &[&str] = &["rixelocal", "rixesafety", "savegames", "crashes", "logs"];
const PLAYER_NAMES: &[&str] = &[
    "career.txt",
    "career.bak",
    "matches.txt",
    "matches.bak",
    "profile.txt",
    "profile.bak",
    "friends.txt",
    "friends.bak",
    "servers.txt",
    "servers.bak",
    "blocked.txt",
    "backupfolder.txt",
    "graphics.json",
    "graphics.json.bak",
    "logcleanuppending.txt",
    "pseudonym.txt",
    "pseudonym.bak",
    "controlprofiles.json",
    "controlprofiles.json.bak",
    "loadingscreen.jpg",
    "loadingscreen.txt",
    "serverbans.txt",
    "serveradmin.log.old",
    "display-before.txt",
    "rixeepic.txt",
    "gameusersettings.ini",
];

/// Folder names a player's own data lives in: ignored by `verify`, never deleted.
pub const DEFAULT_LOCAL_DIRS: &[&str] = &["saved"];

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Entry {
    pub path: String,
    pub size: u64,
    pub sha256: String,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Manifest {
    pub version: String,
    pub files: Vec<Entry>,
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct Report {
    pub checked: usize,
    pub ok: usize,
    pub missing: Vec<String>,
    pub size_mismatch: Vec<String>,
    pub hash_mismatch: Vec<String>,
    pub unreadable: Vec<String>,
    /// Files in the folder that the manifest does not list. Reported, never removed.
    pub unknown: Vec<String>,
    pub private: Vec<String>,
    pub symlinks: Vec<String>,
    pub local_ignored: usize,
}

impl Report {
    pub fn anomalies(&self) -> usize {
        self.missing.len()
            + self.size_mismatch.len()
            + self.hash_mismatch.len()
            + self.unreadable.len()
            + self.unknown.len()
            + self.private.len()
            + self.symlinks.len()
    }

    pub fn is_clean(&self) -> bool {
        self.anomalies() == 0
    }

    pub fn to_json(&self) -> Value {
        json!({
            "checked": self.checked,
            "ok": self.ok,
            "clean": self.is_clean(),
            "missing": self.missing,
            "size_mismatch": self.size_mismatch,
            "hash_mismatch": self.hash_mismatch,
            "unreadable": self.unreadable,
            "unknown": self.unknown,
            "private": self.private,
            "symlinks": self.symlinks,
            "local_ignored": self.local_ignored,
        })
    }
}

/// SHA-256 and size of one file, streamed so large `.pak` files stay out of memory.
pub fn hash_file(path: &Path) -> io::Result<(u64, String)> {
    let mut file = File::open(path)?;
    let mut hasher = Sha256::new();
    let mut buf = vec![0u8; 1 << 20];
    let mut size = 0u64;
    loop {
        let n = file.read(&mut buf)?;
        if n == 0 {
            break;
        }
        hasher.update(&buf[..n]);
        size += n as u64;
    }
    Ok((size, hex(&hasher.finalize())))
}

pub fn sha256_of_file(path: &Path) -> io::Result<String> {
    hash_file(path).map(|(_, h)| h)
}

fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}

/// Names that Windows opens as a device, whatever the folder or the extension.
fn is_device_name(part: &str) -> bool {
    let stem = part
        .split('.')
        .next()
        .unwrap_or("")
        .trim_end()
        .to_lowercase();
    let numbered = |p: &str| {
        stem.strip_prefix(p).is_some_and(|n| {
            matches!(n.chars().next(), Some('0'..='9' | '¹' | '²' | '³')) && n.chars().count() == 1
        })
    };
    matches!(
        stem.as_str(),
        "con" | "prn" | "aux" | "nul" | "conin$" | "conout$"
    ) || numbered("com")
        || numbered("lpt")
}

/// A manifest path is relative, uses `/`, and has no empty, `.`, `..`, drive or device parts.
pub fn is_safe_rel(path: &str) -> bool {
    !path.is_empty()
        && !path.contains('\\')
        && !path.contains('\0')
        && path.split('/').all(|p| {
            !p.is_empty()
                && p != "."
                && p != ".."
                && !p.contains(':')
                && !is_device_name(p)
                && p == p.trim_end_matches([' ', '.'])
                && !p.chars().any(|c| (c as u32) < 32 || "<>\"|?*".contains(c))
        })
}

fn key(path: &str) -> String {
    path.to_lowercase()
}

fn is_generated_stamp(s: &str) -> bool {
    let digits = |part: &str| !part.is_empty() && part.bytes().all(|b| b.is_ascii_digit());
    let mut parts = s.split('-');
    let Some(date) = parts.next() else {
        return false;
    };
    let Some(time) = parts.next() else {
        return false;
    };
    date.len() == 8
        && digits(date)
        && time.len() == 6
        && digits(time)
        && parts.next().is_none_or(digits)
        && parts.next().is_none()
}

fn is_trial_record(leaf: &str) -> bool {
    let Some((id, course)) = leaf.split_once('-') else {
        return false;
    };
    (id == "guest" || (id.len() == 32 && id.bytes().all(|b| b.is_ascii_hexdigit())))
        && ["canopy-", "drift-"].iter().any(|p| {
            course.strip_prefix(p).is_some_and(|s| {
                matches!(
                    s,
                    "v3-open-move2.txt" | "v2-flow-easy-move2.txt" | "v2-flow-hard-move2.txt"
                )
            })
        })
}

fn is_player_data(parts: &[String], leaf: &str) -> bool {
    // RixeSaveFile::Write appends one .tmp suffix to the destination.
    let leaf = leaf.strip_suffix(".tmp").unwrap_or(leaf);
    if parts.iter().any(|p| PLAYER_DIRS.contains(&p.as_str()))
        || PLAYER_NAMES.contains(&leaf)
        || [".rixe", ".sav", ".sav.bak"]
            .iter()
            .any(|s| leaf.ends_with(s))
        || is_trial_record(leaf)
    {
        return true;
    }
    let Some((stem, ext)) = leaf.rsplit_once('.') else {
        return false;
    };
    if matches!(ext, "csv" | "json")
        && stem
            .strip_prefix("rixe-statistiques-")
            .is_some_and(|s| is_generated_stamp(s.strip_suffix("-parties").unwrap_or(s)))
    {
        return true;
    }
    let Some((base, suffix)) = stem.split_once('.') else {
        return false;
    };
    matches!(ext, "txt" | "bak" | "json")
        && matches!(
            base,
            "career"
                | "matches"
                | "profile"
                | "friends"
                | "servers"
                | "blocked"
                | "version"
                | "graphics"
                | "pseudonym"
                | "controlprofiles"
        )
        && ["corrupt-", "conflict-", "before-import-", "illisible-"]
            .iter()
            .any(|prefix| suffix.strip_prefix(prefix).is_some_and(is_generated_stamp))
}

pub fn is_private(rel: &str) -> bool {
    let parts: Vec<String> = rel.split('/').map(str::to_lowercase).collect();
    let leaf = parts.last().map(String::as_str).unwrap_or("");
    parts.iter().any(|p| PRIVATE_DIRS.contains(&p.as_str()))
        || PRIVATE_NAMES.contains(&leaf)
        || is_player_data(&parts, leaf)
        || leaf == "drift.wav"
        || leaf == ".env"
        || leaf.starts_with(".env.")
        || PRIVATE_SUFFIXES.iter().any(|s| leaf.ends_with(s))
}

fn is_local(rel: &str, local_dirs: &[String]) -> bool {
    rel.split('/')
        .any(|p| local_dirs.iter().any(|d| d.eq_ignore_ascii_case(p)))
}

#[derive(Default)]
struct Scan {
    files: BTreeMap<String, PathBuf>,
    symlinks: Vec<String>,
    local_ignored: usize,
    invalid: Vec<String>,
}

fn scan(root: &Path, local_dirs: &[String]) -> io::Result<Scan> {
    let mut out = Scan::default();
    let mut stack = vec![(root.to_path_buf(), String::new())];
    while let Some((dir, prefix)) = stack.pop() {
        for entry in fs::read_dir(&dir)? {
            let entry = entry?;
            let name = entry.file_name().to_string_lossy().into_owned();
            let rel = if prefix.is_empty() {
                name
            } else {
                format!("{prefix}/{name}")
            };
            let kind = entry.file_type()?; // does not follow symlinks
            if kind.is_symlink() {
                out.symlinks.push(rel);
            } else if !is_safe_rel(&rel) {
                out.invalid.push(rel);
            } else if is_local(&rel, local_dirs) {
                if kind.is_file() {
                    out.local_ignored += 1;
                } else if kind.is_dir() {
                    stack.push((entry.path(), rel));
                }
            } else if kind.is_dir() {
                stack.push((entry.path(), rel));
            } else if kind.is_file() {
                out.files.insert(rel, entry.path());
            }
        }
    }
    Ok(out)
}

/// Hash every file under `root`. Fails if the folder holds a private, development-only,
/// symlinked or unsafe path, so a clean manifest also means a clean release folder.
pub fn build_manifest(root: &Path, version: &str) -> Result<Manifest, String> {
    let s = scan(root, &[]).map_err(|e| format!("cannot read {}: {e}", root.display()))?;
    let mut problems: Vec<String> = Vec::new();
    problems.extend(s.symlinks.iter().map(|p| format!("symbolic link: {p}")));
    problems.extend(s.invalid.iter().map(|p| format!("invalid path: {p}")));
    problems.extend(
        s.files
            .keys()
            .filter(|p| is_private(p))
            .map(|p| format!("private or development-only path: {p}")),
    );
    let mut seen = BTreeSet::new();
    for p in s.files.keys() {
        if !seen.insert(key(p)) {
            problems.push(format!("duplicate path ignoring case: {p}"));
        }
    }
    if !problems.is_empty() {
        return Err(problems.join("\n"));
    }
    let hashed: Vec<Result<Entry, String>> = s
        .files
        .par_iter()
        .map(|(rel, full)| {
            hash_file(full)
                .map(|(size, sha256)| Entry {
                    path: rel.clone(),
                    size,
                    sha256,
                })
                .map_err(|e| format!("cannot read {rel}: {e}"))
        })
        .collect();
    let mut files = Vec::with_capacity(hashed.len());
    for h in hashed {
        let entry = h?;
        if entry.sha256 == PRIVATE_PREVIEW_MEDIA_SHA256 {
            return Err("private-preview-only media digest".into());
        }
        files.push(entry);
    }
    Ok(Manifest {
        version: version.to_string(),
        files,
    })
}

pub fn manifest_to_json(m: &Manifest) -> String {
    let files: Vec<Value> = m
        .files
        .iter()
        .map(|e| json!({"path": e.path, "size": e.size, "sha256": e.sha256}))
        .collect();
    let mut text = serde_json::to_string_pretty(&json!({
        "format": FORMAT,
        "version": m.version,
        "files": files,
    }))
    .expect("manifest serialises");
    text.push('\n');
    text
}

pub fn parse_manifest(text: &str) -> Result<Manifest, String> {
    let v: Value =
        serde_json::from_str(text).map_err(|e| format!("manifest is not valid JSON: {e}"))?;
    if v["format"].as_u64() != Some(FORMAT) {
        return Err(format!("unsupported manifest format (expected {FORMAT})"));
    }
    let version = v["version"]
        .as_str()
        .ok_or("manifest has no version")?
        .to_string();
    let list = v["files"].as_array().ok_or("manifest has no files list")?;
    let mut seen = BTreeSet::new();
    let mut files = Vec::with_capacity(list.len());
    for (i, f) in list.iter().enumerate() {
        let path = f["path"].as_str().ok_or(format!("entry {i}: no path"))?;
        if !is_safe_rel(path) {
            return Err(format!("entry {i}: unsafe path {path:?}"));
        }
        if is_private(path) {
            return Err(format!("entry {i}: private or development-only path"));
        }
        let size = f["size"].as_u64().ok_or(format!("entry {i}: no size"))?;
        let sha = f["sha256"]
            .as_str()
            .ok_or(format!("entry {i}: no sha256"))?;
        if sha.len() != 64
            || !sha
                .bytes()
                .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
        {
            return Err(format!("entry {i}: sha256 must be 64 lowercase hex digits"));
        }
        if sha == PRIVATE_PREVIEW_MEDIA_SHA256 {
            return Err(format!("entry {i}: private-preview-only media digest"));
        }
        if !seen.insert(key(path)) {
            return Err(format!("entry {i}: duplicate path {path:?}"));
        }
        files.push(Entry {
            path: path.to_string(),
            size,
            sha256: sha.to_string(),
        });
    }
    Ok(Manifest { version, files })
}

/// Compare `root` with `manifest`. Read-only.
pub fn verify(root: &Path, manifest: &Manifest, local_dirs: &[String]) -> Result<Report, String> {
    let s = scan(root, local_dirs).map_err(|e| format!("cannot read {}: {e}", root.display()))?;
    let on_disk: BTreeMap<String, (&String, &PathBuf)> = s
        .files
        .iter()
        .map(|(rel, full)| (key(rel), (rel, full)))
        .collect();
    let listed: BTreeSet<String> = manifest.files.iter().map(|e| key(&e.path)).collect();

    enum Outcome {
        Ok,
        Missing,
        Size,
        Hash,
        Unreadable,
    }
    let outcomes: Vec<(&Entry, Outcome)> = manifest
        .files
        .par_iter()
        .map(|e| {
            let Some((_, full)) = on_disk.get(&key(&e.path)) else {
                return (e, Outcome::Missing);
            };
            match hash_file(full) {
                Err(_) => (e, Outcome::Unreadable),
                Ok((size, _)) if size != e.size => (e, Outcome::Size),
                Ok((_, h)) if h != e.sha256 => (e, Outcome::Hash),
                Ok(_) => (e, Outcome::Ok),
            }
        })
        .collect();

    let mut r = Report {
        checked: manifest.files.len(),
        local_ignored: s.local_ignored,
        symlinks: s.symlinks,
        ..Report::default()
    };
    r.unknown.extend(s.invalid);
    for (e, o) in outcomes {
        match o {
            Outcome::Ok => r.ok += 1,
            Outcome::Missing => r.missing.push(e.path.clone()),
            Outcome::Size => r.size_mismatch.push(e.path.clone()),
            Outcome::Hash => r.hash_mismatch.push(e.path.clone()),
            Outcome::Unreadable => r.unreadable.push(e.path.clone()),
        }
    }
    for (k, (rel, _)) in &on_disk {
        if !listed.contains(k) {
            r.unknown.push((*rel).clone());
        }
        if is_private(rel) {
            r.private.push((*rel).clone());
        }
    }
    r.symlinks.sort();
    r.unknown.sort();
    r.private.sort();
    Ok(r)
}

#[cfg(test)]
mod tests {
    use super::*;
    use tempfile::TempDir;

    fn write(root: &Path, rel: &str, data: &[u8]) {
        let p = root.join(rel);
        fs::create_dir_all(p.parent().unwrap()).unwrap();
        fs::write(p, data).unwrap();
    }

    fn sample() -> TempDir {
        let d = TempDir::new().unwrap();
        write(d.path(), "fps.exe", b"exe");
        write(d.path(), "fps/Content/Paks/a.pak", b"pak data");
        d
    }

    fn local() -> Vec<String> {
        DEFAULT_LOCAL_DIRS.iter().map(|s| s.to_string()).collect()
    }

    #[test]
    fn sha256_known_vector() {
        let d = TempDir::new().unwrap();
        write(d.path(), "abc", b"abc");
        assert_eq!(
            sha256_of_file(&d.path().join("abc")).unwrap(),
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
        );
    }

    #[test]
    fn round_trip_is_clean() {
        let d = sample();
        let m = build_manifest(d.path(), "1.0.0").unwrap();
        assert_eq!(m.files.len(), 2);
        let parsed = parse_manifest(&manifest_to_json(&m)).unwrap();
        assert_eq!(parsed, m);
        let r = verify(d.path(), &parsed, &local()).unwrap();
        assert!(r.is_clean(), "{r:?}");
        assert_eq!(r.ok, 2);
    }

    #[test]
    fn detects_missing_corrupt_changed_and_unknown() {
        let d = sample();
        write(d.path(), "extra.dll", b"x");
        let mut m = build_manifest(d.path(), "1").unwrap();
        m.files.push(Entry {
            path: "gone.pak".into(),
            size: 1,
            sha256: "0".repeat(64),
        });
        write(d.path(), "fps/Content/Paks/a.pak", b"pak dat!"); // same size, other bytes
        write(d.path(), "fps.exe", b"longer exe"); // other size
        let r = verify(d.path(), &m, &local()).unwrap();
        assert_eq!(r.missing, vec!["gone.pak"]);
        assert_eq!(r.hash_mismatch, vec!["fps/Content/Paks/a.pak"]);
        assert_eq!(r.size_mismatch, vec!["fps.exe"]);
        assert!(r.unknown.is_empty(), "extra.dll was in the manifest");
        write(d.path(), "new.bin", b"y");
        let r = verify(d.path(), &m, &local()).unwrap();
        assert_eq!(r.unknown, vec!["new.bin"]);
        assert!(d.path().join("new.bin").exists(), "verify must not delete");
    }

    #[test]
    fn player_data_is_ignored_not_flagged() {
        let d = sample();
        let m = build_manifest(d.path(), "1").unwrap();
        write(d.path(), "fps/Saved/Config/career.txt", b"xp");
        write(d.path(), "fps/Saved/Logs/fps.log", b"log");
        let r = verify(d.path(), &m, &local()).unwrap();
        assert!(r.is_clean(), "{r:?}");
        assert_eq!(r.local_ignored, 2);
    }

    #[test]
    fn manifest_refuses_private_files() {
        let d = sample();
        write(d.path(), "fps/Saved/Logs/fps.log", b"log");
        write(d.path(), "keys/server.pem", b"secret");
        let err = build_manifest(d.path(), "1").unwrap_err();
        assert!(err.contains("fps/Saved/Logs/fps.log"), "{err}");
        assert!(err.contains("keys/server.pem"), "{err}");
    }

    #[test]
    fn unsafe_manifests_are_rejected() {
        let good = "0".repeat(64);
        for path in [
            "../x",
            "/abs",
            "a\\b",
            "C:/x",
            "a//b",
            "a/./b",
            "a/b.",
            "",
            "NUL",
            "a/con.txt",
            "x/COM1",
            "lpt9.pak",
        ] {
            let text = json!({"format": 1, "version": "1",
                "files": [{"path": path, "size": 1, "sha256": good}]})
            .to_string();
            assert!(parse_manifest(&text).is_err(), "accepted {path:?}");
        }
        let bad_hash = json!({"format": 1, "version": "1",
            "files": [{"path": "a", "size": 1, "sha256": "ABC"}]})
        .to_string();
        assert!(parse_manifest(&bad_hash).is_err());
        let dup = json!({"format": 1, "version": "1", "files": [
            {"path": "A", "size": 1, "sha256": good}, {"path": "a", "size": 1, "sha256": good}]})
        .to_string();
        assert!(parse_manifest(&dup).is_err());
        assert!(parse_manifest("{\"format\": 2}").is_err());
        assert!(parse_manifest("nope").is_err());
    }

    #[test]
    fn ordinary_names_close_to_device_names_are_allowed() {
        for p in [
            "console.exe",
            "a/common.pak",
            "com10.txt",
            "null",
            "x/auxiliary",
        ] {
            assert!(is_safe_rel(p), "refused {p:?}");
        }
    }

    #[test]
    fn detached_local_player_artifacts_are_private() {
        for path in [
            "detached/Matches.txt",
            "detached/CAREER.BAK",
            "detached/Profile.txt",
            "detached/Friends.txt",
            "detached/Servers.txt.tmp",
            "detached/Blocked.txt",
            "detached/BackupFolder.txt",
            "detached/graphics.json",
            "detached/Matches.corrupt-20270102-140000-2.txt",
            "detached/Friends.before-import-20270102-140000.txt",
            "detached/RIXE-Backup-20270102-140000.rixe",
            "detached/RIXE-Statistiques-20270102-140000-parties.csv",
            "detached/RixeLocal/renamed.txt",
            "detached/RixeSafety/renamed.txt",
            "detached/SaveGames/renamed.txt",
        ] {
            assert!(is_private(path), "{path}");
            let text = json!({"format": FORMAT, "version": "1",
                "files": [{"path": path, "size": 1, "sha256": "0".repeat(64)}]})
            .to_string();
            assert_eq!(
                parse_manifest(&text).unwrap_err(),
                "entry 0: private or development-only path"
            );
        }
        for path in [
            "docs/Version.txt",
            "docs/Profile.txt.example",
            "licences/third-party/RIXE-Statistiques-format.txt",
        ] {
            assert!(!is_private(path), "{path}");
        }
        let d = sample();
        write(d.path(), "detached/Matches.txt", b"invented match history");
        assert!(build_manifest(d.path(), "1").is_err());
    }

    #[test]
    fn all_known_managed_player_artifacts_including_temps() {
        for path in [
            "detached/Pseudonym.txt",
            "detached/Pseudonym.bak.tmp",
            "detached/Pseudonym.corrupt-20270102-140000.txt.tmp",
            "detached/ControlProfiles.json",
            "detached/ControlProfiles.json.bak.tmp",
            "detached/ControlProfiles.conflict-20270102-140000-2.json",
            "detached/graphics.json.bak",
            "detached/LoadingScreen.jpg",
            "detached/LoadingScreen.txt.tmp",
            "detached/ServerBans.txt",
            "detached/ServerAdmin.log.old",
            "detached/display-before.txt",
            "detached/RixeEpic.txt",
            "detached/GameUserSettings.ini",
            "detached/EnhancedInputUserSettings.sav.bak.tmp",
            "detached/RIXE-Statistiques-20270102-140000-parties.csv.tmp",
            "detached/RIXE-Statistiques-20270102-140000.json.tmp",
            "detached/RIXE-Backup-20270102-140000.rixe.tmp",
            "detached/0123456789abcdef0123456789abcdef-Canopy-v3-open-move2.txt.tmp",
            "detached/Guest-Drift-v2-flow-hard-move2.txt",
            "detached/Crashes/crash.xml",
            "detached/Logs/ServerAdmin.log.old",
        ] {
            assert!(is_private(path), "{path}");
            let declared = json!({"format": FORMAT, "version": "1", "files": [{"path": path, "size": 1, "sha256": "0".repeat(64)}]}).to_string();
            assert!(parse_manifest(&declared).is_err(), "{path}");
        }
        for path in [
            "docs/Version.txt",
            "docs/LoadingScreen.jpg.example",
            "DefaultGameUserSettings.ini",
            "notes.tmp",
        ] {
            assert!(!is_private(path), "{path}");
        }
    }

    #[test]
    fn known_private_preview_media_is_not_distributable() {
        assert!(is_private("Audio/DRIFT.WAV"));
        assert!(!is_private("Audio/other.wav"));
        let d = sample();
        write(d.path(), "Audio/DRIFT.WAV", b"synthetic test, not media");
        assert!(build_manifest(d.path(), "1").is_err());
        let declared = json!({"format": FORMAT, "version": "1", "files": [
            {"path": "Audio/renamed.wav", "size": 1,
             "sha256": "c0ebdd96f527b41258dac3f0fbc65cec82595a6cb0abbc3c336e802f25150943"}
        ]})
        .to_string();
        assert_eq!(
            parse_manifest(&declared).unwrap_err(),
            "entry 0: private-preview-only media digest"
        );
    }

    #[test]
    fn private_rules_match_the_zip_checker() {
        for p in [
            "Intermediate/x",
            "a/.git/b",
            "x.LOG",
            ".env",
            ".env.local",
            "k/id_rsa",
            "d/a.dmp",
        ] {
            assert!(is_private(p), "{p}");
        }
        for p in [
            "fps.exe",
            "fps/Content/Paks/a.pak",
            "envfile.txt",
            "logo.png",
        ] {
            assert!(!is_private(p), "{p}");
        }
    }

    #[cfg(unix)]
    #[test]
    fn symlinks_are_reported_not_followed() {
        let d = sample();
        std::os::unix::fs::symlink("/etc", d.path().join("link")).unwrap();
        assert!(
            build_manifest(d.path(), "1")
                .unwrap_err()
                .contains("symbolic link")
        );
    }
}
