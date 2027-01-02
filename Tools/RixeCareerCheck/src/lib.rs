#![forbid(unsafe_code)]

//! Read-only validator for the canonical v1 output of FRixeCareerSave::Serialize.

use sha2::{Digest, Sha256};
use std::collections::BTreeMap;

pub const MAX_BYTES: usize = 64 * 1024;
const MAX_COUNTERS: usize = 256;
const MAX_NAME: usize = 48;
const MAX_DIGITS: usize = 18;

#[derive(Debug, PartialEq, Eq)]
pub enum SaveError {
    TooLarge,
    Encoding,
    Header,
    NewerVersion(u32),
    Checksum,
    Counter,
    Duplicate,
    TooManyCounters,
}

/// Validate one snapshot. No disk access, writes, or backup selection.
pub fn validate(input: &[u8]) -> Result<BTreeMap<&str, u64>, SaveError> {
    if input.len() > MAX_BYTES {
        return Err(SaveError::TooLarge);
    }
    let text = std::str::from_utf8(input).map_err(|_| SaveError::Encoding)?;
    // Read the version independently of the v1 checksum/counter format.
    let version = text
        .lines()
        .next()
        .and_then(|line| line.strip_prefix("RIXE-CAREER "))
        .filter(|v| !v.is_empty() && v.bytes().all(|b| b.is_ascii_digit()))
        .and_then(|v| v.parse::<u32>().ok())
        .filter(|&v| v >= 1)
        .ok_or(SaveError::Header)?;
    if version > 1 {
        return Err(SaveError::NewerVersion(version));
    }
    let (body, hash) = text.rsplit_once("\nSHA256 ").ok_or(SaveError::Checksum)?;
    let hash = hash.strip_suffix('\n').ok_or(SaveError::Checksum)?;
    if hash.len() != 64 || !hash.bytes().all(|b| b.is_ascii_hexdigit()) {
        return Err(SaveError::Checksum);
    }
    // Include the newline before SHA256, exactly as the game's serializer does.
    let digest = Sha256::digest(&text.as_bytes()[..body.len() + 1]);
    const HEX: &[u8; 16] = b"0123456789abcdef";
    if !hash
        .as_bytes()
        .as_chunks::<2>()
        .0
        .iter()
        .zip(digest)
        .all(|(pair, byte)| {
            pair[0].to_ascii_lowercase() == HEX[usize::from(byte >> 4)]
                && pair[1].to_ascii_lowercase() == HEX[usize::from(byte & 0x0f)]
        })
    {
        return Err(SaveError::Checksum);
    }
    let mut lines = body.split('\n');
    if lines.next() != Some("RIXE-CAREER 1") {
        return Err(SaveError::Header);
    }
    let mut counters = BTreeMap::new();
    for row in lines {
        let mut fields = row.split('\t');
        if fields.next() != Some("c") {
            return Err(SaveError::Counter);
        }
        let name = fields.next().ok_or(SaveError::Counter)?;
        let value = fields.next().ok_or(SaveError::Counter)?;
        if fields.next().is_some()
            || !(1..=MAX_NAME).contains(&name.len())
            || !name
                .bytes()
                .all(|b| b.is_ascii_alphanumeric() || b"_.-".contains(&b))
            || !(1..=MAX_DIGITS).contains(&value.len())
            || !value.bytes().all(|b| b.is_ascii_digit())
        {
            return Err(SaveError::Counter);
        }
        let value = value.parse::<u64>().map_err(|_| SaveError::Counter)?;
        if counters.contains_key(name) {
            return Err(SaveError::Duplicate);
        }
        if counters.len() == MAX_COUNTERS {
            return Err(SaveError::TooManyCounters);
        }
        counters.insert(name, value);
    }
    Ok(counters)
}

/// Experimental compatibility diagnostic, never used by the strict CLI.
pub mod compatibility;

/// Experimental model of the main/backup choice, never used by the strict CLI.
pub mod recovery;
