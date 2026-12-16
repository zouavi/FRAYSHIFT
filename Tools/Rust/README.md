# Experimental Rust tools — not approved for integration

Independent, dependency-free, read-only file presence checker. It does not determine legal clearance, verify hashes or replace existing validators. No Unreal integration.

From repository root:
```
cargo test --manifest-path Tools/Rust/Cargo.toml
cargo run --manifest-path Tools/Rust/Cargo.toml -- . LICENSE LICENSE-ARTWORK.md THIRD_PARTY_NOTICES.md
```

Exit codes: 0 all files present, 1 missing or rejected path, 2 invalid invocation.
Future work after owner approval: provenance schema and hash validation, comparison with existing tooling, Windows/Linux CI. Do not merge before review and actual test execution. PC 1.0 remains the priority.
