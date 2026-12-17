# rixe-integrity

Small standalone Rust tool (edition 2024, Rust 1.100, no network, no telemetry). Read-only.

It **complements** `Tools/release/check_windows_zip.py`: that script checks archive *paths*; this tool hashes the *contents* of an extracted release or an installed game folder against a versioned manifest (spec 44.1, diagnostic mode; it never repairs or deletes).

```
cargo build --release
rixe-integrity manifest DIR --version 1.0.0 -o manifest.json   # fails on private/dev-only files or symlinks
rixe-integrity verify DIR manifest.json --manifest-sha256 HEX  # exit 0 clean, 1 anomalies, 2 error
```

- Reports missing, wrong-size, corrupted, unreadable, unknown and private files. Unknown files are listed, never removed.
- `Saved/` (player data) is ignored by `verify`; add folders with `--local-dir NAME`.
- Private-file rules are the same as in `check_windows_zip.py`.
- Manifests are **not signed yet**: pin them with `--manifest-sha256`. Signing, repair and updates (spec 44.1, 66) are not implemented.
- Dependencies (all MIT/Apache-2.0): `sha2`, `serde_json`, `rayon`; dev: `tempfile`.

Checks: `cargo test`, `cargo clippy --all-targets -- -D warnings`.
