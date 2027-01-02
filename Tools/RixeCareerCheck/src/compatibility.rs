//! Experimental read-only compatibility diagnostic. It does NOT replace the game reader or the strict validator.
use crate::{MAX_BYTES, SaveError, validate};
use sha2::{Digest, Sha256};
use std::collections::{BTreeMap, BTreeSet};

#[derive(Debug, PartialEq, Eq)]
pub enum Compatibility {
    Canonical(usize),
    LegacyReadable(usize),
    FuturePreserve(u32),
    Rejected(SaveError),
}

/// The detailed read-only observation. Accepted counters are owned because
/// compatibility normalization may have decoded an older file format.
#[derive(Debug, PartialEq, Eq)]
pub enum SnapshotDetails {
    Canonical(BTreeMap<String, u64>),
    LegacyReadable(BTreeMap<String, u64>),
    FuturePreserve(u32),
    Rejected(SaveError),
}

fn decode(input: &[u8]) -> Result<String, SaveError> {
    if let Some((bytes, little_endian)) = input
        .strip_prefix(&[0xff, 0xfe])
        .map(|b| (b, true))
        .or_else(|| input.strip_prefix(&[0xfe, 0xff]).map(|b| (b, false)))
    {
        if !bytes.len().is_multiple_of(2) {
            return Err(SaveError::Encoding);
        }
        let values: Vec<u16> = bytes
            .as_chunks::<2>()
            .0
            .iter()
            .map(|p| {
                if little_endian {
                    u16::from_le_bytes([p[0], p[1]])
                } else {
                    u16::from_be_bytes([p[0], p[1]])
                }
            })
            .collect();
        // Never silently substitute for malformed code units. UTF16BE, like
        // UTF16LE, was accepted in the native corpus; invalid lengths were not.
        return String::from_utf16(&values).map_err(|_| SaveError::Encoding);
    }
    let input = input.strip_prefix(&[0xef, 0xbb, 0xbf]).unwrap_or(input);
    std::str::from_utf8(input)
        .map(str::to_owned)
        .map_err(|_| SaveError::Encoding)
}

// The native Windows corpus accepted NBSP as well as the ASCII whitespace
// already handled by this diagnostic. Do not silently add other Unicode
// whitespace classes that have not been compared under Unreal.
fn known_trim(c: char) -> bool {
    c.is_ascii_whitespace() || c == '\u{a0}'
}

fn version(header: &str, oversized_probe: bool) -> Option<u32> {
    const PREFIX: &str = "RIXE-CAREER ";
    if !header.get(..PREFIX.len())?.eq_ignore_ascii_case(PREFIX) {
        return None;
    }
    let rest = &header[PREFIX.len()..];
    // The full Parse() rejects a trailing space in the version; the separate
    // oversize header probe uses TrimEnd(). Do not conflate these paths.
    let number = if oversized_probe {
        rest.trim_end_matches(known_trim)
    } else {
        rest
    };
    let number = number.strip_prefix('+').unwrap_or(number);
    // FString::IsNumeric/Atoi accepted positive plus and decimal forms. Use
    // the integer part and cap at the signed 32-bit maximum actually observed
    // for the two overflow fixtures on this engine/Windows. No wrapping, floats
    // or exponent parsing, and no widening of counter syntax.
    const MAX_NATIVE_VERSION: u32 = i32::MAX as u32;
    let mut value = 0_u32;
    let mut after_dot = false;
    let mut any_digit = false;
    for byte in number.bytes() {
        match byte {
            b'0'..=b'9' => {
                any_digit = true;
                if !after_dot {
                    value = value
                        .saturating_mul(10)
                        .saturating_add(u32::from(byte - b'0'))
                        .min(MAX_NATIVE_VERSION);
                }
            }
            b'.' if !after_dot => after_dot = true,
            _ => return None,
        }
    }
    (any_digit && value >= 1).then_some(value)
}

fn digest(text: &str) -> String {
    use std::fmt::Write;
    let mut out = String::with_capacity(64);
    for b in Sha256::digest(text.as_bytes()) {
        write!(&mut out, "{b:02x}").expect("String write");
    }
    out
}

/// The caller provides a bounded snapshot (at most MAX_BYTES + 1 read from disk).
/// Never writes, migrates, chooses a backup or declares that a file may be overwritten.
/// Only the known v1 variants are recognized. An unknown representation is rejected conservatively.
pub fn inspect(input: &[u8]) -> SnapshotDetails {
    if input.len() > MAX_BYTES {
        // Match the native reader's bounded 64-byte future-header probe, never validate an oversized v1.
        let head = &input[..64];
        if let Ok(text) = decode(head)
            && let Some((line, _)) = text.split_once('\n')
            && let Some(v) = version(line, true)
            && v > 1
        {
            return SnapshotDetails::FuturePreserve(v);
        }
        return SnapshotDetails::Rejected(SaveError::TooLarge);
    }
    let text = match decode(input) {
        Ok(text) => text,
        Err(e) => return SnapshotDetails::Rejected(e),
    };
    let Some((body, hash)) = text.rsplit_once("\nSHA256 ") else {
        return SnapshotDetails::Rejected(SaveError::Checksum);
    };
    // ParseIntoArrayLines treats CR, LF and CRLF as delimiters. Require the
    // actual first row to be a header, as C++ also checks StartsWith before
    // splitting; only subsequent empty rows are culled.
    let mut rows = body.split(['\r', '\n']);
    let Some(v) = rows.next().and_then(|line| version(line, false)) else {
        return SnapshotDetails::Rejected(SaveError::Header);
    };
    if v > 1 {
        return SnapshotDetails::FuturePreserve(v);
    }
    // Validate the ORIGINAL decoded body before normalizing anything. Never recompute and accept corrupt input.
    let mut original = body.to_owned();
    original.push('\n');
    let hash = hash.trim_matches(known_trim);
    if hash.len() != 64 || !hash.eq_ignore_ascii_case(&digest(&original)) {
        return SnapshotDetails::Rejected(SaveError::Checksum);
    }
    let mut canonical = String::from("RIXE-CAREER 1\n");
    for row in rows.filter(|row| !row.is_empty()) {
        // FString row-marker equality admitted uppercase C. Keep the actual
        // counter key and value bytes intact; names must still be valid ASCII
        // and case-insensitive duplicates must be rejected.
        if let Some((marker, fields)) = row.split_once('\t')
            && marker.eq_ignore_ascii_case("c")
        {
            canonical.push_str("c\t");
            canonical.push_str(fields);
        } else {
            canonical.push_str(row);
        }
        canonical.push('\n');
    }
    let normalized_hash = digest(&canonical);
    canonical.push_str("SHA256 ");
    canonical.push_str(&normalized_hash);
    canonical.push('\n');
    let counters = match validate(canonical.as_bytes()) {
        Ok(value) => value,
        Err(e) => return SnapshotDetails::Rejected(e),
    };
    // The native case_duplicate fixture was rejected. Keep original key spelling
    // for accepted values but refuse duplicates ignoring ASCII case.
    let mut names = BTreeSet::new();
    if counters
        .keys()
        .any(|name| !names.insert(name.to_ascii_lowercase()))
    {
        return SnapshotDetails::Rejected(SaveError::Duplicate);
    }
    let owned = counters
        .into_iter()
        .map(|(name, value)| (name.to_owned(), value))
        .collect();
    match validate(input) {
        Ok(_) => SnapshotDetails::Canonical(owned),
        Err(_) => SnapshotDetails::LegacyReadable(owned),
    }
}

/// Preserve the original count-only API for callers that do not need values.
pub fn classify(input: &[u8]) -> Compatibility {
    match inspect(input) {
        SnapshotDetails::Canonical(counters) => Compatibility::Canonical(counters.len()),
        SnapshotDetails::LegacyReadable(counters) => Compatibility::LegacyReadable(counters.len()),
        SnapshotDetails::FuturePreserve(version) => Compatibility::FuturePreserve(version),
        SnapshotDetails::Rejected(error) => Compatibility::Rejected(error),
    }
}
