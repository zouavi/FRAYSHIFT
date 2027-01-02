# Windows ZIP preflight

For [#257](https://github.com/zouavi/FRAYSHIFT/issues/257), run this on the local candidate before uploading. Python 3.11+ is required. Replace the filename and digest with those of the approved candidate. To verify a transferred ZIP, use the SHA-256 from the trusted origin, not one computed from the copy under test.

```powershell
py -3.12 Tools/release/check_windows_zip.py FRAYSHIFT-candidate.zip --sha256 EXPECTED_64_HEX_DIGITS
```

A failed check returns exit code 1 and prints categories and counts without exposing member names; invalid arguments return 2. Only exit code 0 is a pass. Inspect the staging folder privately, rebuild the archive without private files, and rerun. The script does not extract files, change the artifact, or upload anything.

This is a digest and filename check, not a scan of file contents, a licence review, or evidence that the game starts. Review the staged payload for secrets and private data, and launch the Shipping build on a clean Windows system before reporting #257 done.

Portable regression suite: `python -m unittest discover -s Tools/release -p test_check_windows_zip.py -v`.

## Additional check for a Shipping candidate

```powershell
py -3.11 Tools/release/check_windows_zip.py FRAYSHIFT-candidate.zip --sha256 EXPECTED_64_HEX_DIGITS --require-shipping-layout
```

This option checks for a non-empty `fps.exe` launcher and `fps/Binaries/Win64/fps-Win64-Shipping.exe` in the same staged root (optionally under one wrapper directory). It refuses a Development game (`fps/Binaries/Win64/fps.exe`) left in the same folder, and a package without the Visual C++ runtime installer (`Engine/Extras/Redist/en-us/vc_redist.x64.exe`), which the launcher offers when the PC lacks the runtime. It also refuses a package without the third-party licence index (`licences/third-party/INDEX.txt`), or with the Direct3D debug layer (`d3d12SDKLayers.dll`), which Microsoft asks not to ship, or with the ARM64 Visual C++ installer (`vc_redist.arm64.exe`), which a Win64 game never uses. Do not use it for a Development ZIP. Matching filenames do not certify the build configuration; save the actual Shipping packaging log.

`Tools/release/make_release.ps1 -Config Shipping` builds such a candidate, zips it and starts the extracted copy with a new profile. It publishes nothing. It also compares the cooked content of the ZIP with the provenance manifest and stops unless the result is conclusive (`PACKAGE_PROVENANCE_CHECK.md`). For both configurations it runs `collect_third_party_licences.py`, which reads the linker file of the build and the DLLs, programs and fonts of the package, copies the licence text of each part from the Unreal installation, and stops on a part that `third_party_components.json` does not know. It does not detect source embedded in Unreal modules or paks (listed by hand), and it does not decide whether a part may be distributed. A Shipping game writes no log and ignores a map given on the command line: play the host and client match and its restart by hand through the menus, each game with its own `-UserDir`, so that the profile of the PC is not used.

## Game ZIP and separate Rust launcher package

The game ZIP must not contain the Rust launcher or Rust player tools. The
layout checker refuses known launcher/Integrity/BugReport/NetCheck `.exe`
names, case-insensitively, in both Development and Shipping game ZIPs;
all previous Shipping layout checks remain. This is a filename gate, not
proof that a renamed executable is not Rust or that the contents are safe.
The launcher and official x64 Microsoft installer are separate executable
files distributed together in a launcher ZIP; the game ZIP remains the
standalone fallback. The game archive's own Unreal prerequisites arrangement
is unchanged.

A separate read-only proof verifies that the installer member is byte-for-byte
the independently approved Microsoft copy. On Windows, use a trusted archive
SHA-256 and a local reference installer whose version is supported by the
checker (currently the pinned 14.50.35719.0 x64 runtime):

```powershell
py -3.12 Tools/release/verify_runtime_installer.py LAUNCHER.zip --sha256 EXPECTED_64_HEX_DIGITS --reference LOCAL_MICROSOFT_COPY
py -3.12 Tools/release/verify_runtime_installer.py GAME.zip --sha256 EXPECTED_64_HEX_DIGITS --reference LOCAL_MICROSOFT_COPY --kind game
```

The first command requires one unambiguous installer beside exactly one
launcher. The second requires the existing Shipping game layout and the
installer at its exact expected path. The reference is opened for reading
with write/delete sharing disabled; WinVerifyTrust verifies the embedded
signature using cached local certificate data, a Microsoft signer and
approved root, and the x64 product/version metadata. A valid signature on a
different version is not enough; the exact file pin and archive member digest
must both match. This does not execute, download, extract or install anything.
An absent, invalid or ambiguous result is `NOT PROVEN` (exit 1). Keep proof
output private, as it names the archive member and hashes. The tool does not
verify certificate revocation, rights to redistribute, complete licence or
private-data coverage, the launcher executable's authenticity, other game
programs, or startup. Production signing, exact final package verification,
actual install/update and clean-Windows tests remain separate gates.

Portable synthetic tests (no production artefacts or reference required):

```powershell
py -3.12 -B -m unittest discover -s Tools/release -p test_check_windows_zip.py -v
py -3.12 -B -m unittest discover -s Tools/release -p test_verify_runtime_installer.py -v
```

The native unsigned-file and file-lock fixture runs on Windows. The optional
real Microsoft reference tests run only when explicitly configured with
`FRAYSHIFT_REAL_VC_REDIST`; do not treat their absence, a synthetic success or
a previous release's proof as a new Shipping approval.

## Checkout consistency during packaging

`make_release.ps1` pins the exact clean HEAD and fetched `origin/main` at
entry. The output name uses that pinned commit, not a later HEAD. The
script repeats the HEAD, fetched-ref and cleanliness checks immediately
after the Unreal lock is acquired, after a successful package and before
writing the checksum. The existing final archive-digest comparison also
remains mandatory. A detected change fails the attempt and does not write
the checksum; discard that attempt rather than reusing its staged files.

The Unreal lock coordinates Unreal jobs, not Git or other writers. These
boundary checks do not prove a continuous filesystem snapshot or detect
all changes reverted between checks, ignored inputs, or mutations hidden
from Git. Use a dedicated checkout with no other writers for the entire
attempt, and never fetch or change refs in that checkout while building.
The script does not add a publication step or change the existing packaging,
licence, provenance, startup and network gates.

Windows regression (synthetic isolated Git repositories, a fake package
command, and the actual checksum function parsed from the script; no Unreal
or real release artefacts):

```powershell
py -3.12 -B -m unittest discover -s Tools/release -p test_release_checkout_guard.py -v
```

## Independent launcher-archive preflight

For an already assembled launcher ZIP, run the read-only verification and create a checksum only when both checks agree. Use the trusted SHA-256 recorded at assembly, the exact source checkout and the approved local Microsoft reference; the evidence directory must be new.

```powershell
py -3.12 Tools/release/gate_launcher_zip.py $zip --sha256 $sha --repo . --reference $reference --evidence-dir $evidence
```

This wrapper checks the launcher ZIP (not the game ZIP) with the two existing validators, pins both inputs under Windows read locks and requires exact successful JSON and terminal markers. Any warning, unknown output, stderr, changed input or nonzero exit refuses a new checksum. It retains the private proof logs before exclusive checksum creation; it does not overwrite existing proof or run a packaged executable. A pass is not approval for distribution, clean Windows, Microsoft revocation/rights, signed feed or actual launcher operation.

Synthetic regression: `py -3.12 -B -m unittest discover -s Tools/release -p test_gate_launcher_zip.py -v`.

Detached local-player artifacts are refused even outside `Saved/`: profile, friends, servers, career and match-history files and their known backups/temporary copies, player-data directory names, pseudonyms, named control profiles, player-selected loading-screen files, local moderation records, course records containing local identifiers, encrypted `.rixe` backups and generated statistics export names. The known managed `.tmp` and `.bak` variants are also refused. This is a conservative ZIP-path gate, not a content signature for arbitrary renamed files. `verify_release_contents.py` stops before reading any member when that path rule finds a local-player artifact; it reports only a reason and entry number. Do not copy real profile files into an evidence bundle.
