//! Read-only model of the choice `FRixeCareerSave::Load(Dir, false)` makes between the main career file and its backup.
//!
//! Experimental and diagnostic only: it never touches the disk, and it does not cover what
//! the game does when it may write (setting a damaged file aside, restoring the main file).
use crate::compatibility::{SnapshotDetails, inspect};
use std::collections::BTreeMap;

#[derive(Debug, PartialEq, Eq)]
pub enum LoadDecision {
    NewCareer,
    Loaded(BTreeMap<String, u64>),
    RecoveredFromBackup(BTreeMap<String, u64>),
    DamagedStartedEmpty,
    /// A newer game wrote one of the files: neither may be overwritten.
    NewerVersionReadOnly(u32),
}

impl LoadDecision {
    /// The value of the matching `FRixeCareerSave::ELoadResult`.
    pub fn native_code(&self) -> u8 {
        match self {
            Self::NewCareer => 0,
            Self::Loaded(_) => 1,
            Self::RecoveredFromBackup(_) => 2,
            Self::DamagedStartedEmpty => 3,
            Self::NewerVersionReadOnly(_) => 4,
        }
    }

    /// The counters the player would start with, if a file was accepted.
    pub fn counters(&self) -> Option<&BTreeMap<String, u64>> {
        match self {
            Self::Loaded(counters) | Self::RecoveredFromBackup(counters) => Some(counters),
            _ => None,
        }
    }
}

/// `None` means that the file does not exist. A file that exists but could not be read
/// must be reported by the caller as an error, never passed as `None`.
/// As for `inspect`, a caller may stop reading at `MAX_BYTES + 1` bytes.
pub fn decide(main: Option<&[u8]>, backup: Option<&[u8]>) -> LoadDecision {
    // The backup is only looked at when the main file is missing or damaged:
    // a future backup does not block a valid main file.
    match main.map(inspect) {
        Some(SnapshotDetails::Canonical(counters) | SnapshotDetails::LegacyReadable(counters)) => {
            return LoadDecision::Loaded(counters);
        }
        Some(SnapshotDetails::FuturePreserve(version)) => {
            return LoadDecision::NewerVersionReadOnly(version);
        }
        Some(SnapshotDetails::Rejected(_)) | None => {}
    }
    match backup.map(inspect) {
        Some(SnapshotDetails::Canonical(counters) | SnapshotDetails::LegacyReadable(counters)) => {
            LoadDecision::RecoveredFromBackup(counters)
        }
        Some(SnapshotDetails::FuturePreserve(version)) => {
            LoadDecision::NewerVersionReadOnly(version)
        }
        Some(SnapshotDetails::Rejected(_)) => LoadDecision::DamagedStartedEmpty,
        None if main.is_some() => LoadDecision::DamagedStartedEmpty,
        None => LoadDecision::NewCareer,
    }
}
