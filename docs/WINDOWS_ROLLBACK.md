# Windows rollback procedure (private test, 29 December 2026)

**Purpose:** restore a previously validated version and its pre-update profile, without overwriting the user's working game or interpreting a newer save format with an older executable. This is a one-PC operator rehearsal, not proof of downgrade compatibility, release approval or a live update service.

## Procedure

1. Close the game and check that no game process is running. Keep both original archives, their exact release identity and trusted SHA-256 files. Run `python Tools/release/check_windows_zip.py ARCHIVE.zip --sha256 EXPECTED_HEX --require-shipping-layout` on each. Stop on any failure; do not strip files from a signed/checksummed archive merely to obtain a pass.
2. Extract each approved ZIP into its own new version directory, never over the previous installation. Record a relative-path/SHA-256 inventory of both extracted payloads. Do not copy any real player data into the game directory.
3. Keep the existing profile untouched. For a rehearsal use a fresh, synthetic profile. Start the previous executable with an explicit `-UserDir` pointing to that directory, check it stays alive and close it. Back up the entire profile; verify the copy by hashes. A real user's profile should be backed up only with their authorization; do not send or publish its contents.
4. Copy the backup to a separate profile directory, start the candidate with its own executable and the copied `-UserDir`. Preserve that post-update profile independently. If the candidate is not usable, close it; do not delete or overwrite its data.
5. Roll back by opening the previous version directory again with a new copy of the pre-update profile snapshot. Compare the restored profile against the backup *before* launching. Never substitute a newer-format profile for the older snapshot without a separate compatibility test. Confirm the old executable stays running; check the original ZIPs, payloads and backup still match their recorded hashes.
6. Report separately the rollback startup and snapshot integrity, whether actual progress was restored, and any unsaved progress in the new version. Do not release an archive or apply a downgrade to real user data based on this rehearsal alone.

## Actual result on the development PC

- Old private Shipping `8987d09`, ZIP SHA-256 `0f6f8f293617f01735ca96b9aa1339781a1b6e2b3d48f1d055071561e7fb21c1` (84 files); candidate private Shipping `f10f6a4`, SHA-256 `7e60055c226caa2de96a7fd6a79b613d20f1571199c10749a96ad685ec8a2a57` (93 files). Current ZIP preflight and hash checks passed for both. Separate extracted directories, no live installation touched.
- Three actual executable starts (old → candidate → old), alive at 75 seconds each. One synthetic old profile with eight generated settings/profile files was copied before candidate launch; the backup matched its eight hashes after candidate and rollback. Restored copy matched before old launch; both ZIP hashes and all 177 extracted file hashes remained unchanged afterward. Candidate profile copy was preserved. No real profile read or changed. No match/XP or direct opening of candidate-modified saves in the old version tested.
- The older public `b21a603` test.10 ZIP matched its known SHA-256 but the current, stricter layout preflight rejected the additional ARM64 Visual C++ installer. The public ZIP was neither edited nor launched for this rehearsal. This blocks using that exact archive under the new procedure; it does not demonstrate a malicious or broken installer. The public site still links the already published test.10; no replacement ZIP was published. Review with the owner before any future public package change.

Evidence: local logs and hash inventories, kept private; SUIVI §272. No claim for the current Development version or any future Shipping.
