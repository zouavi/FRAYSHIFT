# rixe-integrity

Small standalone Rust tool (edition 2024, Rust 1.100, no network, no telemetry). `manifest` and `verify` are read-only. `repair` writes only when you add `--apply`.

It **complements** `Tools/release/check_windows_zip.py`: that script checks archive *paths*; this tool hashes the *contents* of an extracted release or an installed game folder against a versioned manifest (spec 44.1), and can repair damaged files from a local known-good copy (spec 44.1, 66).

```
cargo build --release
rixe-integrity manifest DIR --version 1.0.0 -o manifest.json   # fails on private/dev-only files or symlinks
rixe-integrity verify DIR manifest.json --manifest-sha256 HEX  # exit 0 clean, 1 anomalies, 2 error
rixe-integrity repair DIR manifest.json --source SRC [--apply] # exit 0 no damaged file left, 1 damaged files remain, 2 error
```

- Reports missing, wrong-size, corrupted, unreadable, unknown and private files. Unknown files are listed, never removed.
- `Saved/` (player data) is ignored by `verify` and `repair`; add folders with `--local-dir NAME`.
- Private-file rules are the same as in `check_windows_zip.py`.
- Manifests are **not signed yet**: pin them with `--manifest-sha256`. The manifest is read once and the pinned hash is checked on those exact bytes.
- Dependencies (all MIT/Apache-2.0): `sha2`, `serde_json`, `rayon`; dev: `tempfile`.

## Repair

`SRC` is a separate folder on the same machine holding a known-good copy of the same version, for example an extracted official release. **There is no network code**: the tool never downloads anything.

Without `--apply`, `repair` is a dry run: it lists what would be replaced and how many bytes would be copied, after checking each source copy against the manifest, and writes nothing. With `--apply`, each damaged file is handled alone:

1. the source copy must match the manifest (size, then SHA-256);
2. it is written next to the target as `NAME.rixe-repair.tmp`, flushed to disk and checked again;
3. the damaged file is kept as a backup under `DIR/Saved/RepairBackups/repair-<unix time>/` (`--backup-dir` changes the root); a hard link is used when possible, so no extra disk space is spent;
4. the temporary file is renamed over the target in one step.

A file is therefore either the old one or the verified new one. If anything fails, the original is left as it was and the reason is reported. After a real repair, the install is verified again and the report shows what is left.

It never touches unknown files, player data folders or anything reached through a symbolic link, never overwrites a manifest entry that sits inside a player data folder, and never deletes anything, backups included (delete them yourself once you are satisfied). A source folder that contains the install folder, or the reverse, is refused.

To **update** to a newer version, run `repair` with the new version's manifest and the new version's folder as `--source`. Changed and new files are replaced or added, unchanged files are not rewritten, and files the new version no longer has stay in place and are listed as unknown. This is a file-level update from a local copy, not a download manager.

Not implemented: download from an official source, resumable or rate-limited downloads (spec 66.1), signed manifests, a free-disk-space check (the dry run reports the bytes to copy; the temporary copy needs as much free space as the largest file), moving unknown files to a quarantine folder, and running from the launcher.

## Verification status

Checked on Linux, Rust 1.97.1: `cargo test` (21 tests: the 8 existing and 13 for repair), `cargo clippy --all-targets -- -D warnings`, `cargo fmt --check`. Each safety rule (verification of the written copy, player data, symbolic links, backup, dry run) was broken on purpose in a throwaway copy and made at least one test fail. Manual runs on a 300 MB file (corrupt byte plus a deleted file: dry run, repair in about one second, backup kept, second run is a no-op, a wrong pinned hash is refused) and with the process killed with `kill -9` at 129 MB of a 1.5 GB copy (original intact, partial copy reported as an unknown file, rerun completes).

**Not run / not verified:** Windows, the target platform (renaming over a file that is open or read-only, antivirus locks, long paths, `\\?\` paths, NTFS hard links); a real installed or packaged build and a real release manifest; power loss or a full disk during a copy (only a killed process and a stale temporary file were exercised); file permissions other than the Unix mode bits; integration in the launcher.

Checks: `cargo test`, `cargo clippy --all-targets -- -D warnings`.
