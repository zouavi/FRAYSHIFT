# Repair, update and connection check: scope and open design

State on 26 December 2026. The owner approved merging the two tools as separate programs, outside the 1.0 package. The rest of this note proposes; it approves nothing.

## Scope check for Windows 1.0

| Feature | Approved in | In 1.0? | State |
|---|---|---|---|
| Check and repair the game files | spec 44.1 | not named in `DECISIONS_PC_SCOPE_2026-12-12.md`; merged as a separate program, outside the package | check and local repair written and tested ([rixe-integrity](../Tools/RixeIntegrity/README.md)) |
| Download control for updates | spec 66 | same | patches between two versions written and measured ([rixe-integrity](../Tools/RixeIntegrity/README.md#update-patches)); download not written, design below |
| Connection check before joining | spec 61 | same | written, tested on one PC ([rixe-netcheck](../Tools/RixeNetCheck/README.md)) |
| Dedicated server | spec 12 | after 1.0 if the engine source is not available | not started |

The service-free decision of 6 December 2026 and the EUR 0 budget apply to all of them.

**Why Rust here:** one small program that runs without the game or an installed runtime, and can therefore repair a game that no longer starts; it reads untrusted files and packets without memory errors. In-game parts stay in Unreal C++.

## What is missing, and the proposed answer

1. **Signed manifest (44.1).** Today a pinned SHA-256 replaces the signature: it is only as good as the place it was read from. Proposal: one Ed25519 key pair, private key kept by the owner offline, public key compiled into the tool. Needs one more library (licence to check) and an owner who keeps the key; a lost key means a new tool for every player.
2. **Official source and download (44.1, 66).** The only free source without a new service is the GitHub release page. The release is one ZIP, so "download only what changed" would need the files published one by one, or range requests inside the ZIP. Proposal for a first version: download the whole ZIP, resume with range requests, check its published hash, extract it and use it as `--source`. Pause, cancel, rate limit and size display belong to the same step. GitHub sees the player's IP address, as for a manual download; the privacy text must say so.
3. **Difference updates (66).** Measured on 26 December 2026 between private packages: 6.8 MB for a code-only change and 77.2 MB for a change of code and content, against a 447.3 MB ZIP. The `.ucas` container (328 MB) needed 25.9 MB in the second case. `diff` and `expand` make and rebuild such patches locally. A player still needs points 1 and 2 first: a trusted manifest and a download. One patch is needed for each old version that is supported; every other player takes the full ZIP. On 29 December the private Shipping pair `8987d09` to `f10f6a4` also passed a real 74.0 MB differential update, exact 93-file verification and a 75-second Shipping startup. No download or official distribution was tested.
4. **Unknown files (44.1).** They are listed, never moved. This matters for updates: by default Unreal loads the containers found in `Content/Paks`, so an old one left behind could still be used (not tested here). Proposal: move unknown files from that folder to the backup folder, only after the player confirms.
5. **Launcher, start menu and check at start (44.1).** A native Rust launcher source candidate now exists in [Tools/RixeLauncher](../Tools/RixeLauncher/README.md) (30 Dec 2026). It implements Ed25519 verification, HTTPS downloads/resume, signed differential updates with full ZIP fallback, versioned activation/rollback, targeted repair, and side-by-side launcher updates. A redesigned native interface uses the primary Install/Play action, separate maintenance controls, progress, language detection, and a native installation folder picker; a Windows test-key build measured about 1.20 MB executable and 11.24 MB idle working set. The production public key and signed release feed are not configured, no new binary has been published, and real public installation/game launch remains unverified. Earlier proposal: Proposal: a shortcut beside the game that runs the check and waits for a key, before any graphical program. A full check of the current package took a few seconds on the development PC once the files were in the disk cache; a first read from a hard disk takes longer, so a check at each start should compare sizes only.
6. **Second UDP port for the connection check (61).** The Unreal port 7777 does not answer these probes. Either the host opens 7778 too, which adds a firewall and router rule for each host, or the game answers a small query on its own port, which is a network change in C++ with multi-client tests. Recommendation: do not ask hosts for a second port in 1.0; the in-game connection warning already exists.

## Owner decisions

- Merge the tools as separate programs, outside the 1.0 package? **Yes (owner, 25 December 2026).** The questions below are open.
- After 1.0: who keeps the signing key, and is the GitHub release page the official source?
- Connection check: second port, answer inside the game, or drop it?

## 30 December: separate private tools bundle

The two approved standalone tools now have a private bundle recipe:
`Tools/release/private_rust_tools.py --private --repo <clean checkout> --source-commit <exact SHA> --tested-commit <exact SHA> --integrity <tested exe> --integrity-sha256 <trusted local SHA-256> --netcheck <tested exe> --netcheck-sha256 <trusted local SHA-256> --notices <verified local notice inventory> --stdlib-sha256 <verified Rust stdlib notice SHA-256> --output <new directory outside checkout>`.
Use only the already verified build/test binaries and a notice inventory from checksum-verified crate caches. The script recomputes the actual offline Windows x64 dependency closure, compares it with the index and Cargo.lock, verifies the notice and binary pins, builds a deterministic private ZIP, and uses the Integrity executable to verify both the private payload and ZIP against an external manifest. The source commit must be clean; the tested Rust source must be identical. No public binary or download, signature, signing key trust or game launcher integration is claimed by this recipe. The manifest pin is an internal evaluation pin, not a signature. Owner decision remains required concerning signing and official distribution source. NetCheck uses the existing optional diagnostics only; no extra network port exposed here.

An actual private bundle from tested source 233ae6a contained 105 files, 47 locked dependencies (conservative non-dev closure), 96 verified crate notices and the Rust standard-library copyright notice. Two deterministic re-runs yielded SHA-256 `da0b197144edd51caa77e93ce0ec166451718a17439111fec0e35c6eff0a017f`, manifest `f17f863f40cf9b0421185ace66e8beec930456c11dbb89a4f81d4f281b9ba4af`; directory and ZIP verify 105/105. NetCheck 18/18 release tests, local loopback probe 5 sent/5 received; no external service. Integrity 56/56 release tests and 5/5 extra CLI regression checks from §288. Ten Python bundler contract tests passed. This separate private bundle is not the game release.
