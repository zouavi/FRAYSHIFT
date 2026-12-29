//! Synthetic checks for the detailed diagnostic. The strict validator stays unchanged.
use rixe_career_check::{
    SaveError,
    compatibility::{Compatibility, SnapshotDetails, classify, inspect},
    validate,
};
use sha2::{Digest, Sha256};
use std::collections::BTreeMap;
use std::fmt::Write as _;

fn frame(body: &str) -> Vec<u8> {
    let mut formatted = format!("{body}SHA256 ");
    for byte in Sha256::digest(body.as_bytes()) {
        write!(&mut formatted, "{byte:02x}").unwrap();
    }
    formatted.push('\n');
    formatted.into_bytes()
}

#[test]
fn values_not_only_count_agree_in_canonical_and_legacy_frames() {
    let body = "RIXE-CAREER 1\nc\txp\t123\nc\tstat.MAX-0\t999999999999999999\nc\tzero\t000\nc\tleading\t00042\n";
    let canonical = frame(body);
    let expected = BTreeMap::from([
        ("xp".to_owned(), 123),
        ("stat.MAX-0".to_owned(), 999999999999999999),
        ("zero".to_owned(), 0),
        ("leading".to_owned(), 42),
    ]);
    assert_eq!(
        inspect(&canonical),
        SnapshotDetails::Canonical(expected.clone())
    );
    let strict = validate(&canonical).unwrap();
    assert_eq!(
        strict
            .into_iter()
            .map(|(name, value)| (name.to_owned(), value))
            .collect::<BTreeMap<_, _>>(),
        expected
    );
    let mut bom = vec![0xef, 0xbb, 0xbf];
    bom.extend(&canonical);
    let mut utf16 = vec![0xff, 0xfe];
    for unit in std::str::from_utf8(&canonical).unwrap().encode_utf16() {
        utf16.extend(unit.to_le_bytes());
    }
    for old in [
        bom,
        utf16,
        frame(&body.replace('\n', "\r\n")),
        canonical[..canonical.len() - 1].to_vec(),
    ] {
        assert_eq!(
            inspect(&old),
            SnapshotDetails::LegacyReadable(expected.clone())
        );
        assert_eq!(classify(&old), Compatibility::LegacyReadable(4));
        assert!(validate(&old).is_err());
    }
}

#[test]
fn all_256_values_and_names_match_without_truncating() {
    let mut body = String::from("RIXE-CAREER 01\n");
    let mut expected = BTreeMap::new();
    for index in 0..256_u64 {
        let key = format!("stat.{index:03}");
        let value = 999999999999999999 - index;
        writeln!(&mut body, "c\t{key}\t{value}").unwrap();
        expected.insert(key, value);
    }
    let old = frame(&body);
    assert_eq!(classify(&old), Compatibility::LegacyReadable(256));
    assert_eq!(inspect(&old), SnapshotDetails::LegacyReadable(expected));
}

#[test]
fn rejected_and_future_inputs_never_expose_partial_values() {
    assert_eq!(
        inspect(&frame("RIXE-CAREER 1\nc\txp\t1\nc\tXP\t2\n")),
        SnapshotDetails::Rejected(SaveError::Duplicate)
    );
    assert_eq!(
        inspect(&frame("RIXE-CAREER 1\nc\txp\t1\nc\tother\t-2\n")),
        SnapshotDetails::Rejected(SaveError::Counter)
    );
    assert_eq!(
        inspect(&frame("RIXE-CAREER 2\nc\txp\t123\n")),
        SnapshotDetails::FuturePreserve(2)
    );
    let mut damaged = frame("RIXE-CAREER 1\nc\txp\t123\n");
    damaged[19] = b'9';
    assert_eq!(
        inspect(&damaged),
        SnapshotDetails::Rejected(SaveError::Checksum)
    );
}
