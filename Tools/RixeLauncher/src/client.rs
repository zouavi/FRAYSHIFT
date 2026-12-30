//! Orchestration over an authenticated GitHub release. Public key is compiled
//! in by the owner at release build time, never read from the download server.
use crate::{
    download::{Transport, fetch_asset},
    install::InstallRoot,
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
/// Update only when caller has checked that gameplay is not running. Same or older
/// sequence does not undo a user's explicit rollback.
pub fn install_latest(
    t: &impl Transport,
    root: &InstallRoot,
    key: &[u8; 32],
    cancel: &AtomicBool,
    mut progress: impl FnMut(&str, u64, u64),
) -> Result<String, String> {
    let signed = latest(t, key, root.highest_accepted()?)?;
    if signed.release.sequence <= root.highest_accepted()? {
        root.current_verified(key)?
            .ok_or("no verified active game")?;
        return Ok("Already up to date (or a previous version was intentionally restored).".into());
    }
    let r = &signed.release;
    let dir = root.downloads_dir()?;
    let manifest = fetch_asset(
        t,
        &r.release_url(&r.manifest),
        &r.manifest,
        &dir,
        cancel,
        |n, total| progress("Manifest", n, total),
    )?;
    let mut bytes = Vec::new();
    std::fs::File::open(manifest)
        .map_err(|e| e.to_string())?
        .take(r.manifest.bytes + 1)
        .read_to_end(&mut bytes)
        .map_err(|e| e.to_string())?;
    if !r.manifest.matches_bytes(&bytes) {
        return Err("downloaded manifest changed".into());
    }
    if let Ok((old, _, _)) = root.current_signed_metadata(key)
        && let Some(patch) = r.patches.iter().find(|p| {
            p.from_sequence == old.sequence && p.from_archive_sha256 == old.archive.sha256
        })
    {
        let attempted = fetch_asset(
            t,
            &r.release_url(&patch.asset),
            &patch.asset,
            &dir,
            cancel,
            |n, total| progress("Differential update", n, total),
        )
        .and_then(|path| {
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
        progress("Patch unavailable; using complete ZIP", 0, r.archive.bytes);
    }
    let archive = fetch_asset(
        t,
        &r.release_url(&r.archive),
        &r.archive,
        &dir,
        cancel,
        |n, total| progress("Game", n, total),
    )?;
    root.install(&signed.descriptor, &signed.signature, key, &bytes, &archive)?;
    root.current_verified(key)?
        .ok_or("activation verification failed")?;
    Ok(format!("Installed and verified {}", r.version))
}
pub fn repair(
    t: &impl Transport,
    root: &InstallRoot,
    key: &[u8; 32],
    cancel: &AtomicBool,
    progress: impl FnMut(u64, u64),
) -> Result<(), String> {
    let (release, _, _) = root.current_signed_metadata(key)?;
    let archive = fetch_asset(
        t,
        &release.release_url(&release.archive),
        &release.archive,
        &root.downloads_dir()?,
        cancel,
        progress,
    )?;
    #[cfg(windows)]
    if !crate::platform::game_closed()? {
        return Err("Close FRAYSHIFT before repair".into());
    }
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
    let signed = latest(t, key, root.highest_accepted()?)?;
    let Some(update) = signed.release.launcher.as_ref() else {
        return Ok(None);
    };
    if update.sequence < root.highest_launcher_sequence(key)? {
        return Err("Previously accepted launcher is newer than the offered executable".into());
    }
    if update.sequence <= current_sequence {
        return Ok(None);
    }
    let download = fetch_asset(
        t,
        &signed.release.release_url(&update.asset),
        &update.asset,
        &root.downloads_dir()?,
        cancel,
        progress,
    )?;
    root.prepare_launcher(
        &signed.descriptor,
        &signed.signature,
        key,
        current_sequence,
        &download,
    )
}
