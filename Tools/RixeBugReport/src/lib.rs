//! rixe-bugreport: prepares a LOCAL bug report (spec 69). No network code, no telemetry.
//! The tool only writes files on the player's PC; the player decides what to send.

pub mod cli;
pub mod queue;
pub mod redact;
pub mod report;

/// Status shown for every report: nothing is ever sent by this tool.
pub const STATUS: &str = "prepared locally, not sent";

/// Error with the exit code it maps to: `Usage` is 2, `Failure` is 1.
#[derive(Debug, PartialEq, Eq)]
pub enum Error {
    Usage(String),
    Failure(String),
}

impl From<std::io::Error> for Error {
    fn from(error: std::io::Error) -> Self {
        Error::Failure(error.to_string())
    }
}

pub type Result<T> = std::result::Result<T, Error>;
