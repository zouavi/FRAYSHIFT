//! Read-only smoke probe; does not download the game or configure a trust key.
#[cfg(windows)]
fn main() {
    use frayshift_launcher::{download::Transport, winhttp::WinHttp};
    match WinHttp.get(
        "https://github.com/zouavi/FRAYSHIFT/releases/latest/download/FRAYSHIFT-release.json",
        0,
    ) {
        Ok(r) => println!("official feed HTTP {}", r.status),
        Err(e) => {
            eprintln!("HTTPS probe: {e}");
            std::process::exit(1)
        }
    }
}
#[cfg(not(windows))]
fn main() {}
