#![cfg_attr(windows, windows_subsystem = "windows")]
#[cfg(windows)]
mod location;
#[cfg(windows)]
mod ui;
#[cfg(windows)]
fn main() {
    for arg in std::env::args().skip(1) {
        if let Some(expected) = arg.strip_prefix("--launcher-handoff=")
            && expected.parse::<u64>().ok() != Some(frayshift_launcher::client::launcher_sequence())
        {
            std::process::exit(2);
        }
    }
    if let Err(e) = ui::run() {
        eprintln!("{e}");
    }
}
#[cfg(not(windows))]
fn main() {
    eprintln!("FRAYSHIFT Launcher targets Windows.");
}
