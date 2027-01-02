//! Building, writing, previewing and amending one report folder.

use crate::queue::{self, format_utc, make_id};
use crate::{Error, Result, STATUS, redact};
use serde_json::{Value, json};
use sha2::{Digest, Sha256};
use std::fs;
use std::io::Read;
use std::path::{Path, PathBuf};

pub const CATEGORIES: [&str; 7] = [
    "crash",
    "visual",
    "audio",
    "controls",
    "network",
    "interface",
    "gameplay",
];
pub const DESCRIPTION_MAX: usize = 4000;
pub const FIELD_MAX: usize = 2000;
pub const ATTACHMENT_MAX_BYTES: u64 = 8 * 1024 * 1024;
pub const ATTACHMENT_MAX_COUNT: usize = 3;
pub const DEFAULT_LOG_LINES: usize = 400;
const LOG_FILE_MAX_BYTES: u64 = 32 * 1024 * 1024;
const PNG_MAGIC: [u8; 8] = [0x89, b'P', b'N', b'G', 0x0D, 0x0A, 0x1A, 0x0A];

#[derive(Default)]
pub struct NewInput {
    pub category: String,
    pub description: String,
    pub steps: String,
    pub expected: String,
    pub observed: String,
    pub with_system_info: bool,
    pub game_version: String,
    pub build: String,
    pub logs: Vec<PathBuf>,
    pub log_lines: Option<usize>,
    pub attachments: Vec<PathBuf>,
}

/// Only these fields, only with `--with-system-info`. No user name, machine name, IP, MAC,
/// serial or environment variable is ever read.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct SystemInfo {
    pub game_version: Option<String>,
    pub build: Option<String>,
    pub os: String,
    pub arch: String,
    pub logical_cpus: Option<usize>,
}

impl SystemInfo {
    pub fn collect(game_version: &str, build: &str) -> Self {
        let opt = |s: &str| (!s.is_empty()).then(|| s.to_string());
        SystemInfo {
            game_version: opt(game_version),
            build: opt(build),
            os: std::env::consts::OS.to_string(),
            arch: std::env::consts::ARCH.to_string(),
            logical_cpus: std::thread::available_parallelism().ok().map(|n| n.get()),
        }
    }

    fn to_json(&self) -> Value {
        json!({"game_version": self.game_version, "build": self.build, "os": self.os,
               "arch": self.arch, "logical_cpus": self.logical_cpus})
    }
}

pub struct Created {
    pub id: String,
    pub duplicate: bool,
}

pub fn cap(text: &str, max_chars: usize) -> String {
    text.trim()
        .chars()
        .take(max_chars)
        .collect::<String>()
        .trim_end()
        .to_string()
}

pub fn check_category(category: &str) -> Result<String> {
    let category = category.trim().to_lowercase();
    if CATEGORIES.contains(&category.as_str()) {
        Ok(category)
    } else {
        Err(Error::Usage(format!(
            "unknown category {category:?}: use one of {}",
            CATEGORIES.join(", ")
        )))
    }
}

/// Only PNG and JPEG, checked by magic bytes; returns the neutral extension.
pub fn image_extension(bytes: &[u8]) -> Option<&'static str> {
    if bytes.starts_with(&PNG_MAGIC) {
        Some("png")
    } else if bytes.starts_with(&[0xFF, 0xD8, 0xFF]) {
        Some("jpg")
    } else {
        None
    }
}

/// Read exactly the bounded size observed on the already opened source.
/// Logs may append after this snapshot; attachments must not grow during the read.
fn read_snapshot(mut reader: impl Read, size: u64, limit: u64, exact_end: bool) -> Result<Vec<u8>> {
    if size > limit || usize::try_from(size).is_err() {
        return Err(Error::Failure("input exceeds byte limit".to_owned()));
    }
    let mut bytes = vec![0; size as usize];
    reader.read_exact(&mut bytes)?;
    if exact_end && reader.read(&mut [0_u8; 1])? != 0 {
        return Err(Error::Failure("attachment changed during read".to_owned()));
    }
    Ok(bytes)
}

/// Reads one explicitly chosen attachment and returns (neutral name, bytes).
pub fn load_attachment(path: &Path, index: usize) -> Result<(String, Vec<u8>)> {
    let file = fs::File::open(path)
        .map_err(|e| Error::Failure(format!("cannot read attachment {}: {e}", path.display())))?;
    let metadata = file.metadata()?;
    if !metadata.is_file() {
        return Err(Error::Failure(
            "attachment is not a regular file".to_owned(),
        ));
    }
    let size = metadata.len();
    if size > ATTACHMENT_MAX_BYTES {
        return Err(Error::Failure(format!(
            "attachment {} is {size} bytes, the limit is {ATTACHMENT_MAX_BYTES}",
            path.display()
        )));
    }
    let bytes = read_snapshot(file, size, ATTACHMENT_MAX_BYTES, true)?;
    let ext = image_extension(&bytes).ok_or_else(|| {
        Error::Failure(format!(
            "attachment {} is not a PNG or JPEG image",
            path.display()
        ))
    })?;
    Ok((format!("attachment-{index}.{ext}"), bytes))
}

/// UTF-8, or UTF-16 with its byte order mark (a log saved again by Notepad or PowerShell).
fn decode_log(bytes: &[u8]) -> String {
    let utf16 = |unit: fn([u8; 2]) -> u16| {
        let units: Vec<u16> = bytes[2..]
            .as_chunks::<2>()
            .0
            .iter()
            .map(|pair| unit(*pair))
            .collect();
        String::from_utf16_lossy(&units)
    };
    if bytes.starts_with(&[0xFF, 0xFE]) {
        utf16(u16::from_le_bytes)
    } else if bytes.starts_with(&[0xFE, 0xFF]) {
        utf16(u16::from_be_bytes)
    } else {
        String::from_utf8_lossy(bytes).into_owned()
    }
}

fn read_log(path: &Path, keep: usize, index: usize) -> Result<String> {
    let file = fs::File::open(path)
        .map_err(|e| Error::Failure(format!("cannot read log {}: {e}", path.display())))?;
    let metadata = file.metadata()?;
    if !metadata.is_file() {
        return Err(Error::Failure("log is not a regular file".to_owned()));
    }
    let size = metadata.len();
    if size > LOG_FILE_MAX_BYTES {
        return Err(Error::Failure(format!(
            "log {} is larger than 32 MiB",
            path.display()
        )));
    }
    let text = decode_log(&read_snapshot(file, size, LOG_FILE_MAX_BYTES, false)?);
    Ok(format!(
        "== log-{index} ==\n{}",
        redact::redact_logs(&text, keep)
    ))
}

/// Normalized content hash: length-prefixed fields so no two inputs share a byte stream.
fn content_hash(
    fields: &[&str],
    with_info: Option<&SystemInfo>,
    logs: &str,
    files: &[(String, Vec<u8>)],
) -> String {
    let mut h = Sha256::new();
    let mut put = |bytes: &[u8]| {
        h.update((bytes.len() as u64).to_le_bytes());
        h.update(bytes);
    };
    fields.iter().for_each(|f| put(f.as_bytes()));
    put(&[u8::from(with_info.is_some())]);
    if let Some(info) = with_info {
        put(info.to_json().to_string().as_bytes());
    }
    put(logs.as_bytes());
    files.iter().for_each(|(_, bytes)| put(bytes));
    h.finalize().iter().map(|b| format!("{b:02x}")).collect()
}

/// Builds the report and writes its folder in the queue, or returns the existing duplicate.
pub fn create(queue: &Path, input: &NewInput, now_secs: u64) -> Result<Created> {
    let category = check_category(&input.category)?;
    let description = cap(&input.description, DESCRIPTION_MAX);
    if description.is_empty() {
        return Err(Error::Usage(
            "--description is required and must not be empty".into(),
        ));
    }
    if input.attachments.len() > ATTACHMENT_MAX_COUNT {
        return Err(Error::Usage(format!(
            "at most {ATTACHMENT_MAX_COUNT} attachments are allowed"
        )));
    }
    let (steps, expected, observed) = (
        cap(&input.steps, FIELD_MAX),
        cap(&input.expected, FIELD_MAX),
        cap(&input.observed, FIELD_MAX),
    );
    let info = input.with_system_info.then(|| {
        SystemInfo::collect(
            &cap(&input.game_version, FIELD_MAX),
            &cap(&input.build, FIELD_MAX),
        )
    });
    let keep = input.log_lines.unwrap_or(DEFAULT_LOG_LINES);
    let logs = input
        .logs
        .iter()
        .enumerate()
        .map(|(index, p)| read_log(p, keep, index + 1))
        .collect::<Result<Vec<_>>>()?
        .join("\n");
    let files = input
        .attachments
        .iter()
        .enumerate()
        .map(|(i, p)| load_attachment(p, i + 1))
        .collect::<Result<Vec<_>>>()?;

    let hash = content_hash(
        &[&category, &description, &steps, &expected, &observed],
        info.as_ref(),
        &logs,
        &files,
    );
    if let Some(existing) = queue::find_by_hash(queue, &hash)? {
        return Ok(Created {
            id: existing,
            duplicate: true,
        });
    }
    let id = make_id(now_secs, &hash);
    let target = queue.join(&id);
    if target.exists() {
        return Err(Error::Failure(format!(
            "id collision on {id}; nothing written"
        )));
    }
    let report = json!({
        "schema_version": 1, "id": id, "status": STATUS, "created_utc": format_utc(now_secs),
        "content_sha256": hash, "category": category, "description": description,
        "steps": steps, "expected": expected, "observed": observed,
        "system_info": info.as_ref().map(SystemInfo::to_json),
        "logs_included": !input.logs.is_empty(),
        "attachments": files.iter().map(|(n, b)| json!({"file": n, "bytes": b.len()})).collect::<Vec<_>>(),
        "notes": Vec::<Value>::new(),
    });
    fs::create_dir_all(queue)?;
    let staging = queue.join(format!(".tmp-{id}"));
    let _ = fs::remove_dir_all(&staging);
    fs::create_dir(&staging)?;
    let written = write_folder(
        &staging,
        &report,
        (!input.logs.is_empty()).then_some(logs.as_str()),
        &files,
    );
    if let Err(e) = written.and_then(|()| fs::rename(&staging, &target).map_err(Error::from)) {
        let _ = fs::remove_dir_all(&staging);
        return Err(e);
    }
    Ok(Created {
        id,
        duplicate: false,
    })
}

fn write_folder(
    dir: &Path,
    report: &Value,
    logs: Option<&str>,
    files: &[(String, Vec<u8>)],
) -> Result<()> {
    write_report_files(dir, report)?;
    if let Some(logs) = logs {
        fs::write(dir.join("logs-redacted.txt"), logs)?;
    }
    for (name, bytes) in files {
        fs::write(dir.join(name), bytes)?;
    }
    Ok(())
}

fn write_report_files(dir: &Path, report: &Value) -> Result<()> {
    let json = serde_json::to_string_pretty(report).map_err(|e| Error::Failure(e.to_string()))?;
    fs::write(dir.join("report.json"), json + "\n")?;
    fs::write(dir.join("report.txt"), render_text(report)?)?;
    Ok(())
}

fn text_of(report: &Value, key: &str) -> Result<String> {
    report[key]
        .as_str()
        .map(String::from)
        .ok_or_else(|| Error::Failure(format!("incomplete report: field {key:?} is missing")))
}

/// Human-readable form of report.json (same content).
pub fn render_text(report: &Value) -> Result<String> {
    let given = |key: &str| -> Result<String> {
        let v = text_of(report, key)?;
        Ok(if v.is_empty() {
            "(not given)".into()
        } else {
            v
        })
    };
    let mut t = format!(
        "RIXE bug report\nId: {}\nCreated (UTC): {}\nStatus: {}\nCategory: {}\n\nDescription:\n{}\n\n",
        text_of(report, "id")?,
        text_of(report, "created_utc")?,
        text_of(report, "status")?,
        text_of(report, "category")?,
        text_of(report, "description")?
    );
    t += &format!(
        "Steps to reproduce:\n{}\n\nExpected result:\n{}\n\nObserved result:\n{}\n\n",
        given("steps")?,
        given("expected")?,
        given("observed")?
    );
    match report["system_info"].as_object() {
        None => t += "System information: not included\n",
        Some(info) => {
            t += "System information (opt-in):\n";
            for key in ["game_version", "build", "os", "arch", "logical_cpus"] {
                // `get`, not `[key]`: indexing a map panics when a damaged file lacks the key.
                let shown = info.get(key).and_then(|v| {
                    v.as_str()
                        .map(String::from)
                        .or_else(|| v.as_u64().map(|n| n.to_string()))
                });
                t += &format!(
                    "  {key}: {}\n",
                    shown.unwrap_or_else(|| "(not given)".into())
                );
            }
        }
    }
    t += if report["logs_included"].as_bool() == Some(true) {
        "Logs: included, redacted (see logs-redacted.txt)\n"
    } else {
        "Logs: not included\n"
    };
    let attachments = report["attachments"]
        .as_array()
        .cloned()
        .unwrap_or_default();
    if attachments.is_empty() {
        t += "Attachments: none\n";
    } else {
        t += "Attachments:\n";
        for a in &attachments {
            t += &format!(
                "  {} ({} bytes)\n",
                a["file"].as_str().unwrap_or("?"),
                a["bytes"].as_u64().unwrap_or(0)
            );
        }
    }
    for note in report["notes"].as_array().into_iter().flatten() {
        t += &format!(
            "\nNote {}:\n{}\n",
            note["date"].as_str().unwrap_or("?"),
            note["text"].as_str().unwrap_or("")
        );
    }
    Ok(t)
}

/// Exactly what the folder contains: all text files in full, name and size of the rest.
pub fn preview(dir: &Path) -> Result<String> {
    for required in ["report.json", "report.txt"] {
        if !dir.join(required).is_file() {
            return Err(Error::Failure(format!(
                "incomplete report: {required} is missing"
            )));
        }
    }
    let mut names: Vec<String> = fs::read_dir(dir)?
        .filter_map(|e| e.ok())
        .map(|e| e.file_name().to_string_lossy().into_owned())
        .collect();
    names.sort();
    let mut out = format!(
        "Folder: {}\nNothing in this folder has been sent anywhere.\n",
        dir.display()
    );
    for name in &names {
        let path = dir.join(name);
        if name.ends_with(".txt") || name.ends_with(".json") {
            out += &format!("\n----- {name} -----\n{}", fs::read_to_string(&path)?);
        } else {
            out += &format!(
                "\n----- {name} (attachment, {} bytes) -----\n",
                fs::metadata(&path)?.len()
            );
        }
    }
    Ok(out)
}

/// Appends a dated note to an existing report (report.json and report.txt).
pub fn amend(dir: &Path, note: &str, now_secs: u64) -> Result<()> {
    let note = cap(note, FIELD_MAX);
    if note.is_empty() {
        return Err(Error::Usage(
            "--note is required and must not be empty".into(),
        ));
    }
    let mut report = queue::read_report_json(dir).ok_or_else(|| {
        Error::Failure("incomplete report: report.json is missing or unreadable".into())
    })?;
    render_text(&report)?;
    let mut notes = report["notes"].as_array().cloned().unwrap_or_default();
    notes.push(json!({"date": format_utc(now_secs), "text": note}));
    report["notes"] = Value::Array(notes);
    write_report_files(dir, &report)
}

#[cfg(test)]
mod tests {
    use super::*;

    const NOW: u64 = 1_781_740_800;

    fn input(description: &str) -> NewInput {
        NewInput {
            category: "crash".into(),
            description: description.into(),
            ..NewInput::default()
        }
    }

    fn png(extra: usize) -> Vec<u8> {
        let mut v = PNG_MAGIC.to_vec();
        v.resize(8 + extra, 7);
        v
    }

    #[test]
    fn minimal_report_files_and_status() {
        let q = tempfile::tempdir().unwrap();
        let created = create(q.path(), &input("  it crashed  "), NOW).unwrap();
        assert!(!created.duplicate);
        assert!(queue::is_valid_id(&created.id));
        assert!(created.id.starts_with("RIXE-20260618-"));
        let dir = q.path().join(&created.id);
        let json = queue::read_report_json(&dir).unwrap();
        assert_eq!(json["schema_version"], 1);
        assert_eq!(json["description"], "it crashed");
        assert_eq!(json["status"], STATUS);
        assert!(json["system_info"].is_null());
        assert!(!dir.join("logs-redacted.txt").exists());
        let text = fs::read_to_string(dir.join("report.txt")).unwrap();
        assert!(text.contains("System information: not included"));
        assert!(text.contains("Logs: not included"));
        assert!(text.contains("prepared locally, not sent"));
        assert!(!q.path().join(format!(".tmp-{}", created.id)).exists());
    }

    #[test]
    fn empty_description_and_bad_category_are_usage_errors() {
        let q = tempfile::tempdir().unwrap();
        assert!(matches!(
            create(q.path(), &input("  \n "), NOW),
            Err(Error::Usage(_))
        ));
        let mut bad = input("x");
        bad.category = "lag".into();
        assert!(matches!(create(q.path(), &bad, NOW), Err(Error::Usage(_))));
        assert_eq!(fs::read_dir(q.path()).unwrap().count(), 0);
    }

    #[test]
    fn caps_use_char_boundaries() {
        let long = "é".repeat(5000);
        assert_eq!(cap(&long, DESCRIPTION_MAX).chars().count(), 4000);
        assert_eq!(cap("  hi  ", 10), "hi");
        let q = tempfile::tempdir().unwrap();
        let mut i = input(&long);
        i.steps = "ü".repeat(2500);
        let id = create(q.path(), &i, NOW).unwrap().id;
        let json = queue::read_report_json(&q.path().join(id)).unwrap();
        assert_eq!(json["steps"].as_str().unwrap().chars().count(), 2000);
    }

    #[test]
    fn system_info_only_when_opted_in() {
        let q = tempfile::tempdir().unwrap();
        let mut i = input("a");
        i.game_version = "0.9.1".into();
        i.build = "123".into();
        let without = create(q.path(), &i, NOW).unwrap();
        assert!(
            queue::read_report_json(&q.path().join(&without.id)).unwrap()["system_info"].is_null()
        );
        i.with_system_info = true;
        let with = create(q.path(), &i, NOW).unwrap();
        assert!(!with.duplicate);
        let info =
            queue::read_report_json(&q.path().join(&with.id)).unwrap()["system_info"].clone();
        assert_eq!(info["game_version"], "0.9.1");
        assert_eq!(info["build"], "123");
        assert_eq!(info["os"], std::env::consts::OS);
        assert_eq!(info["arch"], std::env::consts::ARCH);
        assert_eq!(info.as_object().unwrap().len(), 5);
    }

    #[test]
    fn duplicate_is_detected_and_creates_nothing() {
        let q = tempfile::tempdir().unwrap();
        let first = create(q.path(), &input("same"), NOW).unwrap();
        let second = create(q.path(), &input("same"), NOW + 90_000).unwrap();
        assert!(second.duplicate);
        assert_eq!(first.id, second.id);
        assert_eq!(queue::report_dirs(q.path()).unwrap().len(), 1);
        assert!(!create(q.path(), &input("other"), NOW).unwrap().duplicate);
    }

    #[test]
    fn logs_are_opt_in_and_redacted() {
        let q = tempfile::tempdir().unwrap();
        let log = q.path().join("private-name@example.org.log");
        fs::write(
            &log,
            "old\nLogNet: bob@x.org at 10.1.2.3\n[Chat] hi\npassword=abc\n/Game/Demo?RixeKey=sample-key?RixeSeat=sample-seat?game=Demo\n",
        )
        .unwrap();
        let mut i = input("net");
        i.logs = vec![log.clone()];
        i.log_lines = Some(4);
        let queue_dir = q.path().join("queue");
        let id = create(&queue_dir, &i, NOW).unwrap().id;
        let logs = fs::read_to_string(queue_dir.join(&id).join("logs-redacted.txt")).unwrap();
        assert!(logs.contains("LogNet: <email> at <ip>"));
        assert!(logs.contains("password=<redacted>"));
        assert!(logs.starts_with("== log-1 ==\n"));
        assert!(!logs.contains("private-name"));
        assert!(logs.contains("?RixeKey=<redacted>?RixeSeat=<redacted>?game=Demo"));
        assert!(!logs.contains("old") && !logs.contains("Chat") && !logs.contains("bob"));
        let mut missing = input("net");
        missing.logs = vec![q.path().join("nope.log")];
        assert!(matches!(
            create(&queue_dir, &missing, NOW),
            Err(Error::Failure(_))
        ));
    }

    #[test]
    fn snapshot_refuses_oversize_short_or_growing_attachment() {
        assert!(read_snapshot(&b""[..], 5, 4, false).is_err());
        assert!(read_snapshot(&b"abc"[..], 4, 4, false).is_err());
        assert!(read_snapshot(&b"abcde"[..], 4, 4, true).is_err());
        assert_eq!(read_snapshot(&b"abcde"[..], 4, 4, false).unwrap(), b"abcd");
        assert_eq!(read_snapshot(&b"abcd"[..], 4, 4, true).unwrap(), b"abcd");
        assert!(read_snapshot(&b"x"[..], 0, 4, true).is_err());
    }

    #[test]
    fn read_log_excludes_unfinished_record_in_utf8_and_utf16() {
        let directory = tempfile::tempdir().unwrap();
        let path = directory.path().join("synthetic.log");
        let text = "LogNet: complete\r\nFakePerson@exa";
        let le: Vec<u8> = text.encode_utf16().flat_map(u16::to_le_bytes).collect();
        let be: Vec<u8> = text.encode_utf16().flat_map(u16::to_be_bytes).collect();
        for bytes in [
            text.as_bytes().to_vec(),
            [&[0xFF, 0xFE][..], &le[..]].concat(),
            [&[0xFE, 0xFF][..], &be[..]].concat(),
        ] {
            fs::write(&path, &bytes).unwrap();
            assert_eq!(
                read_log(&path, 1, 1).unwrap(),
                "== log-1 ==\nLogNet: complete\n"
            );
            assert_eq!(fs::read(&path).unwrap(), bytes);
        }
    }

    #[test]
    fn utf16_logs_are_redacted() {
        let text = "LogNet: bob@example.org at 10.1.2.3\r\n[Chat] hi\r\npassword=abc\r\n";
        let clean = "LogNet: <email> at <ip>\npassword=<redacted>\n";
        let le: Vec<u8> = text.encode_utf16().flat_map(u16::to_le_bytes).collect();
        let be: Vec<u8> = text.encode_utf16().flat_map(u16::to_be_bytes).collect();
        let cases = [
            [&[0xFF, 0xFE][..], &le[..]].concat(),
            [&[0xFE, 0xFF][..], &be[..]].concat(),
            // No byte order mark; then a file cut in the middle of a character.
            le.clone(),
            [&[0xFF, 0xFE][..], &le[..], &[0x41][..]].concat(),
        ];
        let t = tempfile::tempdir().unwrap();
        let log = t.path().join("wide.log");
        for bytes in cases {
            fs::write(&log, bytes).unwrap();
            assert_eq!(
                read_log(&log, 10, 1).unwrap(),
                format!("== log-1 ==\n{clean}")
            );
        }
    }

    #[test]
    fn amend_survives_missing_system_info_keys() {
        let q = tempfile::tempdir().unwrap();
        let id = create(q.path(), &input("a"), NOW).unwrap().id;
        let dir = q.path().join(id);
        let mut json = queue::read_report_json(&dir).unwrap();
        json["system_info"] = serde_json::json!({});
        fs::write(dir.join("report.json"), json.to_string()).unwrap();
        amend(&dir, "note", NOW).unwrap();
        let text = fs::read_to_string(dir.join("report.txt")).unwrap();
        assert!(text.contains("  os: (not given)"));
    }

    #[test]
    fn attachment_checks() {
        let t = tempfile::tempdir().unwrap();
        let queue_dir = t.path().join("q");
        let good = t.path().join("a.png");
        fs::write(&good, png(10)).unwrap();
        let fake = t.path().join("fake.png");
        fs::write(&fake, b"not an image at all").unwrap();
        let big = t.path().join("big.png");
        fs::write(&big, png(ATTACHMENT_MAX_BYTES as usize)).unwrap();
        let jpg = t.path().join("b.bin");
        fs::write(&jpg, [0xFF, 0xD8, 0xFF, 0xE0, 1, 2]).unwrap();

        let mut i = input("img");
        i.attachments = vec![fake];
        assert!(matches!(
            create(&queue_dir, &i, NOW),
            Err(Error::Failure(_))
        ));
        i.attachments = vec![big];
        assert!(matches!(
            create(&queue_dir, &i, NOW),
            Err(Error::Failure(_))
        ));
        i.attachments = vec![good.clone(); 4];
        assert!(matches!(create(&queue_dir, &i, NOW), Err(Error::Usage(_))));
        i.attachments = vec![good, jpg];
        let id = create(&queue_dir, &i, NOW).unwrap().id;
        let dir = queue_dir.join(id);
        assert!(dir.join("attachment-1.png").is_file());
        assert!(dir.join("attachment-2.jpg").is_file());
        let json = queue::read_report_json(&dir).unwrap();
        assert_eq!(json["attachments"][0]["bytes"], 18);
        assert!(
            preview(&dir)
                .unwrap()
                .contains("attachment-2.jpg (attachment, 6 bytes)")
        );
    }

    #[test]
    fn preview_and_incomplete_reports() {
        let q = tempfile::tempdir().unwrap();
        let id = create(q.path(), &input("see me"), NOW).unwrap().id;
        let p = preview(&q.path().join(&id)).unwrap();
        assert!(p.contains("see me") && p.contains("----- report.json -----"));
        let partial = q.path().join("RIXE-20260618-deadbeef");
        fs::create_dir(&partial).unwrap();
        assert!(matches!(preview(&partial), Err(Error::Failure(_))));
        assert!(matches!(amend(&partial, "n", NOW), Err(Error::Failure(_))));
        fs::write(partial.join("report.json"), r#"{"category":"crash"}"#).unwrap();
        fs::write(partial.join("report.txt"), "x").unwrap();
        assert!(matches!(amend(&partial, "n", NOW), Err(Error::Failure(_))));
    }

    #[test]
    fn amend_appends_dated_notes() {
        let q = tempfile::tempdir().unwrap();
        let id = create(q.path(), &input("a"), NOW).unwrap().id;
        let dir = q.path().join(&id);
        assert!(matches!(amend(&dir, "  ", NOW), Err(Error::Usage(_))));
        amend(&dir, "happens on map 2", NOW + 60).unwrap();
        amend(&dir, "also on map 3", NOW + 120).unwrap();
        let json = queue::read_report_json(&dir).unwrap();
        assert_eq!(json["notes"].as_array().unwrap().len(), 2);
        assert_eq!(json["notes"][0]["date"], "2026-06-18T00:01:00Z");
        let text = fs::read_to_string(dir.join("report.txt")).unwrap();
        assert!(text.contains("happens on map 2") && text.contains("also on map 3"));
        assert_eq!(
            json["content_sha256"],
            queue::read_report_json(&dir).unwrap()["content_sha256"]
        );
    }
}
