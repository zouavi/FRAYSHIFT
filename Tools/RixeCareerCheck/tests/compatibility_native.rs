//! Additional cases with actual native oracle results from the 69-case Windows corpus.
use rixe_career_check::{
    MAX_BYTES, SaveError,
    compatibility::{Compatibility, SnapshotDetails, classify, inspect},
    validate,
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

#[test]
fn native_header_row_case_and_line_boundaries_keep_values_and_key_spelling() {
    for old in [
        frame("rixe-career 1\nc\tStat\t123\n"),
        frame("RIXE-CAREER 1\nC\tStat\t123\n"),
        frame("RIXE-CAREER 1\rc\tStat\t123\n"),
        frame("RIXE-CAREER 1\n\nc\tStat\t123\n\n"),
    ] {
        let expected = BTreeMap::from([("Stat".to_owned(), 123)]);
        assert_eq!(inspect(&old), SnapshotDetails::LegacyReadable(expected));
        assert_eq!(classify(&old), Compatibility::LegacyReadable(1));
        assert!(validate(&old).is_err());
    }
    assert_eq!(
        inspect(&frame("RIXE-CAREER 1\nC\txp\t1\nc\tXP\t2\n")),
        SnapshotDetails::Rejected(SaveError::Duplicate)
    );
    // The native oracle rejected a lowercase digest marker. Do not normalize
    // it or turn an incorrect hash over the normalized body into acceptance.
    let incorrect = frame("RIXE-CAREER 1\nc\txp\t123\n");
    let lowercase_marker = String::from_utf8(incorrect)
        .unwrap()
        .replace("SHA256 ", "sha256 ");
    assert_eq!(
        inspect(lowercase_marker.as_bytes()),
        SnapshotDetails::Rejected(SaveError::Checksum)
    );
    let leading_blank = frame("\nRIXE-CAREER 1\nc\txp\t123\n");
    assert_eq!(
        inspect(&leading_blank),
        SnapshotDetails::Rejected(SaveError::Header)
    );
}

#[test]
fn native_utf16be_and_nobreak_space_accepted_without_dropping_values() {
    let valid = frame(
        "RIXE-CAREER 1\nc\txp\t123\nc\tstat.MAX-0\t999999999999999999\nc\tzero\t000\nc\tleading\t00042\n",
    );
    let expected = BTreeMap::from([
        ("xp".to_owned(), 123),
        ("stat.MAX-0".to_owned(), 999999999999999999),
        ("zero".to_owned(), 0),
        ("leading".to_owned(), 42),
    ]);
    let mut utf16be = vec![0xfe, 0xff];
    for unit in std::str::from_utf8(&valid).unwrap().encode_utf16() {
        utf16be.extend(unit.to_be_bytes());
    }
    let mut hash_nbsp = valid[..valid.len() - 1].to_vec();
    hash_nbsp.extend("\u{a0}\n".as_bytes());
    for bytes in [&utf16be, &hash_nbsp] {
        assert_eq!(
            inspect(bytes),
            SnapshotDetails::LegacyReadable(expected.clone())
        );
        assert!(validate(bytes).is_err());
    }
    utf16be.push(0);
    assert_eq!(
        inspect(&utf16be),
        SnapshotDetails::Rejected(SaveError::Encoding)
    );
}

#[test]
fn native_version_numeric_prefix_and_saturation_do_not_change_strict_rules() {
    for header in ["+1", "1.5"] {
        let old = frame(&format!("RIXE-CAREER {header}\nc\txp\t123\n"));
        assert_eq!(
            inspect(&old),
            SnapshotDetails::LegacyReadable(BTreeMap::from([("xp".to_owned(), 123)]))
        );
        assert!(validate(&old).is_err());
    }
    for (header, expected) in [
        ("+2", 2),
        ("2.0", 2),
        ("2147483648", i32::MAX as u32),
        ("4294967296", i32::MAX as u32),
    ] {
        assert_eq!(
            inspect(&frame(&format!("RIXE-CAREER {header}\n"))),
            SnapshotDetails::FuturePreserve(expected)
        );
    }
    // Full native Parse rejected a trailing space, and future without marker
    // is still classified as damage in the diagnostic; never a write policy.
    for header in ["1 ", "0", "1e0", "-1"] {
        assert_eq!(
            inspect(&frame(&format!("RIXE-CAREER {header}\n"))),
            SnapshotDetails::Rejected(SaveError::Header)
        );
    }
    assert_eq!(
        inspect(b"RIXE-CAREER +2\n"),
        SnapshotDetails::Rejected(SaveError::Checksum)
    );
}

#[test]
fn native_full_size_and_oversize_header_probe_remain_distinct() {
    let body = "RIXE-CAREER 1\nc\txp\t123\n";
    let pad = MAX_BYTES - frame(body).len();
    let exact = frame(&format!("{body}{}", "\n".repeat(pad)));
    assert_eq!(exact.len(), MAX_BYTES);
    assert_eq!(
        inspect(&exact),
        SnapshotDetails::LegacyReadable(BTreeMap::from([("xp".to_owned(), 123)]))
    );
    assert!(validate(&exact).is_err());
    let larger = frame(&format!("{body}{}", "\n".repeat(pad + 1)));
    assert_eq!(
        inspect(&larger),
        SnapshotDetails::Rejected(SaveError::TooLarge)
    );
    // The native bounded prefix probe trims the version's end, unlike Parse.
    for header in ["rixe-career 2\n", "RIXE-CAREER +2\n", "RIXE-CAREER 2 \n"] {
        let mut too_large = header.as_bytes().to_vec();
        too_large.resize(MAX_BYTES + 1, b'x');
        assert_eq!(inspect(&too_large), SnapshotDetails::FuturePreserve(2));
    }
    let mut no_line = b"RIXE-CAREER 2".to_vec();
    no_line.resize(MAX_BYTES + 1, b'x');
    assert_eq!(
        inspect(&no_line),
        SnapshotDetails::Rejected(SaveError::TooLarge)
    );
}
