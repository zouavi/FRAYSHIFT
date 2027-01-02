# rixe-integrity

Small standalone Rust tool (edition 2024, Rust 1.100, no network, no telemetry). `manifest` and `verify` are read-only. `repair` writes in an install only when you add `--apply`. `diff` and `expand` write only in a new folder that you name.

It **complements** `Tools/release/check_windows_zip.py`: that script checks archive *paths*; this tool hashes the *contents* of an extracted release or an installed game folder against a versioned manifest (spec 44.1), can do the same check inside a release ZIP without extracting it, can repair damaged files from a local known-good copy (spec 44.1, 66), and can make and rebuild small update patches (spec 66).

```
cargo build --release
rixe-integrity manifest DIR --version 1.0.0 -o manifest.json   # fails on private/dev-only files or symlinks
rixe-integrity verify DIR manifest.json --manifest-sha256 HEX  # exit 0 clean, 1 anomalies, 2 error
rixe-integrity repair DIR manifest.json --source SRC [--manifest-sha256 HEX --apply] # exit 0 no damaged file left, 1 damaged files remain, 2 error
rixe-integrity verify-zip RELEASE.zip manifest.json [--manifest-sha256 HEX]  # exit 0 clean, 1 anomalies, 2 error
rixe-integrity diff OLD NEW PATCH --version 1.0.1               # exit 0 written, 2 error
rixe-integrity expand DIR PATCH STAGING --manifest-sha256 HEX    # exit 0 rebuilt, 1 a full copy is needed, 2 error
```

- Reports missing, wrong-size, corrupted, unreadable, unknown and private files. Unknown files are listed, never removed.
- `Saved/` (player data) is ignored by `verify` and `repair`; add folders with `--local-dir NAME`.
- Private-path rules include known detached player saves, backups and exports, plus the explicitly excluded private-preview media, in line with `check_windows_zip.py`. Manifest creation and parsing also reject the known excluded media digest even under a different name. This is not a general content-privacy or licence clearance check; the release contents verifier is still required.
- Manifests are **not signed yet**: pin them with `--manifest-sha256`; `repair --apply` refuses to run without it. The hash must come from a source you trust, not from the same place as the files. The manifest is read once and the pinned hash is checked on those exact bytes.
- Dependencies: `sha2`, `serde_json` and `rayon` (MIT or Apache-2.0), `zstd` and `zstd-safe` (BSD-3-Clause), `zstd-sys` (BSD-3-Clause AND BSD-2-Clause, including libzstd), and `zip` (MIT, with `flate2` and `zlib-rs`, the latter under the Zlib licence); dev: `tempfile`. The tool is not distributed. Before it is, its notices must be collected.

## Repair

`SRC` is a separate folder on the same machine holding a known-good copy of the same version, for example an extracted official release. **There is no network code**: the tool never downloads anything.

Without `--apply`, `repair` is a dry run: it lists what would be replaced and how many bytes would be copied, after checking each source copy against the manifest, and writes nothing. Close the game before a real repair. With `--apply`, each damaged file is handled alone:

1. the source copy must match the manifest (size, then SHA-256);
2. it is written next to the target as `NAME.rixe-repair.tmp`: the disk space is reserved first, so a full disk is found before anything is copied; the copy is flushed to disk and checked again;
3. the damaged file is kept as a backup under `DIR/Saved/RepairBackups/repair-<unix time>/` (`--backup-dir` changes the root); a hard link is used when possible, so no extra disk space is spent. `repair-<unix time>.rollback.json` beside that folder lists the files kept, and is written before the file is replaced;
4. the temporary file is renamed over the target in one step.

A file is therefore either the old one or the verified new one. If anything fails, the original is left as it was and the reason is reported. After a real repair, the install is verified again and the report shows what is left.

**Going back:** the report prints the command that puts the replaced files back (a normal `repair` with the rollback manifest and the backup folder). It restores replaced files; it does not remove files that were missing before the repair. After an interrupted run nothing is printed, but the rollback manifest is there; run the repair again to finish it.

On Windows: a read-only file is repaired and loses that attribute; a file that another program holds without sharing is skipped, reported and left intact; a program that is running keeps the old file until it is restarted. A second repair started at the same time is refused (`Saved/RepairBackups/repair.lock` in the installation itself, independent of `--backup-dir`, released when the run ends, even if it is killed). Use this updated tool for every concurrent process; an older tool with a custom backup folder does not share the per-install lock.

It never touches unknown files, player data folders or anything reached through a symbolic link, never overwrites a manifest entry that sits inside a player data folder, and never deletes anything, backups included (delete them yourself once you are satisfied). A source folder that contains the install folder, or the reverse, is refused.

To **update** to a newer version, run `repair` with the new version's manifest and the new version's folder as `--source`. Changed and new files are replaced or added, unchanged files are not rewritten, and files the new version no longer has stay in place and are listed as unknown. This is a file-level update from a local copy, not a download manager.

## Update patches

`diff` compares two extracted releases and writes a new folder with the manifest of the new version and, for each changed file, a zstd frame that uses the old file as its reference. `expand` reads that folder and the player's install, and rebuilds the changed files in a separate staging folder. The install is only read. Each rebuilt file must match the size and SHA-256 of the pinned manifest, otherwise it is removed and reported. `expand` then prints the `repair --apply` command that installs the staging folder, with its usual backup and rollback.

A patch works only from the exact old version. A damaged or modified old file is reported and needs a full copy. Files that the new version dropped stay in place, as for any update.

Measured on 26 December 2026 with real private Shipping packages (i5-4670K, files in the disk cache, one run each; sizes in MB of 1,000,000 bytes):

| Update | Changed files | Patch folder | Release ZIP | `diff` | `expand` | `repair --apply` |
|---|---|---|---|---|---|---|
| `9bd404c` to `721ac62` (code only) | 1 of 85 | 6.8 MB | 447.3 MB | 12.3 s | 3.2 s | 10.6 s |
| `b42195e` to `9bd404c` (code and content) | 64 of 85 | 77.2 MB | not compared | 16.5 s | 4.0 s | 23.5 s |

The saving comes from the reference, not from compression alone: in an earlier test with the same method, the changed program of the first update took 51.6 MB when compressed by itself.

After both updates, every file of the new package was identical to the original package (`diff -r`). In the second one, 18.2 MB is the VC++ x64 installer and 11.5 MB the ARM64 one, which later packages do not contain.

On 29 December 2026, the current Windows Rust executable (offline locked release build, 1.100.1) updated a separate copy of private Shipping `8987d09` to `f10f6a4`. 77 unchanged files, 16 reconstructed, patch folder 74,031,547 bytes versus the 586,768,446-byte target ZIP (87.4% smaller); one run: diff 29.28 s, expand 5.32 s, repair 27.36 s, verify 1.94 s. Expand left the old copy unchanged; repair and pinned verification returned exit 0. Independent SHA-256 comparison matched all 93 target payload files, with no unknown or private file; a synthetic Saved marker and both original directories (84 + 93 files) remained intact. The updated Windows Shipping process stayed alive for 75 seconds with a separate fresh synthetic profile, and all 93 payload hashes still matched after exit. This is a startup smoke test, not a played match, download, signed-manifest test, or validation of current live-player saves.

The same day, `f10f6a4` to `765e261` with the same method: 91 unchanged files, 2 rebuilt, patch folder 14,451,258 bytes versus a 586,770,753-byte ZIP; one run: diff 23.56 s, expand 4.56 s, repair 9.67 s, verify 1.65 s; the game stayed alive for 75 seconds.

This does not make checking faster than the scripts the project already has for a folder: `verify` takes 1.6 s on the 85 files, and a plain Python SHA-256 loop takes 1.6 s too (probably because this processor has no SHA instructions and one 328 MB file cannot be split). `verify-zip` takes 2.1 s where Python's `zipfile` with `hashlib` takes 3.8 s (three runs each).

Not implemented: download from an official source, resumable or rate-limited downloads (spec 66.1), signed manifests, moving unknown files to a quarantine folder, a check at start-up, and running from the launcher. See [the design note](../../docs/REPAIR_AND_CONNECTION_TOOLS.md).

## Verification status

Checked on Windows 10 (Rust 1.100.1, NTFS, 26 December 2026): `cargo test` (46 unit tests and 6 command-line tests, run again on 29 December 2026), `cargo clippy --all-targets -- -D warnings`, `cargo fmt --check`. The tests cover missing, corrupted, resized, read-only, held and refused files, a running program, a junction, long paths, a full disk (a source larger than the free space), a second repair at the same time, rollback, player data, and a repair killed after each number of replaced files, then run again. Three more tests are for Unix only and did not run there.

Run on a full copy of a real package (48 files, 1.1 GB): a changed byte in a 329 MB container, a truncated and a deleted file; dry run writes nothing; a wrong pinned hash is refused; the process was killed during the copy (original intact) and the next run completed; second run does nothing; the printed rollback restored the damaged version exactly; player file and unknown file untouched.

The first version was checked on Linux (Rust 1.97.1), where each safety rule was broken on purpose in a throwaway copy and made at least one test fail. This was not repeated for the rules added later.

**Not run / not verified:** a patch on a slow or cold disk; playing a full match after a patch; a patch between two published releases; power loss during a copy; a disk that fills up during a repair; antivirus locks; an install under `Program Files` or on another file system than NTFS; starting the game after repairing a deliberately damaged install (the earlier damage test compared files by hash only); an official release manifest; any other PC. The required CI check does not run these tests.

Checks: `cargo test`, `cargo clippy --all-targets -- -D warnings`.
