# FRAYSHIFT native launcher (Rust)

Private source candidate for Windows x64, designed to remain lightweight and to close when the game starts. No browser runtime, resident service, telemetry, admin/elevation requirement or new paid hosting. The normal distribution route is a signed official GitHub release; a manually downloaded ZIP remains the emergency alternative. **No production signing key, signed release feed, or public launcher/game binary has been configured or published.** Builds without a compiled public key fail closed and keep installation/update/play disabled. The owner must first establish and retain the release signing key offline and approve the release source. Never commit a private key or use the deterministic test keys outside fixtures.

## Available implementation

- Native Win32 window: clear context-sensitive primary Install/Play button, install/ready/setup/busy status, progress and pause, dedicated update and maintenance actions, official ZIP fallback, dark interface and automatic French/English language selection. Native folder picker lets players choose a local install drive; the path is saved separately, with explicit confirmation if moving away from a previously detected installation. `FRAYSHIFT_INSTALL_ROOT` remains an optional override, otherwise `%LOCALAPPDATA%/FRAYSHIFT-Launcher`. Choosing another directory never automatically moves existing saves.
- `release.rs` verifies a detached Ed25519 signature over the **exact** descriptor bytes using the independently compiled public key. Version/sequence rollback and path/URL injection are checked. Descriptor data and payloads are bounded. The signature and digest must both verify.
- `download.rs` streams, resumes signed assets with exact HTTP Range checks, enforces size/SHA-256 and refuses linked temporary files. TLS is Windows WinHTTP with certificate validation, restricted GitHub release URLs and HTTPS redirects to the official asset hosts only. No cookie/credential forwarding. Automatic update on startup for an existing installation with a configured trusted key.
- `install.rs` reuses `RixeIntegrity` for ZIP/manifests, versioned staging, verified activation, recovery of the previous version and repair. Only a complete, verified payload becomes active; previous versions and separate player profiles remain untouched. Existing game processes are never terminated. A signed optional differential package rebuilds the exact target in a fresh staging directory, with per-changed-file memory cap; the full ZIP is the fallback.
- Free disk space is checked before a game archive, differential package, repair archive or launcher update is requested. The need counts the bytes still to download plus the version written beside the current one. If the differential package does not fit either, its smaller need is the one shown. An unknown amount of free space does not block, and later write errors are still handled.
- Optional launcher self-update uses a separately signed executable asset, with its own monotonically increasing sequence, stages and verifies it by hash, then starts the newer launcher side-by-side and closes the old launcher. It does not replace a running executable or install a background service. An incorrect new executable sequence aborts handoff. The installed game and launcher update candidates are separate.

## Release protocol (owner configuration pending)

The official GitHub release tag must match the game manifest version. Publish `FRAYSHIFT-release.json` and a detached binary `FRAYSHIFT-release.sig` (64 bytes, Ed25519), the exact full game ZIP and integrity manifest, and optionally the launcher executable and per-base differential ZIPs. Sign the JSON byte-for-byte; never reformat it after signing. Example structure (hashes/sizes shown are placeholders, not real release metadata):

```json
{"format":1,"sequence":2,"version":"v1.0.1","archive":{"name":"FRAYSHIFT-win64.zip","bytes":100,"sha256":"<64 lowercase hex characters>"},"manifest":{"name":"manifest.json","bytes":100,"sha256":"<64 lowercase hex characters>"},"launcher":{"sequence":1,"asset":{"name":"FRAYSHIFT-launcher.exe","bytes":100,"sha256":"<64 lowercase hex characters>"}},"patches":[{"from_sequence":1,"from_archive_sha256":"<64 lowercase hex characters>","asset":{"name":"patch.zip","bytes":10,"sha256":"<64 lowercase hex characters>"}}]}
```

The optional patch list is omitted for release sequence 1; each patch base sequence must be positive and strictly older. A patch ZIP includes the exact new `manifest.json` and `files/<relative game file>.zst` produced by `rixe-integrity diff`; the archive SHA-256 binds every frame. Limit to eight base versions; patch must be smaller than full ZIP. Old/new changed files larger than 512 MiB require the full ZIP path (the existing differential decoder holds dictionary data during reconstruction). This limit is not an idle memory guarantee. Initial installation and rescue always use the full signed ZIP.

Build with `cargo build --release --locked` after setting `FRAYSHIFT_RELEASE_PUBLIC_KEY_HEX` to the independently established 64-hex-character **public** key and `FRAYSHIFT_LAUNCHER_SEQUENCE` to the positive launcher build sequence. Do not fetch a trust key from the release itself. No production key is in this repo. A production signing workflow, trusted distribution notices, key rotation/recovery process, disk retention policy, and public release validation still need approval/test before shipping.

## Validation and limits

Offline signing helper: `cargo run --locked --example sign_descriptor -- FRAYSHIFT-release.json <owner-key-file-outside-repo> FRAYSHIFT-release.sig` signs only a valid descriptor and refuses to overwrite an existing signature. The key must be owner-controlled; use a throwaway fixture only during tests.

`cargo fmt --check`, `cargo clippy --locked --all-targets -- -D warnings`, `cargo test --locked --all-targets`. Tests use synthetic ZIPs, transient folders, deterministic throwaway signing keys and mock HTTP responses: no player's live saves are opened. Actual WinHTTP read-only probe (`cargo run --example probe`) reached GitHub but found the expected absent production descriptor (HTTP 404). Native Windows window opens/closes without a resident process; revamped UI and native folder picker opened, canceled, and closed successfully on the development PC without creating any install or settings directory. a private benchmark build with a test public key was 1,202,688 bytes (1.20 MB) and 11,243,520 bytes (11.24 MB) working set at idle on the development PC. Actual production release/update, interrupted power-loss, slow/rate-limited network, other PCs, and game play from the launcher have not been verified. A complete Unreal build was deliberately postponed; no game package is produced by launcher tests.

Source dependencies are pinned in `Cargo.lock`. An OSV query on 30 December 2026 checked 93 exact registry packages with no returned advisories; this is a point-in-time check, not a security guarantee. Existing integrity tooling remains the sole source of manifest, patch and targeted repair primitives. Ed25519 verification uses `ed25519-dalek`/`curve25519-dalek`; the native Windows API bindings are `windows-sys`. Before distributing a binary, collect the exact dependency license notices, check the exact build, signed descriptor and publication permissions, as required by the existing release audit. No change to FRAYSHIFT's commercial clearance.

### 30 December: operation lifetime, idle and staging cleanup (local candidate)

The operation timer now runs only while a worker is present. A disconnected worker produces a terminal error, the timer stops, the busy state is released and a pending close can complete. The launcher now cleans only the fresh ordinary staging directory it created for its own operation, including the extracted differential data after a successful activation. Older versions, existing orphan folders, resumable downloads and the separate profile are not swept. Cleanup is best effort; a power cut can still leave an orphan.

29/29 Windows offline locked tests pass (12 library, 7 binary including 4 worker-event regressions, 10 install-flow); fmt and strict Clippy pass. The differential regression injects a correctly signed malformed patch after stage creation, checks the active payload and separate synthetic career, and then checks a valid update, rollback and preservation of an unrelated pre-existing stage.

Comparable private release builds with no compiled trust key, same PC and empty synthetic install roots: baseline b435f70 1,201,664 bytes; candidate 8c1608f 1,210,368 bytes. Two real-window idle samples of 30 seconds each per binary: baseline working set 11,235,328–11,251,712 bytes; candidate 11,231,232–11,853,824 bytes; baseline private 2,080,768–2,146,304 bytes, candidate 2,076,672–2,146,304 bytes. No measurable CPU time in either interval at the Windows process-counter resolution. Removal of periodic idle wakeups is structural, not a measured CPU or startup speed gain. Startup varied 129–204 ms baseline, 116–507 ms candidate; not equivalent to a production distribution/network benchmark. Both native windows opened/closed twice without creating the artificial install directories. No production key, feed, or public binary. Active update RAM/I/O, actual production downloads, clean Windows and other hardware still need measurement.

### 31 December: interrupted updates and repair (local candidate, not released)

An update stopped between the rename of its verified folder and the write of its activation no longer blocks that release. The next attempt verifies the folder again against the signed release and only then activates it, without a new download. A folder that does not match is renamed `versions/.damaged-*`: it is never activated and never deleted. A folder still in use by another program stays in place and the attempt can be repeated.

A repair now removes the full temporary copy of the game that it extracted. The damaged files it replaced stay in `repair-backups`.

A repair also works when `release.json`, `release.sig`, `manifest.json` or the whole version folder is damaged or lost. The launcher downloads the published signed files again and accepts them only if their signature is valid and they are the installed version. An installed version that is no longer the published one is refused, and the message says what to do: use the update, or, after a return to an older version, "Restore previous", because the update does nothing for a release already accepted. When files that do not belong to the game block the verification, the message names them (the first three, then the number of others); the launcher never removes them.

### 1 January: pause at the download/activation boundary (local candidate)

A paused transfer cannot hand a completed or cached download to installation, repair or self-update. The downloaded bytes remain in the cache and are checked against the signed digest before reuse on retry. Pause is cooperative: once an atomic installation/repair operation has started, allow it to finish safely rather than interrupt its writes.

### 1 January: clearer launcher workflow (local source candidate)

Only install/update and repair expose Pause during their worker operation. A pause request cannot be overwritten by queued progress; explicit Resume labels return after a confirmed pause or resumable interruption. A first installation uses the main button, while existing installations retain Play as their main action. Progress is specific to the current download, not a claim that the installation is finished: unknown totals have no percentage, and completed downloads indicate that verification follows. Restoring a previous version is enabled only when the local activation directory has at least two ordinary record candidates; the worker still verifies the actual signed target. The ZIP shortcut opens the official release page, not a presumed downloadable file. English and French status messages distinguish no-op updates, verified installation, repair and rollback; unexpected technical errors retain their original detail. No new dependency, service, network polling or visual animation was added. This was a source candidate; see the later local validation below. It is not the previously measured binary.

### 1 January: independent offline publisher preflight (source candidate)

The existing `sign_descriptor` signs with the owner-controlled seed and
checks the descriptor using the public key derived from *that seed*. It
cannot independently establish that this is the public key compiled into
the launcher, that the local signed asset bytes are really the intended
release, or that the ZIP matches the integrity manifest. A valid
signature alone is not the publication gate.

The new maintainer example `verify_descriptor` takes **only a public
key** from the independently established owner/build record, plus the
exact intended GitHub tag and next unused positive release sequence from
that record. It does not derive trust from the descriptor or release
server. The owner must retain the private signing seed offline, outside
the repository and the candidate directory; never pass it to the verifier.
No key generation, signing, keyfile reading, network, extraction,
installation, executable startup or publication is performed by this
example.

After the owner has signed the exact descriptor using the separately
approved offline signing procedure, prepare a dedicated local directory
with only the intended signed feed files: `FRAYSHIFT-release.json`,
`FRAYSHIFT-release.sig`, the named full game ZIP, integrity manifest and
any named launcher update or differential assets. Keep extra sidecars,
notices intended for another release, raw keys and unrelated binaries
outside that staging directory. Read-only preflight (compile the example
later when the Rust build resource window is free):

```powershell
$env:RAYON_NUM_THREADS = '1'  # optional, avoid parallel full ZIP inventory reads on a slow HDD
cargo run --release --locked --example verify_descriptor -- "$stage" "$trustedPublicKeyHex" "$expectedTag" "$expectedSequence"
```

The verifier uses the same Ed25519 `verify_release` as the client against
that independent public pin, exact descriptor bytes and exact intended
sequence/tag. It refuses weak public keys, malformed signatures,
case-insensitive signed asset aliases, missing/extra staging files, links
and reparse points, wrong sizes/SHA-256 of every declared asset and
manifest version/inventory or ZIP contents that disagree. Asset digests
stream in bounded buffers and `RixeIntegrity::archive::verify_zip`
checks the actual ZIP against the signed manifest without extraction.
Windows files remain open for read sharing only until the entire
preflight ends, with final metadata and stage-inventory checks. On other
platforms the metadata check is not a continuous write lock; keep the
candidate untouched during verification. The one-off full archive read
is deliberate and can take time on a HDD. None of this code is used in
launcher startup/update/idle; there is no new runtime dependency or TLS
change.

Exit 0 means the private staged descriptor, exact asset bytes and full
archive/manifest agree with the specified independent public pin and
release identity. It does **not** establish the owner's possession of a
production key, Authenticode, legal clearance, key rotation/recovery,
the executable's compiled launcher sequence, or that differential
packages reconstruct from the named bases. Rehearse each optional patch
against its exact authenticated base separately and check the separately
compiled launcher sequence against the build record. This is complementary
to the separate installer/notice/private-data release checks, not a bypass. Final actual download, first installation on clean
Windows, update/pause/repair/rollback, interrupted operation and game
startup still require private testing on the exact signed candidate. Do
not upload or publish anything solely because this command passes.

Six Rust example unit tests use tiny synthetic ZIPs and
in-memory deterministic fixture keys: independent pin, expected release
identity, altered metadata/signature, missing/extra/changed payload,
correctly signed wrong manifest/ZIP contents and signed optional-asset
collision/hash cases. Run `cargo test --locked --example verify_descriptor`
as part of the full validation. No production key, signed production feed or public binary was created.

### 2 January: repair space planning and local source validation

The repair plan now includes the bytes of its full extracted temporary
payload, the remaining download and the signed missing/damaged files
written while their old allocations are retained in backups. If there is
room even for all replacements, no extra integrity scan is needed; near
the boundary the check estimates the actual replacements. A second check
runs after download and before staging, without charging the already cached
ZIP again. This is a logical-byte preflight, not a guarantee of filesystem
allocation, backup-copy overhead or physical disk-full recovery. Existing
write/error, integrity and backup protections remain; no player data is
removed. Differential reconstruction now flushes and synchronizes its new
file before a verified version is activated.

Private Windows source validation on 2 January 2027: 58 Integrity tests
(52 library + 6 CLI) and 54 Launcher tests (16 library + 12 native binary +
20 install-flow + 6 verifier example), locked offline all-targets; final
cached-ZIP regression retested 1/1 after a fixture-only adjustment. Both
crates passed formatting and strict Clippy. The Rust source trees in this
source-only update are identical to the validated source. The validation
was not run again on this separate branch; Linux and Windows CI must pass
before integration. The CI change runs all Launcher targets, including the
existing example unit tests; separate installer/notice/package release
gates are not part of this source-only update.

The private no-key release executable measured 1,248,768 bytes (SHA-256
`62899d1298752263d70f3463ae05dedf0c3b8f5147a1e615e1fa742381cfe6c0`).
Three native starts on the development PC took 266.70, 52.34 and 75.65 ms;
30-second idle average resident memory was 10.8268 MiB, private memory
2.0130 MiB. Process CPU-time deltas were 0 ms at the counter resolution,
with no matching TCP connections on nine samples and normal exits. This
was an isolated initial-profile, no-key test, not a controlled cold-start
or production download benchmark. No claim is made about other PCs,
active update performance, a signed production feed, clean Windows,
publication authorization or actual game startup from the launcher.
