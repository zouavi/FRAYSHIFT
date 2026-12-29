# rixe-career-check (prototype)

Read-only Rust validator for the bytes produced by
[`FRixeCareerSave::Serialize`](../../Source/fps/Private/RixeCareerSave.cpp).
It checks the career v1 header, SHA-256, counter syntax, duplicates and limits.
It reports a newer version separately. The checksum detects corruption, not
tampering by someone who can recalculate the hash.

Run on a **copy** of `Saved/RixeLocal/Career.txt` or `Career.bak`:

```text
cargo run --locked --release --manifest-path Tools/RixeCareerCheck/Cargo.toml -- path/to/copied/Career.txt
cargo test --locked --manifest-path Tools/RixeCareerCheck/Cargo.toml
```

Exit codes: `0` valid v1, `1` not a canonical v1 save, `2` usage/read error,
`3` newer version. Only the counter count is printed on success. No saves,
backups, game files, or network connections are written or changed.

The fixture uses the serializer's layout and a SHA-256 generated independently;
it is synthetic, not a player's file. This deliberately validates canonical
UTF-8/LF output, not every noncanonical form Unreal's current loader can accept.
The 64 KiB read limit is above every canonical v1 file with up to 256 counters.
It is not a drop-in replacement. Before any Unreal integration, compare both
parsers on saves emitted by the Windows build and on malformed inputs, agree
on compatibility differences, and measure costs including the integration
boundary; keep Unreal's current load, recovery and write behavior until then.

## Experimental library modules

The command above only uses the strict reader. Two library modules reproduce
what the native reader does, for comparison only; neither writes, renames or
repairs a file, and neither is linked to the game:

- `compatibility`: reads the older or non-canonical forms that the C++ reader
  still loads (byte order marks, UTF-16, CRLF, spaces after the hash, missing
  final line break, version `01`) and keeps the same refusals.
- `recovery`: given the bytes of the main file and of the backup, says which
  one the C++ reader would load, or whether it starts empty or stays read-only
  because a newer version is present. Moving a damaged file aside is not modelled.

Voir [où Rust peut compléter Unreal/C++](INTEGRATION.md) et les critères de validation.

The draft also runs Rust tests on GitHub Actions for Windows. The separate
[Test Unreal de parité](INTEGRATION.md#rejouer-la-comparaison-sur-windows)
requires an Unreal development checkout and does not run on GitHub Actions.
