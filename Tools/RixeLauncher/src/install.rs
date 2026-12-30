//! Versioned installation. Only a verified, complete new payload becomes active.
//! No deletion or mutation of old installs or the profile directory.
use crate::release::{Release, verify_release};
use rixe_integrity::{Manifest, hash_file, is_private, is_safe_rel, parse_manifest, verify};
use serde_json::{Value, json};
use sha2::{Digest, Sha256};
use std::{
    fs::{self, File, OpenOptions},
    io::{self, Read, Write},
    path::{Path, PathBuf},
    time::{SystemTime, UNIX_EPOCH},
};
use zip::ZipArchive;

type R<T> = Result<T, String>;
fn err(e: impl std::fmt::Display) -> String {
    e.to_string()
}
fn ordinary(path: &Path) -> R<()> {
    let m = fs::symlink_metadata(path).map_err(err)?;
    if m.file_type().is_symlink() {
        return Err("symbolic link refused".into());
    }
    #[cfg(windows)]
    {
        use std::os::windows::fs::MetadataExt;
        if m.file_attributes() & 0x400 != 0 {
            return Err("reparse point refused".into());
        }
    }
    Ok(())
}
fn directory(path: &Path) -> R<()> {
    ordinary(path)?;
    if !path.is_dir() {
        return Err("not a directory".into());
    }
    Ok(())
}
fn ensure_dirs(base: &Path, rel: &Path) -> R<PathBuf> {
    let mut cur = base.to_path_buf();
    directory(&cur)?;
    for component in rel.components() {
        let std::path::Component::Normal(c) = component else {
            return Err("invalid directory path".into());
        };
        cur.push(c);
        match fs::create_dir(&cur) {
            Ok(()) => {}
            Err(e) if e.kind() == io::ErrorKind::AlreadyExists => {}
            Err(e) => return Err(err(e)),
        }
        directory(&cur)?;
    }
    Ok(cur)
}
fn write_new(path: &Path, bytes: &[u8]) -> R<()> {
    let mut f = OpenOptions::new()
        .write(true)
        .create_new(true)
        .open(path)
        .map_err(err)?;
    f.write_all(bytes).map_err(err)?;
    f.sync_all().map_err(err)
}
fn read_small(path: &Path, max: u64) -> R<Vec<u8>> {
    ordinary(path)?;
    let f = File::open(path).map_err(err)?;
    if !f.metadata().map_err(err)?.is_file() {
        return Err("not an ordinary file".into());
    }
    let mut b = Vec::new();
    f.take(max + 1).read_to_end(&mut b).map_err(err)?;
    if b.len() as u64 > max {
        return Err("metadata too large".into());
    }
    Ok(b)
}
fn nonce() -> R<String> {
    Ok(format!(
        "{}-{}",
        std::process::id(),
        SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map_err(err)?
            .as_nanos()
    ))
}
fn version_id(r: &Release) -> String {
    format!("{}-{}", r.sequence, &r.archive.sha256[..16])
}
fn id_valid(s: &str) -> bool {
    let Some((n, h)) = s.split_once('-') else {
        return false;
    };
    n.parse::<u64>().is_ok_and(|v| v > 0)
        && h.len() == 16
        && h.bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
}

struct State {
    generation: u64,
    highest: u64,
    current: Option<String>,
}
/// Caller supplies the launcher install root; open accepts only an existing ordinary directory.
/// Profile files are deliberately never read, copied, removed or passed to the ZIP extractor.
pub struct InstallRoot {
    root: PathBuf,
    _lock: File,
}
impl InstallRoot {
    pub fn open(path: &Path) -> R<Self> {
        // Check the spelling before canonicalization so junctions in the path cannot redirect writes.
        if !path.is_absolute() {
            return Err("absolute install path required".into());
        }
        for p in path.ancestors() {
            if !p.as_os_str().is_empty() {
                directory(p)?;
            }
        }
        let root = path.canonicalize().map_err(err)?;
        let lock = root.join("launcher.lock");
        if fs::symlink_metadata(&lock).is_ok() {
            ordinary(&lock)?;
        }
        let f = OpenOptions::new()
            .read(true)
            .write(true)
            .create(true)
            .truncate(false)
            .open(&lock)
            .map_err(err)?;
        f.try_lock()
            .map_err(|_| "another launcher operation is active".to_string())?;
        for name in [
            "versions",
            "activations",
            "profiles",
            "downloads",
            "repair-backups",
            "launcher-versions",
        ] {
            ensure_dirs(&root, Path::new(name))?;
        }
        Ok(Self { root, _lock: f })
    }
    fn state(&self) -> R<State> {
        let mut state = State {
            generation: 0,
            highest: 0,
            current: None,
        };
        let dir = self.root.join("activations");
        directory(&dir)?;
        for e in fs::read_dir(dir).map_err(err)? {
            let e = e.map_err(err)?;
            let name = e.file_name().to_string_lossy().to_string();
            // Incomplete temporary files are uncommitted and deliberately ignored.
            let Some(stem) = name.strip_suffix(".json") else {
                continue;
            };
            let n = stem
                .parse::<u64>()
                .map_err(|_| "invalid activation generation")?;
            if n == 0 {
                return Err("invalid activation generation".into());
            }
            let v: Value = serde_json::from_slice(&read_small(&e.path(), 4096)?).map_err(err)?;
            let id = v["version_id"]
                .as_str()
                .ok_or("invalid activation version")?;
            if !id_valid(id) || v["generation"].as_u64() != Some(n) {
                return Err("invalid activation record".into());
            }
            let sequence = id.split_once('-').unwrap().0.parse::<u64>().map_err(err)?;
            state.highest = state.highest.max(sequence);
            if n > state.generation {
                state.generation = n;
                state.current = Some(id.into());
            }
        }
        Ok(state)
    }
    fn activate(&self, id: &str) -> R<()> {
        let generation = self
            .state()?
            .generation
            .checked_add(1)
            .ok_or("activation counter exhausted")?;
        let dir = self.root.join("activations");
        directory(&dir)?;
        let temp = dir.join(format!(".activation-{}.tmp", nonce()?));
        let final_path = dir.join(format!("{generation}.json"));
        write_new(
            &temp,
            &serde_json::to_vec(&json!({"generation":generation,"version_id":id})).map_err(err)?,
        )?;
        // Rename only to an absent, monotonically numbered new entry; old entries stay intact.
        if final_path.exists() {
            return Err("activation generation exists".into());
        }
        fs::rename(&temp, &final_path).map_err(err)
    }
    fn launcher_records(&self, key: &[u8; 32]) -> R<Vec<(u64, String)>> {
        let dir = self.root.join("launcher-versions");
        directory(&dir)?;
        let mut records = Vec::new();
        for entry in fs::read_dir(dir).map_err(err)? {
            let entry = entry.map_err(err)?;
            let name = entry.file_name().to_string_lossy().to_string();
            let Some(stem) = name.strip_suffix(".auth") else {
                continue;
            };
            let bytes = read_small(&entry.path(), 32 * 1024 + 64)?;
            if bytes.len() <= 64 {
                return Err("invalid launcher authorization".into());
            }
            let release = verify_release(&bytes[64..], &bytes[..64], key, 0)?;
            let update = release.launcher.ok_or("missing launcher authorization")?;
            if stem != format!("{}-{}", update.sequence, update.asset.sha256) {
                return Err("launcher authorization mismatch".into());
            }
            records.push((update.sequence, update.asset.sha256));
        }
        Ok(records)
    }
    pub fn highest_launcher_sequence(&self, key: &[u8; 32]) -> R<u64> {
        Ok(self
            .launcher_records(key)?
            .iter()
            .map(|r| r.0)
            .max()
            .unwrap_or(0))
    }
    /// A signed launcher update is stored side by side, never overwriting the running executable.
    /// Caller must provide the original verified descriptor bytes, not just asset metadata.
    pub fn prepare_launcher(
        &self,
        descriptor: &[u8],
        signature: &[u8],
        key: &[u8; 32],
        current_sequence: u64,
        download: &Path,
    ) -> R<Option<PathBuf>> {
        let rel = verify_release(descriptor, signature, key, self.highest_accepted()?)?;
        let Some(update) = rel.launcher else {
            return Ok(None);
        };
        let records = self.launcher_records(key)?;
        if records.iter().any(|(seq, hash)| {
            *seq > update.sequence || (*seq == update.sequence && *hash != update.asset.sha256)
        }) {
            return Err("older or conflicting launcher update".into());
        }
        if update.sequence <= current_sequence {
            return Ok(None);
        }
        ordinary(download)?;
        let (n, h) = hash_file(download).map_err(err)?;
        if n != update.asset.bytes || h != update.asset.sha256 {
            return Err("launcher update does not match signed descriptor".into());
        }
        let dir = self.root.join("launcher-versions");
        directory(&dir)?;
        let dest = dir.join(format!("{}-{}.exe", update.sequence, update.asset.sha256));
        if dest.exists() {
            ordinary(&dest)?;
            if hash_file(&dest).map_err(err)? != (n, h) {
                return Err("existing launcher update has been altered".into());
            }
            self.persist_launcher_auth(&dir, &update, descriptor, signature)?;
            return Ok(Some(dest));
        }
        let temp = dir.join(format!(".launcher-{}.tmp", nonce()?));
        let mut input = File::open(download).map_err(err)?;
        let mut output = OpenOptions::new()
            .create_new(true)
            .write(true)
            .open(&temp)
            .map_err(err)?;
        if io::copy(&mut (&mut input).take(n + 1), &mut output).map_err(err)? != n {
            return Err("launcher copy length mismatch".into());
        }
        output.sync_all().map_err(err)?;
        drop(output);
        if hash_file(&temp).map_err(err)? != (n, h) {
            return Err("launcher copy hash mismatch".into());
        }
        if dest.exists() {
            return Err("launcher update destination already exists".into());
        }
        fs::rename(&temp, &dest).map_err(err)?;
        self.persist_launcher_auth(&dir, &update, descriptor, signature)?;
        Ok(Some(dest))
    }
    fn persist_launcher_auth(
        &self,
        dir: &Path,
        update: &crate::release::LauncherUpdate,
        descriptor: &[u8],
        signature: &[u8],
    ) -> R<()> {
        let auth = dir.join(format!("{}-{}.auth", update.sequence, update.asset.sha256));
        if auth.exists() {
            return Ok(());
        }
        let temp = dir.join(format!(".auth-{}.tmp", nonce()?));
        let mut bytes = signature.to_vec();
        bytes.extend_from_slice(descriptor);
        write_new(&temp, &bytes)?;
        if auth.exists() {
            return Err("launcher authorization already exists".into());
        }
        fs::rename(temp, auth).map_err(err)
    }
    pub fn highest_accepted(&self) -> R<u64> {
        Ok(self.state()?.highest)
    }
    pub fn downloads_dir(&self) -> R<PathBuf> {
        let p = self.root.join("downloads");
        directory(&p)?;
        Ok(p)
    }
    pub fn current_id(&self) -> R<Option<String>> {
        Ok(self.state()?.current)
    }
    pub fn current_signed_metadata(&self, key: &[u8; 32]) -> R<(Release, Manifest, PathBuf)> {
        let id = self.current_id()?.ok_or("no installed version")?;
        let v = self.root.join("versions").join(&id);
        directory(&self.root.join("versions"))?;
        directory(&v)?;
        let rel = verify_release(
            &read_small(&v.join("release.json"), 32 * 1024)?,
            &read_small(&v.join("release.sig"), 64)?,
            key,
            0,
        )?;
        if version_id(&rel) != id {
            return Err("installed release does not match identifier".into());
        }
        let bytes = read_small(&v.join("manifest.json"), 16 * 1024 * 1024)?;
        if !rel.manifest.matches_bytes(&bytes) {
            return Err("installed manifest mismatch".into());
        }
        let manifest = parse_manifest(std::str::from_utf8(&bytes).map_err(err)?)?;
        if manifest.version != rel.version {
            return Err("installed manifest version mismatch".into());
        }
        let payload = v.join("payload");
        directory(&payload)?;
        Ok((rel, manifest, payload))
    }
    /// Repair current payload from a signed release archive; never from an unknown URL.
    /// Same existing RIXE integrity implementation, with backup outside the game and profile.
    pub fn repair_current(&self, key: &[u8; 32], zip: &Path) -> R<()> {
        let (rel, manifest, payload) = self.current_signed_metadata(key)?;
        ordinary(zip)?;
        let (n, h) = hash_file(zip).map_err(err)?;
        if n != rel.archive.bytes
            || h != rel.archive.sha256
            || !rixe_integrity::archive::verify_zip(zip, &manifest)?.is_clean()
        {
            return Err("repair source does not match signed release".into());
        }
        let folder = self
            .root
            .join("versions")
            .join(format!(".repair-{}", nonce()?));
        fs::create_dir(&folder).map_err(err)?;
        let staging = ensure_dirs(&folder, Path::new("payload"))?;
        extract(zip, &manifest, &staging)?;
        if !verify(&staging, &manifest, &[])?.is_clean() {
            return Err("repair staging failed verification".into());
        }
        let backups = self.root.join("repair-backups");
        directory(&backups)?;
        let opts = rixe_integrity::repair::Options {
            apply: true,
            backup_root: backups,
        };
        let report = rixe_integrity::repair::repair(
            &payload,
            &manifest,
            &staging,
            &["saved".to_string()],
            &opts,
        )?;
        if !report.is_complete() || !verify(&payload, &manifest, &["saved".to_string()])?.is_clean()
        {
            return Err("repair incomplete; see integrity backup".into());
        }
        Ok(())
    }
    pub fn profile_dir(&self) -> PathBuf {
        self.root.join("profiles")
    }
    /// A signed differential archive rebuilds into fresh staging from the verified old
    /// version. Per-changed-file memory is capped before calling the existing patch engine.
    /// Failure leaves the previous active version intact; caller may use the full ZIP.
    pub fn install_patch(
        &self,
        descriptor: &[u8],
        signature: &[u8],
        key: &[u8; 32],
        manifest_bytes: &[u8],
        patch_zip: &Path,
    ) -> R<String> {
        let release = verify_release(descriptor, signature, key, self.highest_accepted()?)?;
        if release.sequence <= self.highest_accepted()?
            || !release.manifest.matches_bytes(manifest_bytes)
        {
            return Err("newer signed release required".into());
        }
        let (old, old_manifest, old_payload) = self.current_signed_metadata(key)?;
        self.current_verified(key)?
            .ok_or("no verified patch base")?;
        let patch = release
            .patches
            .iter()
            .find(|p| {
                p.from_sequence == old.sequence && p.from_archive_sha256 == old.archive.sha256
            })
            .ok_or("no signed patch for current version")?;
        ordinary(patch_zip)?;
        if hash_file(patch_zip).map_err(err)? != (patch.asset.bytes, patch.asset.sha256.clone()) {
            return Err("patch ZIP hash mismatch".into());
        }
        let manifest = parse_manifest(std::str::from_utf8(manifest_bytes).map_err(err)?)?;
        if manifest.version != release.version
            || manifest.files.is_empty()
            || manifest.files.len() > 100_000
            || manifest
                .files
                .iter()
                .any(|e| is_private(&e.path) || !is_safe_rel(&e.path))
        {
            return Err("invalid target patch inventory".into());
        }
        let total = manifest
            .files
            .iter()
            .try_fold(0u64, |acc, e| acc.checked_add(e.size))
            .ok_or("patch target overflow")?;
        if total > 128 * 1024 * 1024 * 1024 {
            return Err("patch target too large".into());
        }
        let base: std::collections::BTreeMap<_, _> = old_manifest
            .files
            .iter()
            .map(|e| (e.path.to_lowercase(), e))
            .collect();
        let max_file = 512 * 1024 * 1024u64;
        for e in &manifest.files {
            let old = base.get(&e.path.to_lowercase());
            if old.is_none_or(|b| b.sha256 != e.sha256)
                && (e.size > max_file || old.is_some_and(|b| b.size > max_file))
            {
                return Err("patch memory budget exceeded; use full ZIP".into());
            }
        }
        let id = version_id(&release);
        let versions = self.root.join("versions");
        directory(&versions)?;
        let destination = versions.join(&id);
        if destination.exists() {
            return Err("version already installed".into());
        }
        let work = versions.join(format!(".patch-{}", nonce()?));
        fs::create_dir(&work).map_err(err)?;
        let input = ensure_dirs(&work, Path::new("patch"))?;
        extract_patch(patch_zip, &manifest, manifest_bytes, &input)?;
        let staging = work.join("new");
        fs::create_dir(&staging).map_err(err)?;
        let payload = staging.join("payload");
        let report = rixe_integrity::patch::expand(
            &old_payload,
            &input,
            &manifest,
            &payload,
            &["saved".to_string()],
        )?;
        if !report.failed.is_empty() {
            return Err("differential reconstruction incomplete".into());
        }
        for e in &manifest.files {
            let target = payload.join(&e.path);
            if target.exists() {
                continue;
            }
            let old = base
                .get(&e.path.to_lowercase())
                .ok_or("missing unchanged file")?;
            if old.sha256 != e.sha256 || old.size != e.size {
                return Err("unexpected unchanged file".into());
            }
            let source = old_payload.join(&old.path);
            ordinary(&source)?;
            let rel = Path::new(&e.path);
            let parent = ensure_dirs(&payload, rel.parent().ok_or("missing file parent")?)?;
            let mut reader = File::open(source).map_err(err)?;
            let mut writer = OpenOptions::new()
                .create_new(true)
                .write(true)
                .open(parent.join(rel.file_name().ok_or("missing filename")?))
                .map_err(err)?;
            if io::copy(&mut (&mut reader).take(e.size + 1), &mut writer).map_err(err)? != e.size {
                return Err("unchanged copy size mismatch".into());
            }
            writer.sync_all().map_err(err)?;
        }
        if !verify(&payload, &manifest, &[])?.is_clean() {
            return Err("rebuilt target not identical to signed manifest".into());
        }
        write_new(&staging.join("release.json"), descriptor)?;
        write_new(&staging.join("release.sig"), signature)?;
        write_new(&staging.join("manifest.json"), manifest_bytes)?;
        if destination.exists() {
            return Err("version exists".into());
        }
        fs::rename(&staging, &destination).map_err(err)?;
        self.activate(&id)?;
        Ok(id)
    }
    pub fn install(
        &self,
        descriptor: &[u8],
        signature: &[u8],
        trusted_key: &[u8; 32],
        manifest_bytes: &[u8],
        zip_path: &Path,
    ) -> R<String> {
        let state = self.state()?;
        let rel = verify_release(descriptor, signature, trusted_key, state.highest)?;
        if !rel.manifest.matches_bytes(manifest_bytes) {
            return Err("manifest hash differs from signed release".into());
        }
        let manifest = parse_manifest(std::str::from_utf8(manifest_bytes).map_err(err)?)?;
        if manifest.version != rel.version
            || manifest.files.is_empty()
            || manifest.files.len() > 100_000
        {
            return Err("manifest version or inventory invalid".into());
        }
        let total = manifest
            .files
            .iter()
            .try_fold(0u64, |acc, e| acc.checked_add(e.size))
            .ok_or("manifest sizes overflow")?;
        if total > 128 * 1024 * 1024 * 1024
            || manifest
                .files
                .iter()
                .any(|e| is_private(&e.path) || !is_safe_rel(&e.path))
        {
            return Err("manifest includes disallowed content".into());
        }
        ordinary(zip_path)?;
        let (size, hash) = hash_file(zip_path).map_err(err)?;
        if size != rel.archive.bytes || hash != rel.archive.sha256 {
            return Err("archive does not match signed release".into());
        }
        if !rixe_integrity::archive::verify_zip(zip_path, &manifest)?.is_clean() {
            return Err("archive inventory does not match manifest".into());
        }
        let id = version_id(&rel);
        // Same sequence with different payload must never replace a previously accepted release.
        if state.highest == rel.sequence && state.current.as_deref() != Some(&id) {
            return Err("sequence already in use; reject equivocation".into());
        }
        let versions = self.root.join("versions");
        directory(&versions)?;
        let destination = versions.join(&id);
        if destination.exists() {
            return Err("version already installed; use verified activation".into());
        }
        let staging = versions.join(format!(".staging-{}", nonce()?));
        fs::create_dir(&staging).map_err(err)?;
        let payload = ensure_dirs(&staging, Path::new("payload"))?;
        extract(zip_path, &manifest, &payload)?;
        if !verify(&payload, &manifest, &[])?.is_clean() {
            return Err("staged files failed verification".into());
        }
        write_new(&staging.join("release.json"), descriptor)?;
        write_new(&staging.join("release.sig"), signature)?;
        write_new(&staging.join("manifest.json"), manifest_bytes)?;
        if destination.exists() {
            return Err("version already exists".into());
        }
        fs::rename(&staging, &destination).map_err(err)?;
        self.activate(&id)?;
        Ok(id)
    }
    pub fn verify_installed(&self, id: &str, key: &[u8; 32]) -> R<PathBuf> {
        if !id_valid(id) {
            return Err("invalid version identifier".into());
        }
        let versions = self.root.join("versions");
        directory(&versions)?;
        let v = versions.join(id);
        directory(&v)?;
        let desc = read_small(&v.join("release.json"), 32 * 1024)?;
        let sig = read_small(&v.join("release.sig"), 64)?;
        let rel = verify_release(&desc, &sig, key, 0)?;
        if version_id(&rel) != id {
            return Err("version identifier does not match signature".into());
        }
        let bytes = read_small(&v.join("manifest.json"), 16 * 1024 * 1024)?;
        if !rel.manifest.matches_bytes(&bytes) {
            return Err("installed manifest mismatch".into());
        }
        let m = parse_manifest(std::str::from_utf8(&bytes).map_err(err)?)?;
        let payload = v.join("payload");
        directory(&payload)?;
        if m.version != rel.version || !verify(&payload, &m, &["saved".to_string()])?.is_clean() {
            return Err("installed payload needs repair".into());
        }
        Ok(payload)
    }
    pub fn current_verified(&self, key: &[u8; 32]) -> R<Option<PathBuf>> {
        self.state()?
            .current
            .map(|id| self.verify_installed(&id, key))
            .transpose()
    }
    /// A deliberate rollback can activate a previously installed, fully verified payload.
    /// The highest accepted sequence is retained by the append-only activation history.
    pub fn rollback_previous(&self, key: &[u8; 32]) -> R<()> {
        let current = self.current_id()?.ok_or("No active version")?;
        let mut candidates = Vec::new();
        let dir = self.root.join("activations");
        directory(&dir)?;
        for entry in fs::read_dir(dir).map_err(err)? {
            let entry = entry.map_err(err)?;
            let name = entry.file_name().to_string_lossy().to_string();
            let Some(stem) = name.strip_suffix(".json") else {
                continue;
            };
            let generation = stem.parse::<u64>().map_err(err)?;
            let v: Value =
                serde_json::from_slice(&read_small(&entry.path(), 4096)?).map_err(err)?;
            let id = v["version_id"]
                .as_str()
                .ok_or("invalid activation record")?;
            if id_valid(id) && id != current {
                candidates.push((generation, id.to_string()));
            }
        }
        candidates.sort_by_key(|a| std::cmp::Reverse(a.0));
        let (_, id) = candidates.first().ok_or("No previous installed version")?;
        self.rollback(id, key)
    }
    pub fn rollback(&self, id: &str, key: &[u8; 32]) -> R<()> {
        self.verify_installed(id, key)?;
        self.activate(id)
    }
}

fn extract(zip_path: &Path, manifest: &Manifest, payload: &Path) -> R<()> {
    let mut arch = ZipArchive::new(File::open(zip_path).map_err(err)?).map_err(err)?;
    let map: std::collections::BTreeMap<_, _> = manifest
        .files
        .iter()
        .map(|e| (e.path.to_lowercase(), e))
        .collect();
    let mut seen = std::collections::BTreeSet::new();
    for i in 0..arch.len() {
        let mut file = arch.by_index(i).map_err(err)?;
        let name = file.name().map_err(err)?.replace('\\', "/");
        if file.is_dir() {
            continue;
        }
        if file.is_symlink() || !is_safe_rel(&name) || is_private(&name) {
            return Err("unsafe ZIP entry".into());
        }
        let name_key = name.to_lowercase();
        let e = map.get(&name_key).ok_or("unexpected ZIP entry")?;
        if !seen.insert(name_key) || file.size() != e.size {
            return Err("duplicate or resized ZIP entry".into());
        }
        let rel = Path::new(&e.path);
        let parent = ensure_dirs(payload, rel.parent().ok_or("invalid path")?)?;
        let dest = parent.join(rel.file_name().ok_or("invalid filename")?);
        let mut out = OpenOptions::new()
            .create_new(true)
            .write(true)
            .open(dest)
            .map_err(err)?;
        let mut h = Sha256::new();
        let mut remaining = e.size;
        let mut buf = [0u8; 64 * 1024];
        while remaining > 0 {
            let want = remaining.min(buf.len() as u64) as usize;
            let n = file.read(&mut buf[..want]).map_err(err)?;
            if n == 0 {
                return Err("truncated ZIP entry".into());
            }
            out.write_all(&buf[..n]).map_err(err)?;
            h.update(&buf[..n]);
            remaining -= n as u64;
        }
        if file.read(&mut buf[..1]).map_err(err)? != 0
            || crate::release::hex(&h.finalize()) != e.sha256
        {
            return Err("ZIP entry failed hash verification".into());
        }
        out.sync_all().map_err(err)?;
    }
    if seen.len() != map.len() {
        return Err("missing ZIP files".into());
    }
    Ok(())
}

fn extract_patch(
    zip_path: &Path,
    manifest: &Manifest,
    manifest_bytes: &[u8],
    folder: &Path,
) -> R<()> {
    let mut zip = ZipArchive::new(File::open(zip_path).map_err(err)?).map_err(err)?;
    let allowed: std::collections::BTreeSet<_> = manifest
        .files
        .iter()
        .map(|e| format!("files/{}.zst", e.path))
        .collect();
    let mut seen = std::collections::BTreeSet::new();
    let mut found = false;
    let mut total = 0u64;
    for i in 0..zip.len() {
        let mut f = zip.by_index(i).map_err(err)?;
        let name = f.name().map_err(err)?.replace('\\', "/");
        if f.is_dir() {
            continue;
        }
        if f.is_symlink() || !is_safe_rel(&name) || !seen.insert(name.to_lowercase()) {
            return Err("unsafe or duplicate patch entry".into());
        }
        if name == "manifest.json" {
            if f.size() != manifest_bytes.len() as u64 {
                return Err("patch manifest size mismatch".into());
            }
            let mut b = Vec::new();
            f.read_to_end(&mut b).map_err(err)?;
            if b != manifest_bytes {
                return Err("patch manifest differs from signed target".into());
            }
            found = true;
            continue;
        }
        if !allowed.contains(&name) || f.size() > 512 * 1024 * 1024 {
            return Err("unexpected or oversized patch frame".into());
        }
        total = total
            .checked_add(f.size())
            .ok_or("patch expanded size overflow")?;
        if total > 64 * 1024 * 1024 * 1024 {
            return Err("patch expanded size too large".into());
        }
        let rel = Path::new(&name);
        let dir = ensure_dirs(folder, rel.parent().ok_or("patch path")?)?;
        let mut out = OpenOptions::new()
            .write(true)
            .create_new(true)
            .open(dir.join(rel.file_name().ok_or("patch filename")?))
            .map_err(err)?;
        let size = f.size();
        if io::copy(&mut f.take(size + 1), &mut out).map_err(err)? != size {
            return Err("patch frame size mismatch".into());
        }
        out.sync_all().map_err(err)?;
    }
    if !found {
        return Err("patch manifest missing".into());
    }
    Ok(())
}
