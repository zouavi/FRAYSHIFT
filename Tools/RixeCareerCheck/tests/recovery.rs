//! Main/backup choice on synthetic snapshots. Expected codes are those the native reader returned.
use rixe_career_check::{
    MAX_BYTES,
    recovery::{LoadDecision, decide},
};
use sha2::{Digest, Sha256};
use std::collections::BTreeMap;
use std::fmt::Write as _;

fn frame(body: &str) -> Vec<u8> {
    let mut out = format!("{body}SHA256 ");
    for byte in Sha256::digest(body.as_bytes()) {
        write!(&mut out, "{byte:02x}").unwrap();
    }
    out.push('\n');
    out.into_bytes()
}

fn oversized(header: &str) -> Vec<u8> {
    let mut out = header.as_bytes().to_vec();
    out.resize(MAX_BYTES + 1, b'x');
    out
}

fn main_file() -> Vec<u8> {
    frame("RIXE-CAREER 1\nc\txp\t123\n")
}

fn backup_file() -> Vec<u8> {
    frame("RIXE-CAREER 1\nc\txp\t70\nc\tstat\t5\n")
}

fn backup_counters() -> BTreeMap<String, u64> {
    BTreeMap::from([("xp".to_owned(), 70), ("stat".to_owned(), 5)])
}

#[test]
fn every_native_pair_gives_the_same_choice() {
    let (main, backup) = (main_file(), backup_file());
    let future = frame("RIXE-CAREER 2\nfuture\n");
    let damaged = b"RIXE-CAREER 1\nc\txp\t9\nSHA256 0\n".to_vec();
    let (large_future, large_old) = (oversized("RIXE-CAREER 2\n"), oversized("RIXE-CAREER 1\n"));
    for (name, main, backup, code) in [
        ("neither", None, None, 0),
        ("future_backup", Some(&main), Some(&future), 1),
        ("missing_main", None, Some(&backup), 2),
        ("damaged_main", Some(&damaged), Some(&backup), 2),
        ("oversize_old_main", Some(&large_old), Some(&backup), 2),
        ("both_damaged", Some(&damaged), Some(&damaged), 3),
        ("only_damaged", Some(&damaged), None, 3),
        ("future_main", Some(&future), Some(&backup), 4),
        (
            "oversize_future_main",
            Some(&large_future),
            Some(&backup),
            4,
        ),
        ("damaged_future_backup", Some(&damaged), Some(&future), 4),
        ("only_future_backup", None, Some(&future), 4),
    ] {
        let decision = decide(main.map(Vec::as_slice), backup.map(Vec::as_slice));
        assert_eq!(decision.native_code(), code, "{name}");
        let expected = match code {
            1 => Some(BTreeMap::from([("xp".to_owned(), 123)])),
            2 => Some(backup_counters()),
            _ => None,
        };
        assert_eq!(decision.counters(), expected.as_ref(), "{name}");
    }
}

#[test]
fn any_single_damaged_byte_or_cut_falls_back_to_the_backup() {
    let (main, backup) = (main_file(), backup_file());
    for index in 0..main.len() {
        let mut changed = main.clone();
        changed[index] = b'#';
        let decision = decide(Some(&changed), Some(&backup));
        // Only the last newline may change without losing the file: it is not covered by the
        // hash, but '#' there is not whitespace, so the hash itself becomes invalid.
        assert_eq!(
            decision,
            LoadDecision::RecoveredFromBackup(backup_counters()),
            "byte {index}"
        );
        // The game accepts a file cut just before its last newline.
        let cut = decide(Some(&main[..index]), Some(&backup));
        let code = if index == main.len() - 1 { 1 } else { 2 };
        assert_eq!(cut.native_code(), code, "cut at {index}");
    }
}

#[test]
fn an_old_format_is_accepted_from_either_file() {
    let old = frame("RIXE-CAREER 01\r\nc\txp\t70\r\nc\tstat\t5\r\n");
    let damaged = b"damaged".as_slice();
    assert_eq!(
        decide(Some(&old), None),
        LoadDecision::Loaded(backup_counters())
    );
    assert_eq!(
        decide(Some(damaged), Some(&old)),
        LoadDecision::RecoveredFromBackup(backup_counters())
    );
}
