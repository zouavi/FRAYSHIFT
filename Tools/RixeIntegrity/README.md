# rixe-integrity

Small standalone Rust tool (edition 2024, Rust 1.100, no network, no telemetry). `manifest` and `verify` are read-only. `repair` writes only when you add `--apply`.

It **complements** `Tools/release/check_windows_zip.py`: that script checks archive *paths*; this tool hashes the *contents* of an extracted release or an installed game folder against a versioned manifest (spec 44.1), and can repair damaged files from a local known-good copy (spec 44.1, 66).

```
cargo build --release
rixe-integrity manifest DIR --version 1.0.0 -o manifest.json   # fails on private/dev-only files or symlinks
rixe-integrity verify DIR manifest.json --manifest-sha256 HEX  # exit 0 clean, 1 anomalies, 2 error
rixe-integrity repair DIR manifest.json --source SRC [--manifest-sha256 HEX --apply] # exit 0 no damaged file left, 1 damaged files remain, 2 error
```

- Reports missing, wrong-size, corrupted, unreadable, unknown and private files. Unknown files are listed, never removed.
- `Saved/` (player data) is ignored by `verify` and `repair`; add folders with `--local-dir NAME`.
- Private-file rules are the same as in `check_windows_zip.py`.
- Manifests are **not signed yet**: pin them with `--manifest-sha256`; `repair --apply` refuses to run without it. The hash must come from a source you trust, not from the same place as the files. The manifest is read once and the pinned hash is checked on those exact bytes.
- Dependencies (all MIT/Apache-2.0): `sha2`, `serde_json`, `rayon`; dev: `tempfile`.

## Repair

`SRC` is a separate folder on the same machine holding a known-good copy of the same version, for example an extracted official release. **There is no network code**: the tool never downloads anything.

Without `--apply`, `repair` is a dry run: it lists what would be replaced and how many bytes would be copied, after checking each source copy against the manifest, and writes nothing. Close the game before a real repair. With `--apply`, each damaged file is handled alone:

1. the source copy must match the manifest (size, then SHA-256);
2. it is written next to the target as `NAME.rixe-repair.tmp`: the disk space is reserved first, so a full disk is found before anything is copied; the copy is flushed to disk and checked again;
3. the damaged file is kept as a backup under `DIR/Saved/RepairBackups/repair-<unix time>/` (`--backup-dir` changes the root); a hard link is used when possible, so no extra disk space is spent. `repair-<unix time>.rollback.json` beside that folder lists the files kept, and is written before the file is replaced;
4. the temporary file is renamed over the target in one step.

A file is therefore either the old one or the verified new one. If anything fails, the original is left as it was and the reason is reported. After a real repair, the install is verified again and the report shows what is left.

**Going back:** the report prints the command that puts the replaced files back (a normal `repair` with the rollback manifest and the backup folder). It restores replaced files; it does not remove files that were missing before the repair. After an interrupted run nothing is printed, but the rollback manifest is there; run the repair again to finish it.

On Windows: a read-only file is repaired and loses that attribute; a file that another program holds without sharing is skipped, reported and left intact; a program that is running keeps the old file until it is restarted. A second repair started at the same time is refused (`repair.lock` in the backup folder, released when the run ends, even if it is killed).

It never touches unknown files, player data folders or anything reached through a symbolic link, never overwrites a manifest entry that sits inside a player data folder, and never deletes anything, backups included (delete them yourself once you are satisfied). A source folder that contains the install folder, or the reverse, is refused.

To **update** to a newer version, run `repair` with the new version's manifest and the new version's folder as `--source`. Changed and new files are replaced or added, unchanged files are not rewritten, and files the new version no longer has stay in place and are listed as unknown. This is a file-level update from a local copy, not a download manager.

Not implemented: download from an official source, resumable or rate-limited downloads (spec 66.1), signed manifests, moving unknown files to a quarantine folder, a check at start-up, and running from the launcher. See [the design note](../../docs/REPAIR_AND_CONNECTION_TOOLS.md).

## Verification status

Checked on Windows 10 (Rust 1.100.1, NTFS, 25 December 2026): `cargo test` (32 unit tests and 3 command-line tests), `cargo clippy --all-targets -- -D warnings`, `cargo fmt --check`. The tests cover missing, corrupted, resized, read-only, held and refused files, a running program, a junction, long paths, a full disk (a source larger than the free space), a second repair at the same time, rollback, and player data. Three more tests are for Unix only and did not run there.

Run on a full copy of a real package (48 files, 1.1 GB): a changed byte in a 329 MB container, a truncated and a deleted file; dry run writes nothing; a wrong pinned hash is refused; the process was killed during the copy (original intact) and the next run completed; second run does nothing; the printed rollback restored the damaged version exactly; player file and unknown file untouched.

The first version was checked on Linux (Rust 1.97.1), where each safety rule was broken on purpose in a throwaway copy and made at least one test fail. This was not repeated for the rules added later.

**Not run / not verified:** power loss during a copy; a disk that fills up during a repair; antivirus locks; an install under `Program Files` or on another file system than NTFS; starting the game after a repair (the files are compared by hash only); an official release manifest; any other PC. The required CI check does not run these tests.

Checks: `cargo test`, `cargo clippy --all-targets -- -D warnings`.
