//! FRAYSHIFT launcher core; never starts downloads or touches installs without explicit action.
pub mod client;
pub mod download;
pub mod install;
#[cfg(windows)]
pub mod platform;
pub mod release;
#[cfg(windows)]
pub mod winhttp;
