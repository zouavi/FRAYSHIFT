# Offline launcher release preflight

The optional maintainer example `verify_descriptor` independently verifies a signed candidate against a trusted **public** Ed25519 key, expected release tag and positive sequence. It never signs, downloads, installs, extracts, launches or publishes the game. Keep the private signing seed offline and never include it in the staging directory or pass it to the verifier.

Use a dedicated local staging directory containing precisely the descriptor, detached signature and all assets named by the signed descriptor. Run from `Tools/RixeLauncher`:

```powershell
cargo run --release --locked --example verify_descriptor -- "$stage" "$trustedPublicKeyHex" "$expectedTag" "$expectedSequence"
```

The example checks signature and release identity, all declared file sizes and SHA-256 values, required/extra files, path safety, aliases, and full game ZIP against its signed integrity manifest, without extraction. Windows files are opened read-share-only during verification; on other systems keep the staging directory untouched. The full archive scan can take time on a slow disk; this example is not used by the launcher at startup or idle. No new dependency or background service is added.

A successful exit does not prove Authenticode, legal clearance, existence of a production key, correct embedded launcher key/backend, or that a differential patch reconstructs its exact signed base. Separate exact-version CI, packaging, notices, actual download/update/repair/rollback and clean Windows installation remain required. Do not publish solely because this command passes.

Six synthetic example tests passed on Windows using the public-base code, with Cargo locked/offline; rustfmt and strict Clippy for the example also passed. No production key, signed production feed, ZIP or executable is included.
