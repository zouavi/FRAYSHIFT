//! Bounded streaming/resumption, independent from the HTTP transport. Partial
//! downloads are never executable and final bytes must match a signed asset.
use crate::release::{Asset, hex};
use sha2::{Digest, Sha256};
use std::{
    fs::{self, File, OpenOptions},
    io::{Read, Seek, SeekFrom, Write},
    path::{Path, PathBuf},
    sync::atomic::{AtomicBool, Ordering},
};

pub struct Response {
    pub status: u16,
    pub length: Option<u64>,
    pub content_range: Option<String>,
    pub body: Box<dyn Read>,
}
pub trait Transport {
    fn get(&self, url: &str, offset: u64) -> Result<Response, String>;
}
pub(crate) fn check_paused(cancel: &AtomicBool) -> Result<(), String> {
    if cancel.load(Ordering::Relaxed) {
        return Err("download paused".into());
    }
    Ok(())
}
pub(crate) const INTERRUPTED: &str = "download interrupted; resume available";
fn error(e: impl std::fmt::Display) -> String {
    e.to_string()
}
fn validate_file(f: &File) -> Result<(), String> {
    let m = f.metadata().map_err(error)?;
    if !m.is_file() {
        return Err("download is not a regular file".into());
    }
    #[cfg(windows)]
    {
        use std::os::windows::{fs::MetadataExt, io::AsRawHandle};
        use windows_sys::Win32::Storage::FileSystem::{
            BY_HANDLE_FILE_INFORMATION, GetFileInformationByHandle,
        };
        if m.file_attributes() & 0x400 != 0 {
            return Err("reparse point rejected".into());
        }
        let mut info: BY_HANDLE_FILE_INFORMATION = unsafe { std::mem::zeroed() };
        if unsafe { GetFileInformationByHandle(f.as_raw_handle(), &mut info) } == 0
            || info.nNumberOfLinks != 1
        {
            return Err("download has ambiguous link count".into());
        }
    }
    #[cfg(unix)]
    {
        use std::os::unix::fs::MetadataExt;
        if m.nlink() != 1 {
            return Err("hardlinked download rejected".into());
        }
    }
    Ok(())
}
fn open_part(path: &Path) -> Result<File, String> {
    if let Ok(m) = fs::symlink_metadata(path)
        && m.file_type().is_symlink()
    {
        return Err("partial download link rejected".into());
    }
    let mut o = OpenOptions::new();
    o.read(true).write(true).create(true).truncate(false);
    #[cfg(windows)]
    {
        use std::os::windows::fs::OpenOptionsExt;
        o.share_mode(0).custom_flags(0x00200000);
    }
    let f = o.open(path).map_err(error)?;
    validate_file(&f)?;
    f.try_lock().map_err(|_| "download in use".to_string())?;
    Ok(f)
}
fn hash_handle(f: &mut File) -> Result<String, String> {
    f.seek(SeekFrom::Start(0)).map_err(error)?;
    let mut h = Sha256::new();
    let mut b = [0u8; 64 * 1024];
    loop {
        let n = f.read(&mut b).map_err(error)?;
        if n == 0 {
            break;
        }
        h.update(&b[..n]);
    }
    Ok(hex(&h.finalize()))
}
/// Bytes still to be written for this asset, counting a partial download already on disk.
pub fn remaining(asset: &Asset, dir: &Path) -> u64 {
    let kept = fs::symlink_metadata(dir.join(format!("{}.part", asset.sha256)))
        .map_or(0, |m| if m.is_file() { m.len() } else { 0 });
    asset.bytes.saturating_sub(kept)
}
/// Download one signed asset into a dedicated, existing launcher-owned directory.
/// The digest-derived filename prevents path injection and cross-version reuse.
/// Resume is safe even if a partial prefix is corrupt: the final hash rejects it.
pub fn fetch_asset(
    transport: &impl Transport,
    url: &str,
    asset: &Asset,
    dir: &Path,
    cancel: &AtomicBool,
    mut progress: impl FnMut(u64, u64),
) -> Result<PathBuf, String> {
    check_paused(cancel)?;
    let meta = fs::symlink_metadata(dir).map_err(error)?;
    if !meta.is_dir() || meta.file_type().is_symlink() {
        return Err("unsafe download directory".into());
    }
    #[cfg(windows)]
    {
        use std::os::windows::fs::MetadataExt;
        if meta.file_attributes() & 0x400 != 0 {
            return Err("reparse download directory rejected".into());
        }
    }
    if asset.bytes == 0
        || asset.sha256.len() != 64
        || !asset
            .sha256
            .bytes()
            .all(|b| b.is_ascii_digit() || (b'a'..=b'f').contains(&b))
    {
        return Err("invalid signed asset".into());
    }
    let path = dir.join(format!("{}.part", asset.sha256));
    let mut f = open_part(&path)?;
    let mut offset = f.metadata().map_err(error)?.len();
    if offset > asset.bytes {
        return Err("partial is larger than signed asset; refuse".into());
    }
    if offset == asset.bytes {
        if hash_handle(&mut f)? == asset.sha256 {
            progress(offset, asset.bytes);
            check_paused(cancel)?;
            return Ok(path);
        }
        // Retry only the launcher-owned, single-link temporary file.
        f.set_len(0).map_err(error)?;
        offset = 0;
    }
    check_paused(cancel)?;
    let mut response = match transport.get(url, offset) {
        Ok(response) => response,
        Err(_) if offset > 0 => {
            f.sync_all().map_err(error)?;
            check_paused(cancel)?;
            return Err(INTERRUPTED.into());
        }
        Err(e) => return Err(e),
    };
    match response.status {
        206 if offset > 0 => {
            let expected = format!("bytes {}-{}/{}", offset, asset.bytes - 1, asset.bytes);
            if response.content_range.as_deref() != Some(&expected) {
                return Err("server returned wrong range".into());
            }
        }
        200 => {
            if offset > 0 {
                f.set_len(0).map_err(error)?;
                offset = 0;
            }
        }
        _ => return Err(format!("unexpected HTTP status {}", response.status)),
    }
    if response.length.is_some_and(|n| n != asset.bytes - offset) {
        return Err("download length differs from signed asset".into());
    }
    f.seek(SeekFrom::Start(offset)).map_err(error)?;
    let mut buf = [0u8; 128 * 1024];
    progress(offset, asset.bytes);
    while offset < asset.bytes {
        if cancel.load(Ordering::Relaxed) {
            f.sync_all().map_err(error)?;
            return Err("download paused".into());
        }
        let cap = (asset.bytes - offset).min(buf.len() as u64) as usize;
        // A dropped connection surfaces either as an early EOF or as a read error.
        let n = match response.body.read(&mut buf[..cap]) {
            Ok(n) => n,
            Err(e) if e.kind() == std::io::ErrorKind::Interrupted => continue,
            Err(_) => 0,
        };
        if n == 0 {
            f.sync_all().map_err(error)?;
            check_paused(cancel)?;
            return Err(INTERRUPTED.into());
        }
        f.write_all(&buf[..n]).map_err(error)?;
        offset += n as u64;
        progress(offset, asset.bytes);
    }
    if cancel.load(Ordering::Relaxed) {
        f.sync_all().map_err(error)?;
        return Err("download paused".into());
    }
    match response.body.read(&mut buf[..1]) {
        Ok(0) => {}
        Ok(_) => return Err("download exceeds signed length".into()),
        Err(_) => {
            f.sync_all().map_err(error)?;
            check_paused(cancel)?;
            return Err(INTERRUPTED.into());
        }
    }
    f.sync_all().map_err(error)?;
    if hash_handle(&mut f)? != asset.sha256 {
        return Err("download hash invalid; retry required".into());
    }
    check_paused(cancel)?;
    Ok(path)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::Cell;
    use std::io::Cursor;
    struct Fake {
        status: u16,
        bytes: Vec<u8>,
        range: Option<String>,
        offset: Cell<u64>,
    }
    impl Transport for Fake {
        fn get(&self, _: &str, offset: u64) -> Result<Response, String> {
            self.offset.set(offset);
            Ok(Response {
                status: self.status,
                length: None,
                content_range: self.range.clone(),
                body: Box::new(Cursor::new(self.bytes.clone())),
            })
        }
    }
    fn asset() -> Asset {
        Asset {
            name: "game.zip".into(),
            bytes: 6,
            sha256: hex(&Sha256::digest(b"abcdef")),
        }
    }
    fn fake(status: u16, b: &[u8], range: Option<&str>) -> Fake {
        Fake {
            status,
            bytes: b.into(),
            range: range.map(str::to_string),
            offset: Cell::new(0),
        }
    }
    #[test]
    fn resumes_interrupted_transfer() {
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let c = AtomicBool::new(false);
        let f = fake(200, b"abc", None);
        assert!(fetch_asset(&f, "unused", &a, d.path(), &c, |_, _| {}).is_err());
        let f = fake(206, b"def", Some("bytes 3-5/6"));
        let p = fetch_asset(&f, "unused", &a, d.path(), &c, |_, _| {}).unwrap();
        assert_eq!(f.offset.get(), 3);
        assert_eq!(fs::read(p).unwrap(), b"abcdef");
    }
    #[test]
    fn rejects_wrong_range_and_hash() {
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let c = AtomicBool::new(false);
        fs::write(d.path().join(format!("{}.part", a.sha256)), b"abc").unwrap();
        assert!(
            fetch_asset(
                &fake(206, b"def", Some("bytes 2-4/6")),
                "unused",
                &a,
                d.path(),
                &c,
                |_, _| {}
            )
            .is_err()
        );
        assert!(
            fetch_asset(
                &fake(206, b"xxx", Some("bytes 3-5/6")),
                "unused",
                &a,
                d.path(),
                &c,
                |_, _| {}
            )
            .is_err()
        );
    }
    #[test]
    fn server_ignores_range_restart() {
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let c = AtomicBool::new(false);
        fs::write(d.path().join(format!("{}.part", a.sha256)), b"wrong").unwrap();
        let f = fake(200, b"abcdef", None);
        let p = fetch_asset(&f, "unused", &a, d.path(), &c, |_, _| {}).unwrap();
        assert_eq!(f.offset.get(), 5);
        assert_eq!(fs::read(p).unwrap(), b"abcdef");
    }
    #[test]
    fn hardlink_preserves_other_file() {
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let c = AtomicBool::new(false);
        let protected = d.path().join("profile.txt");
        fs::write(&protected, b"old").unwrap();
        fs::hard_link(&protected, d.path().join(format!("{}.part", a.sha256))).unwrap();
        assert!(
            fetch_asset(
                &fake(200, b"abcdef", None),
                "unused",
                &a,
                d.path(),
                &c,
                |_, _| {}
            )
            .is_err()
        );
        assert_eq!(fs::read(&protected).unwrap(), b"old");
    }
    #[test]
    fn complete_cache_respects_pause_and_reuses_authenticated_bytes() {
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let p = d.path().join(format!("{}.part", a.sha256));
        fs::write(&p, b"abcdef").unwrap();
        let c = AtomicBool::new(true);
        let t = fake(500, b"", None);
        assert_eq!(
            fetch_asset(&t, "unused", &a, d.path(), &c, |_, _| {}).unwrap_err(),
            "download paused"
        );
        assert_eq!(fs::read(&p).unwrap(), b"abcdef");
        c.store(false, Ordering::Relaxed);
        assert_eq!(
            fetch_asset(&t, "unused", &a, d.path(), &c, |_, _| {}).unwrap(),
            p
        );
    }
    #[test]
    fn pause_on_final_byte_never_returns_download_as_ready() {
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let c = AtomicBool::new(false);
        let t = fake(200, b"abcdef", None);
        assert_eq!(
            fetch_asset(&t, "unused", &a, d.path(), &c, |n, total| {
                if n == total {
                    c.store(true, Ordering::Relaxed);
                }
            })
            .unwrap_err(),
            "download paused"
        );
        assert_eq!(
            fs::read(d.path().join(format!("{}.part", a.sha256))).unwrap(),
            b"abcdef"
        );
        c.store(false, Ordering::Relaxed);
        assert!(fetch_asset(&fake(500, b"", None), "unused", &a, d.path(), &c, |_, _| {}).is_ok());
    }
    #[test]
    fn cancelled_transfer_does_not_consume_body() {
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let c = AtomicBool::new(true);
        assert!(
            fetch_asset(
                &fake(200, b"abcdef", None),
                "unused",
                &a,
                d.path(),
                &c,
                |_, _| {}
            )
            .is_err()
        );
    }
    /// Delivers a prefix, then fails like a dropped connection (no clean EOF).
    struct Dropped;
    impl Read for Dropped {
        fn read(&mut self, _: &mut [u8]) -> std::io::Result<usize> {
            Err(std::io::ErrorKind::ConnectionReset.into())
        }
    }
    struct Reset;
    impl Transport for Reset {
        fn get(&self, _: &str, _: u64) -> Result<Response, String> {
            Ok(Response {
                status: 200,
                length: Some(6),
                content_range: None,
                body: Box::new(Cursor::new(b"abc".to_vec()).chain(Dropped)),
            })
        }
    }
    #[test]
    fn offline_reconnect_preserves_partial_and_resumes() {
        struct Offline;
        impl Transport for Offline {
            fn get(&self, _: &str, _: u64) -> Result<Response, String> {
                Err("synthetic connection failure".into())
            }
        }
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let c = AtomicBool::new(false);
        let path = d.path().join(format!("{}.part", a.sha256));
        fs::write(&path, b"abc").unwrap();
        assert_eq!(
            fetch_asset(&Offline, "unused", &a, d.path(), &c, |_, _| {}).unwrap_err(),
            INTERRUPTED
        );
        assert_eq!(fs::read(&path).unwrap(), b"abc");
        let f = fake(206, b"def", Some("bytes 3-5/6"));
        assert_eq!(
            fetch_asset(&f, "unused", &a, d.path(), &c, |_, _| {}).unwrap(),
            path
        );
        assert_eq!(f.offset.get(), 3);
    }

    #[test]
    fn lost_connection_after_last_byte_is_not_activated() {
        struct TailReset;
        impl Transport for TailReset {
            fn get(&self, _: &str, _: u64) -> Result<Response, String> {
                Ok(Response {
                    status: 200,
                    length: Some(6),
                    content_range: None,
                    body: Box::new(Cursor::new(b"abcdef".to_vec()).chain(Dropped)),
                })
            }
        }
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let c = AtomicBool::new(false);
        assert_eq!(
            fetch_asset(&TailReset, "unused", &a, d.path(), &c, |_, _| {}).unwrap_err(),
            INTERRUPTED
        );
        let f = fake(200, b"", None);
        let p = fetch_asset(&f, "unused", &a, d.path(), &c, |_, _| {}).unwrap();
        assert_eq!(fs::read(p).unwrap(), b"abcdef");
    }

    #[test]
    fn connection_reset_is_reported_as_resumable() {
        let d = tempfile::tempdir().unwrap();
        let a = asset();
        let c = AtomicBool::new(false);
        assert_eq!(
            fetch_asset(&Reset, "unused", &a, d.path(), &c, |_, _| {}).unwrap_err(),
            "download interrupted; resume available"
        );
        let f = fake(206, b"def", Some("bytes 3-5/6"));
        let p = fetch_asset(&f, "unused", &a, d.path(), &c, |_, _| {}).unwrap();
        assert_eq!(f.offset.get(), 3);
        assert_eq!(fs::read(p).unwrap(), b"abcdef");
    }
}
