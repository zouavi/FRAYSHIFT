//! Orchestration over an authenticated GitHub release. Public key is compiled
//! in by the owner at release build time, never read from the download server.
use crate::{
    download::{INTERRUPTED, Transport, check_paused, fetch_asset, remaining},
    install::{InstallRoot, payload_bytes},
    release::{Release, verify_release},
};
use std::{io::Read, sync::atomic::AtomicBool};

const LATEST: &str = "https://github.com/zouavi/FRAYSHIFT/releases/latest/download/";
pub fn production_key() -> Option<[u8; 32]> {
    let raw = option_env!("FRAYSHIFT_RELEASE_PUBLIC_KEY_HEX")?;
    if raw.len() != 64 {
        return None;
    }
    let mut key = [0u8; 32];
    for (i, pair) in raw.as_bytes().as_chunks::<2>().0.iter().enumerate() {
        key[i] = u8::from_str_radix(std::str::from_utf8(pair).ok()?, 16).ok()?;
    }
    let k = ed25519_dalek::VerifyingKey::from_bytes(&key).ok()?;
    if k.is_weak() {
        return None;
    }
    Some(key)
}
fn read_small(t: &impl Transport, url: &str, max: u64) -> Result<Vec<u8>, String> {
    let response = t.get(url, 0)?;
    if response.status != 200 || response.length.is_some_and(|n| n > max) {
        return Err("release metadata unavailable or too large".into());
    }
    let mut out = Vec::new();
    response
        .body
        .take(max + 1)
        .read_to_end(&mut out)
        .map_err(|e| e.to_string())?;
    if out.len() as u64 > max || response.length.is_some_and(|n| n != out.len() as u64) {
        return Err("invalid release metadata length".into());
    }
    Ok(out)
}
pub struct SignedRelease {
    pub release: Release,
    descriptor: Vec<u8>,
    signature: Vec<u8>,
}
pub fn latest(t: &impl Transport, key: &[u8; 32], floor: u64) -> Result<SignedRelease, String> {
    let descriptor = read_small(t, &format!("{LATEST}FRAYSHIFT-release.json"), 32 * 1024)?;
    let signature = read_small(t, &format!("{LATEST}FRAYSHIFT-release.sig"), 64)?;
    let release = verify_release(&descriptor, &signature, key, floor)?;
    Ok(SignedRelease {
        release,
        descriptor,
        signature,
    })
}
fn fetch_manifest(
    t: &impl Transport,
    r: &Release,
    dir: &std::path::Path,
    cancel: &AtomicBool,
    progress: impl FnMut(u64, u64),
) -> Result<Vec<u8>, String> {
    let path = fetch_asset(
        t,
        &r.release_url(&r.manifest),
        &r.manifest,
        dir,
        cancel,
        progress,
    )?;
    let mut bytes = Vec::new();
    std::fs::File::open(path)
        .map_err(|e| e.to_string())?
        .take(r.manifest.bytes + 1)
        .read_to_end(&mut bytes)
        .map_err(|e| e.to_string())?;
    if !r.manifest.matches_bytes(&bytes) {
        return Err("downloaded manifest changed".into());
    }
    Ok(bytes)
}
/// Update only when caller has checked that gameplay is not running. Same or older
/// sequence does not undo a user's explicit rollback.
pub fn install_latest(
    t: &impl Transport,
    root: &InstallRoot,
    key: &[u8; 32],
    cancel: &AtomicBool,
    mut progress: impl FnMut(&str, u64, u64),
) -> Result<String, String> {
    check_paused(cancel)?;
    let signed = latest(t, key, root.highest_accepted()?)?;
    check_paused(cancel)?;
    if signed.release.sequence <= root.highest_accepted()? {
        root.current_verified(key)?
            .ok_or("no verified active game")?;
        return Ok("Already up to date (or a previous version was intentionally restored).".into());
    }
    let r = &signed.release;
    progress("Installed files", 0, 0);
    check_paused(cancel)?;
    if root.resume_activation(r, key)?.is_some() {
        return Ok(format!("Installed and verified {}", r.version));
    }
    let dir = root.downloads_dir()?;
    let bytes = fetch_manifest(t, r, &dir, cancel, |n, total| {
        progress("Manifest", n, total)
    })?;
    // The archive or patch stays in downloads while the new version is written beside the old one.
    let payload = payload_bytes(&rixe_integrity::parse_manifest(
        std::str::from_utf8(&bytes).map_err(|e| e.to_string())?,
    )?)?;
    let mut patch_space = Ok(());
    if let Ok((old, _, _)) = root.current_signed_metadata(key)
        && let Some(patch) = r.patches.iter().find(|p| {
            p.from_sequence == old.sequence && p.from_archive_sha256 == old.archive.sha256
        })
    {
        // Its frames are extracted too, next to the rebuilt version.
        patch_space = root.require_space(
            remaining(&patch.asset, &dir)
                .saturating_add(patch.asset.bytes)
                .saturating_add(payload),
        );
        let attempted = patch_space
            .clone()
            .and_then(|()| {
                fetch_asset(
                    t,
                    &r.release_url(&patch.asset),
                    &patch.asset,
                    &dir,
                    cancel,
                    |n, total| progress("Differential update", n, total),
                )
            })
            .and_then(|path| {
                check_paused(cancel)?;
                root.install_patch(&signed.descriptor, &signed.signature, key, &bytes, &path)
            });
        if attempted.is_ok() {
            root.current_verified(key)?
                .ok_or("patch activation verification failed")?;
            return Ok(format!(
                "Differential update installed and verified {}",
                r.version
            ));
        }
        if cancel.load(std::sync::atomic::Ordering::Relaxed) {
            return Err("Download paused".into());
        }
        // Keep the partial patch: a dropped connection is no reason to fetch the full game.
        if matches!(&attempted, Err(e) if e == INTERRUPTED) {
            return Err(INTERRUPTED.into());
        }
        progress("Patch unavailable; using complete ZIP", 0, r.archive.bytes);
    }
    // When neither way fits, name the smaller need: the differential one.
    root.require_space(remaining(&r.archive, &dir).saturating_add(payload))
        .map_err(|full| patch_space.err().unwrap_or(full))?;
    let archive = fetch_asset(
        t,
        &r.release_url(&r.archive),
        &r.archive,
        &dir,
        cancel,
        |n, total| progress("Game", n, total),
    )?;
    check_paused(cancel)?;
    root.install(&signed.descriptor, &signed.signature, key, &bytes, &archive)?;
    root.current_verified(key)?
        .ok_or("activation verification failed")?;
    Ok(format!("Installed and verified {}", r.version))
}
/// The archive is named by the signed files kept beside the game. When those files are
/// damaged, they are first replaced by the published ones, if they are the same release.
pub fn repair(
    t: &impl Transport,
    root: &InstallRoot,
    key: &[u8; 32],
    cancel: &AtomicBool,
    progress: impl FnMut(u64, u64),
) -> Result<(), String> {
    check_paused(cancel)?;
    let dir = root.downloads_dir()?;
    if root.current_signed_metadata(key).is_err() {
        check_paused(cancel)?;
        let signed = latest(t, key, root.highest_accepted()?)?;
        check_paused(cancel)?;
        root.require_current(&signed.release)?;
        let bytes = fetch_manifest(t, &signed.release, &dir, cancel, |_, _| {})?;
        check_paused(cancel)?;
        root.restore_metadata(&signed.descriptor, &signed.signature, key, &bytes)?;
    }
    let (release, manifest, payload) = root.current_signed_metadata(key)?;
    root.require_repair_space(&manifest, &payload, remaining(&release.archive, &dir))?;
    let archive = fetch_asset(
        t,
        &release.release_url(&release.archive),
        &release.archive,
        &dir,
        cancel,
        progress,
    )?;
    #[cfg(windows)]
    if !crate::platform::game_closed()? {
        return Err("Close FRAYSHIFT before repair".into());
    }
    check_paused(cancel)?;
    root.repair_current(key, &archive)
}

pub fn launcher_sequence() -> u64 {
    option_env!("FRAYSHIFT_LAUNCHER_SEQUENCE")
        .and_then(|v| v.parse().ok())
        .filter(|v| *v > 0)
        .unwrap_or(1)
}
pub fn launcher_update(
    t: &impl Transport,
    root: &InstallRoot,
    key: &[u8; 32],
    current_sequence: u64,
    cancel: &AtomicBool,
    progress: impl FnMut(u64, u64),
) -> Result<Option<std::path::PathBuf>, String> {
    check_paused(cancel)?;
    let signed = latest(t, key, root.highest_accepted()?)?;
    check_paused(cancel)?;
    let Some(update) = signed.release.launcher.as_ref() else {
        return Ok(None);
    };
    if update.sequence < root.highest_launcher_sequence(key)? {
        return Err("Previously accepted launcher is newer than the offered executable".into());
    }
    if update.sequence <= current_sequence {
        return Ok(None);
    }
    let dir = root.downloads_dir()?;
    root.require_space(remaining(&update.asset, &dir).saturating_add(update.asset.bytes))?;
    let download = fetch_asset(
        t,
        &signed.release.release_url(&update.asset),
        &update.asset,
        &dir,
        cancel,
        progress,
    )?;
    check_paused(cancel)?;
    root.prepare_launcher(
        &signed.descriptor,
        &signed.signature,
        key,
        current_sequence,
        &download,
    )
}
