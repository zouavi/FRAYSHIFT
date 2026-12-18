use rixe_career_check::{MAX_BYTES, SaveError, validate};
use sha2::{Digest, Sha256};

const FIXTURE: &[u8] = include_bytes!("fixtures/career-v1.txt");

fn save(rows: &str) -> Vec<u8> {
    let body = format!("RIXE-CAREER 1\n{rows}");
    use std::fmt::Write as _;
    let mut output = format!("{body}SHA256 ");
    for byte in Sha256::digest(body.as_bytes()) {
        write!(output, "{byte:02x}").unwrap();
    }
    output.push('\n');
    output.into_bytes()
}

#[test]
fn canonical_fixture() {
    let counters = validate(FIXTURE).unwrap();
    assert_eq!(counters.len(), 3);
    assert_eq!(counters["xp"], 70);
}

#[test]
fn empty_career() {
    assert!(validate(&save("")).unwrap().is_empty());
}

#[test]
fn file_content_changed() {
    let mut changed = FIXTURE.to_vec();
    let index = changed.iter().position(|&b| b == b'7').unwrap();
    changed[index] = b'8';
    assert_eq!(validate(&changed), Err(SaveError::Checksum));
}

#[test]
fn truncated_checksum() {
    assert_eq!(
        validate(&FIXTURE[..FIXTURE.len() - 3]),
        Err(SaveError::Checksum)
    );
}

#[test]
fn bad_counter_with_valid_checksum() {
    for row in [
        "c\tkills\t-1\n",
        "c\tkills\t1.0\n",
        "c\tbad name\t1\n",
        "c\tkills\t1000000000000000000\n",
        "c\tkills\t1\textra\n",
    ] {
        assert_eq!(validate(&save(row)), Err(SaveError::Counter));
    }
}

#[test]
fn duplicate_counter_with_valid_checksum() {
    assert_eq!(
        validate(&save("c\txp\t1\nc\txp\t2\n")),
        Err(SaveError::Duplicate)
    );
}

#[test]
fn counter_limits() {
    let rows = (0..256)
        .map(|i| format!("c\tkey{i}\t999999999999999999\n"))
        .collect::<String>();
    assert_eq!(validate(&save(&rows)).unwrap().len(), 256);
    assert_eq!(
        validate(&save(&(rows + "c\tother\t0\n"))),
        Err(SaveError::TooManyCounters)
    );
}

#[test]
fn higher_version_is_not_a_corrupt_v1() {
    assert_eq!(
        validate(b"RIXE-CAREER 2\nwhatever format\n"),
        Err(SaveError::NewerVersion(2))
    );
}

#[test]
fn bounded_input() {
    assert_eq!(
        validate(&vec![b'x'; MAX_BYTES + 1]),
        Err(SaveError::TooLarge)
    );
}

#[test]
fn invalid_encoding() {
    assert_eq!(validate(b"\xff"), Err(SaveError::Encoding));
}

#[test]
fn executable_verifies_without_editing_fixture() {
    let path =
        std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/career-v1.txt");
    let result = std::process::Command::new(env!("CARGO_BIN_EXE_rixe-career-check"))
        .arg(&path)
        .output()
        .unwrap();
    assert_eq!(result.status.code(), Some(0));
    assert_eq!(result.stdout, b"Valid v1 career save: 3 counters.\n");
    assert_eq!(std::fs::read(path).unwrap(), FIXTURE);
}
