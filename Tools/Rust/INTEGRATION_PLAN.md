# Deferred integration — after PC 1.0

Status: experimental, not approved for merge. No game runtime changes.

1. Rebase or recreate the experimental branch from the future approved main; inspect all differences and preserve existing tools.
2. Install Rust stable; record exact toolchain version and commit Cargo.lock. Run cargo fmt --check, cargo test --all-targets, cargo clippy --all-targets -- -D warnings and cargo build --release in Tools/Rust on Windows and Linux. The manually dispatched workflow is prepared but GitHub requires its workflow file on the default branch before dispatch; until approved, run these commands locally or in an isolated cloud checkout.
3. Review actual provenance manifest schema and existing validators. Implement read-only schema, size and SHA-256 checks with fixtures for missing, altered and malformed records, traversal and symlinks. Never infer redistribution permission from file integrity. Review any new dependency licenses and lock versions.
4. Compare outputs and performance with existing tools; retain existing validators as authoritative until parity is proven.
5. Request owner approval before any merge, packaging, automatic execution or release. Review all CI permissions and pin action revisions before enabling CI. No Unreal, gameplay, installer or release changes without separate approval.
6. Later independent modules: diagnostics, performance report, launcher/update verification, server administration. Each requires separate requirements, threat model, tests and approval.

Rollback: discard experimental branch or revert only approved Rust-specific changes. Do not alter release tags or assets.

Acceptance: clean Windows/Linux builds, all tests green, reproducible toolchain, no changes to game runtime, documented limitations and owner approval. No test results are claimed yet.
