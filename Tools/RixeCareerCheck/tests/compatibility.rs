use rixe_career_check::{
    MAX_BYTES, SaveError,
    compatibility::{Compatibility, classify},
    validate,
};
use sha2::{Digest, Sha256};
use std::fmt::Write as _;
fn frame(body: &str) -> Vec<u8> {
    let mut s = format!("{body}SHA256 ");
    for b in Sha256::digest(body.as_bytes()) {
        write!(&mut s, "{b:02x}").unwrap();
    }
    s.push('\n');
    s.into_bytes()
}
#[test]
fn known_cpp_variants() {
    let valid = frame("RIXE-CAREER 1\nc\txp\t123\n");
    let mut utf8 = vec![0xef, 0xbb, 0xbf];
    utf8.extend(&valid);
    let mut utf16 = vec![0xff, 0xfe];
    for u in std::str::from_utf8(&valid).unwrap().encode_utf16() {
        utf16.extend(u.to_le_bytes());
    }
    let mut trailing = valid.clone();
    trailing.insert(trailing.len() - 1, b' ');
    let variants = [
        utf8,
        utf16,
        frame("RIXE-CAREER 1\r\nc\txp\t123\r\n"),
        trailing,
        valid[..valid.len() - 1].to_vec(),
    ];
    for v in variants {
        assert_eq!(classify(&v), Compatibility::LegacyReadable(1));
        assert!(validate(&v).is_err());
    }
    assert_eq!(
        classify(&frame("RIXE-CAREER 01\n")),
        Compatibility::LegacyReadable(0)
    );
    assert_eq!(classify(&valid), Compatibility::Canonical(1));
}
#[test]
fn future_protection_without_reading_all() {
    assert_eq!(
        classify(&frame("RIXE-CAREER 2\n")),
        Compatibility::FuturePreserve(2)
    );
    assert_eq!(
        classify(b"RIXE-CAREER 2\n"),
        Compatibility::Rejected(SaveError::Checksum)
    );
    let mut future = b"RIXE-CAREER 2\n".to_vec();
    future.resize(MAX_BYTES + 1, b'x');
    assert_eq!(classify(&future), Compatibility::FuturePreserve(2));
    let mut old = b"RIXE-CAREER 1\n".to_vec();
    old.resize(MAX_BYTES + 1, b'x');
    assert_eq!(classify(&old), Compatibility::Rejected(SaveError::TooLarge));
}
#[test]
fn original_integrity_not_normalized_away() {
    let mut bad = frame("RIXE-CAREER 1\r\nc\txp\t123\r\n");
    let i = bad.iter().position(|&b| b == b'3').unwrap();
    bad[i] = b'4';
    assert_eq!(classify(&bad), Compatibility::Rejected(SaveError::Checksum));
    assert_eq!(
        classify(&frame("RIXE-CAREER 1\nc\txp\t-1\n")),
        Compatibility::Rejected(SaveError::Counter)
    );
    assert_eq!(
        classify(&frame("RIXE-CAREER 1\nc\txp\t1\nc\tXP\t2\n")),
        Compatibility::Rejected(SaveError::Duplicate)
    );
    assert!(classify(&[0xff, 0xfe, 0x52]).eq(&Compatibility::Rejected(SaveError::Encoding)));
}
