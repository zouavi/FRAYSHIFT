//! The local queue: one folder per report, named by report id. Nothing here touches the network.

use crate::{Error, Result, STATUS};
use serde_json::Value;
use std::fs;
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

/// Default queue folder. Only the standard per-user data location is read from the environment.
pub fn default_queue_dir() -> Result<PathBuf> {
    let missing = || Error::Failure("cannot find a data folder: pass --queue <dir>".into());
    if cfg!(windows) {
        let base = std::env::var_os("LOCALAPPDATA").ok_or_else(missing)?;
        return Ok(PathBuf::from(base).join("RIXE").join("BugReports"));
    }
    if let Some(xdg) = std::env::var_os("XDG_DATA_HOME").filter(|v| !v.is_empty()) {
        return Ok(PathBuf::from(xdg).join("RIXE").join("BugReports"));
    }
    let home = std::env::var_os("HOME").ok_or_else(missing)?;
    Ok(PathBuf::from(home).join(".local/share/RIXE/BugReports"))
}

pub fn unix_seconds(now: SystemTime) -> u64 {
    now.duration_since(UNIX_EPOCH).map_or(0, |d| d.as_secs())
}

/// Days since 1970-01-01 to (year, month, day), proleptic Gregorian (Hinnant's algorithm).
pub fn civil_from_days(days: i64) -> (i64, u32, u32) {
    let z = days + 719_468;
    let era = z.div_euclid(146_097);
    let doe = z.rem_euclid(146_097);
    let yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let day = (doy - (153 * mp + 2) / 5 + 1) as u32;
    let month = if mp < 10 { mp + 3 } else { mp - 9 } as u32;
    let year = yoe + era * 400 + i64::from(month <= 2);
    (year, month, day)
}

/// `YYYY-MM-DDTHH:MM:SSZ`.
pub fn format_utc(secs: u64) -> String {
    let (y, m, d) = civil_from_days((secs / 86_400) as i64);
    let rem = secs % 86_400;
    format!(
        "{y:04}-{m:02}-{d:02}T{:02}:{:02}:{:02}Z",
        rem / 3600,
        rem % 3600 / 60,
        rem % 60
    )
}

/// `RIXE-<yyyymmdd>-<8 lowercase hex>`.
pub fn make_id(secs: u64, content_sha256_hex: &str) -> String {
    let (y, m, d) = civil_from_days((secs / 86_400) as i64);
    format!("RIXE-{y:04}{m:02}{d:02}-{}", &content_sha256_hex[..8])
}

pub fn is_valid_id(id: &str) -> bool {
    let b = id.as_bytes();
    b.len() == 22
        && id.starts_with("RIXE-")
        && b[5..13].iter().all(u8::is_ascii_digit)
        && b[13] == b'-'
        && b[14..]
            .iter()
            .all(|c| matches!(c, b'0'..=b'9' | b'a'..=b'f'))
}

/// Folders of the queue whose name is a valid id (real directories only, never symlinks).
pub fn report_dirs(queue: &Path) -> Result<Vec<(String, PathBuf)>> {
    let mut found = Vec::new();
    if !queue.exists() {
        return Ok(found);
    }
    for entry in fs::read_dir(queue)? {
        let entry = entry?;
        let name = entry.file_name().to_string_lossy().into_owned();
        if is_valid_id(&name) && entry.file_type()?.is_dir() {
            found.push((name, entry.path()));
        }
    }
    found.sort();
    Ok(found)
}

pub fn read_report_json(dir: &Path) -> Option<Value> {
    serde_json::from_str(&fs::read_to_string(dir.join("report.json")).ok()?).ok()
}

/// Duplicate protection (spec 69.3): id of a queued report with the same content hash.
pub fn find_by_hash(queue: &Path, content_sha256: &str) -> Result<Option<String>> {
    for (id, dir) in report_dirs(queue)? {
        let hash =
            read_report_json(&dir).and_then(|v| v["content_sha256"].as_str().map(String::from));
        if hash.as_deref() == Some(content_sha256) {
            return Ok(Some(id));
        }
    }
    Ok(None)
}

/// Validates the id strictly and checks the canonical path is a direct child of the queue.
pub fn resolve(queue: &Path, id: &str) -> Result<PathBuf> {
    if !is_valid_id(id) {
        return Err(Error::Usage(format!("not a valid report id: {id:?}")));
    }
    let root = queue
        .canonicalize()
        .map_err(|_| Error::Failure(format!("no report {id} (queue folder not found)")))?;
    let dir = root
        .join(id)
        .canonicalize()
        .map_err(|_| Error::Failure(format!("no report {id} in the queue")))?;
    if dir.parent() != Some(root.as_path()) || !dir.is_dir() {
        return Err(Error::Failure(format!(
            "refusing {id}: not inside the queue"
        )));
    }
    Ok(dir)
}

pub fn delete(queue: &Path, id: &str) -> Result<()> {
    let dir = resolve(queue, id)?;
    fs::remove_dir_all(dir)?;
    Ok(())
}

/// Deletes every folder whose name is a valid id, nothing else. Returns how many.
pub fn purge(queue: &Path) -> Result<usize> {
    let dirs = report_dirs(queue)?;
    for (_, dir) in &dirs {
        fs::remove_dir_all(dir)?;
    }
    Ok(dirs.len())
}

pub struct ListEntry {
    pub id: String,
    pub category: String,
    pub date: String,
    pub status: String,
}

/// Incomplete or unreadable folders are listed too, with category "?" so the player can delete them.
pub fn list(queue: &Path) -> Result<Vec<ListEntry>> {
    let mut entries = Vec::new();
    for (id, dir) in report_dirs(queue)? {
        let json = read_report_json(&dir);
        let get = |key: &str| {
            json.as_ref()
                .and_then(|v| v[key].as_str())
                .map(String::from)
        };
        entries.push(match (get("category"), get("created_utc")) {
            (Some(category), Some(date)) => ListEntry {
                id,
                category,
                date: date.chars().take(10).collect(),
                status: STATUS.to_string(),
            },
            _ => ListEntry {
                id,
                category: "?".into(),
                date: "?".into(),
                status: "incomplete (report.json missing or unreadable)".into(),
            },
        });
    }
    Ok(entries)
}

#[cfg(test)]
mod tests {
    use super::*;

    const HASH: &str = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

    fn fake_report(queue: &Path, id: &str, category: &str) {
        let dir = queue.join(id);
        fs::create_dir_all(&dir).unwrap();
        let json = format!(
            r#"{{"category":"{category}","created_utc":"2026-12-18T10:00:00Z","content_sha256":"{id}"}}"#
        );
        fs::write(dir.join("report.json"), json).unwrap();
    }

    #[test]
    fn date_conversion() {
        assert_eq!(civil_from_days(0), (1970, 1, 1));
        assert_eq!(civil_from_days(11_016), (2000, 2, 29));
        assert_eq!(civil_from_days(-1), (1969, 12, 31));
        assert_eq!(format_utc(0), "1970-01-01T00:00:00Z");
        assert_eq!(format_utc(1_781_740_800 + 3661), "2026-06-18T01:01:01Z");
        assert_eq!(format_utc(1_798_761_599), "2026-12-31T23:59:59Z");
        assert_eq!(format_utc(1_798_761_600), "2027-01-01T00:00:00Z");
    }

    #[test]
    fn id_format() {
        let id = make_id(1_781_740_800, HASH);
        assert_eq!(id, "RIXE-20260618-01234567");
        assert!(is_valid_id(&id));
        for bad in [
            "",
            "RIXE-20260618-0123456",
            "RIXE-20260618-012345678",
            "RIXE-20260618-0123456G",
            "RIXE-20260618-0123456A",
            "rixe-20260618-01234567",
            "RIXE-2026061a-01234567",
            "RIXE_20260618-01234567",
            "../RIXE-20260618-01234567",
            "RIXE-20260618-01234567/",
        ] {
            assert!(!is_valid_id(bad), "{bad}");
        }
    }

    #[test]
    fn delete_refuses_traversal_and_unknown() {
        let tmp = tempfile::tempdir().unwrap();
        let queue = tmp.path().join("q");
        fs::create_dir(&queue).unwrap();
        fake_report(&queue, "RIXE-20261218-aaaaaaaa", "crash");
        fs::create_dir(tmp.path().join("RIXE-20261218-bbbbbbbb")).unwrap();
        assert!(matches!(
            delete(&queue, "../RIXE-20261218-bbbbbbbb"),
            Err(Error::Usage(_))
        ));
        assert!(matches!(delete(&queue, ".."), Err(Error::Usage(_))));
        assert!(matches!(
            delete(&queue, "RIXE-20261218-cccccccc"),
            Err(Error::Failure(_))
        ));
        assert!(tmp.path().join("RIXE-20261218-bbbbbbbb").exists());
        delete(&queue, "RIXE-20261218-aaaaaaaa").unwrap();
        assert!(!queue.join("RIXE-20261218-aaaaaaaa").exists());
    }

    #[test]
    fn purge_touches_only_matching_folders() {
        let tmp = tempfile::tempdir().unwrap();
        let q = tmp.path();
        fake_report(q, "RIXE-20261218-aaaaaaaa", "crash");
        fake_report(q, "RIXE-20261218-bbbbbbbb", "audio");
        fs::create_dir(q.join("notes")).unwrap();
        fs::create_dir(q.join("RIXE-20261218-ZZZZZZZZ")).unwrap();
        fs::write(q.join("RIXE-20261218-cccccccc"), "a file, not a folder").unwrap();
        assert_eq!(purge(q).unwrap(), 2);
        assert!(q.join("notes").exists());
        assert!(q.join("RIXE-20261218-ZZZZZZZZ").exists());
        assert!(q.join("RIXE-20261218-cccccccc").exists());
        assert_eq!(purge(&q.join("missing")).unwrap(), 0);
    }

    #[test]
    fn list_survives_a_damaged_date() {
        let tmp = tempfile::tempdir().unwrap();
        let dir = tmp.path().join("RIXE-20261218-aaaaaaaa");
        fs::create_dir(&dir).unwrap();
        // Byte 10 falls inside the "é".
        let json = r#"{"category":"crash","created_utc":"2026-12-1é tail"}"#;
        fs::write(dir.join("report.json"), json).unwrap();
        assert_eq!(list(tmp.path()).unwrap()[0].date, "2026-12-1é");
    }

    #[test]
    fn list_shows_reports_and_incomplete_folders() {
        let tmp = tempfile::tempdir().unwrap();
        let q = tmp.path();
        fake_report(q, "RIXE-20261218-aaaaaaaa", "crash");
        fs::create_dir(q.join("RIXE-20261218-bbbbbbbb")).unwrap();
        let entries = list(q).unwrap();
        assert_eq!(entries.len(), 2);
        assert_eq!(entries[0].category, "crash");
        assert_eq!(entries[0].date, "2026-12-18");
        assert_eq!(entries[0].status, STATUS);
        assert_eq!(entries[1].category, "?");
        assert!(entries[1].status.starts_with("incomplete"));
    }
}
