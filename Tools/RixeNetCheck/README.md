# rixe-netcheck

Small standalone Rust tool (edition 2024, no dependencies, no telemetry). Optional connection check before joining a game (spec 61).

It sends a few small UDP probes to a **diagnostic responder** and reports packet loss, round-trip time and jitter. The responder is the same program (`rixe-netcheck echo`), run by a host player or a community server operator. There is no publisher service, matchmaking or relay (`DECISIONS_ZERO_DATA_2026-12-06.md`).

```
cargo build --release
rixe-netcheck echo [--bind ADDR:PORT] [--max-runtime SECS]           # host side
rixe-netcheck probe HOST[:PORT] [--count N] [--interval-ms N] [--timeout-ms N] [--json]   # player side
```

Result: `stable`, `variable`, `degraded` or `test unavailable`, with the observed values, the measurement time and a short explanation of what was detected. Exit code of `probe`: 0 stable, 1 variable or degraded, 3 test unavailable, 2 usage or error. The tool never blocks anything; the exit code is for scripts and the future launcher.

## What it does and does not measure

- It measures the path to the responder, **not the game**. The report says so. Final quality depends on the host, its network, the route and the other players (spec 61.2).
- The game's own UDP port (7777) cannot answer these probes, so the host must also run `rixe-netcheck echo` on a second UDP port (default **7778**). By default it listens on `127.0.0.1` only, so it opens nothing to other PCs. To answer other players the host must choose it: `echo --bind 0.0.0.0:7778`, plus the firewall and router rule, as for the game port. Whether RIXE should ask hosts for a second port is still an owner decision. If nothing answers, the result is `test unavailable`, never an invented score, and it does not prove the game host is unreachable.
- An unknown name or a missing network also gives `test unavailable` (exit code 3), with the reason. Loss is then not given (`null` in the JSON output).
- All values are observed. Nothing is estimated. A probe that never left the PC is not packet loss. A partially executed check cannot establish a stable connection; the report explains the incomplete measurement.
- Malformed targets, invalid port numbers, non-Unicode arguments and control characters are usage errors (exit code 2), rejected before any name lookup. A report contains the target address: remove it before sharing externally.
- Jitter is the mean absolute difference between the round-trip times of consecutive answered probes.
- Thresholds are **provisional**: stable = loss at most 1%, jitter at most 15 ms, slowest minus fastest at most 100 ms; degraded = loss above 5%, jitter above 40 ms or average round trip above 200 ms (the limits of the in-game warning, `RixeNetStatsSubsystem.h`); anything else is variable. They are constants in `src/lib.rs` and have not been validated on real networks.

## Privacy, cost and robustness (spec 61.3)

- No dependency, so no new licence to check; budget stays EUR 0.
- The prober stores nothing. A host name is resolved with the system resolver (one DNS query for that name); an IP address needs no lookup.
- The responder keeps no per-address state, writes no log and prints only totals when it stops.
- Light by design: 5 to 50 probes of 32 bytes, at least 50 ms apart (default 20 probes, 100 ms, 1 s timeout), so a default check is about 2 seconds and under 1.3 KB sent.
- The responder answers only exactly-formed 32-byte probes with a reply of the same size, at most 500 per second in total. Anything else is ignored without an answer, so it cannot amplify traffic.

## Wire format

32 bytes both ways: magic `RXNC`, version `1`, kind (1 probe, 2 reply), 2 reserved bytes, session id (u32, big endian), sequence (u32, big endian), zero padding. The session id only matches answers to probes; it is not authentication.

## Verification status

Checked on Windows 10 (Rust 1.100.1, 25 December 2026): `cargo test` (18 tests, 12 runs of 12), `cargo clippy --all-targets -- -D warnings`, `cargo fmt --check`. Manual runs of `echo` and `probe` on one PC: stable result, JSON output, unknown name, nothing listening, no usable address. The first version was checked on Linux.

**Not run / not verified:** any real network, two physical PCs, NAT, mobile or limited connections; simulated latency and loss with a network emulator; comparison of this check with in-match measurements (spec 61 validation criteria); integration in the game or launcher (none yet). The repository CI now runs the Rust tool format, Clippy and test checks on Linux and Windows; those automated tests do not substitute for the real-network validation above. Region selection and the in-game measurement system (spec 17, 87) are out of scope.
