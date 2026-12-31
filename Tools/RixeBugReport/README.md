# rixe-bugreport

Small standalone Rust tool (edition 2024, no network, no telemetry). It prepares a **local** bug report for [spec 69](../../spec/069-signalement-de-bugs-avec-rapport-technique-facul.md), in line with the [zero-data decision](../../DECISIONS_ZERO_DATA_2026-12-06.md): there is no report server. The tool only writes files on your PC; **you** decide whether to send them (for example by attaching the folder to an issue). Status shown for every report: `prepared locally, not sent`.

```
cargo build --release
rixe-bugreport new --category crash --description "Game closes on map load" \
    --steps "Start match, wait" --with-system-info --game-version 0.9.1 --build 123 \
    --log Saved/Logs/RIXE.log --log-lines 300 --attach shot.png
rixe-bugreport preview RIXE-20261218-1a2b3c4d
rixe-bugreport list
rixe-bugreport amend RIXE-20261218-1a2b3c4d --note "Also happens on map 2"
rixe-bugreport delete RIXE-20261218-1a2b3c4d
rixe-bugreport purge
```

Every subcommand accepts `--queue <dir>`. Default queue: `%LOCALAPPDATA%\RIXE\BugReports` on Windows, `$XDG_DATA_HOME/RIXE/BugReports` or `~/.local/share/RIXE/BugReports` elsewhere. Exit codes: 0 ok, 2 usage error, 1 other error.

## Privacy rules

- Nothing is ever sent. No network code, no upload, no server.
- Always included: category, description, optional steps / expected / observed (trimmed, capped at 4000 / 2000 characters).
- Only with `--with-system-info`: game version and build (as given), OS family, CPU architecture, logical CPU count.
- Only with `--log`: the last N lines (default 400) of the files you name, redacted: email addresses, IPv4/IPv6 addresses, user names in profile paths, values after `password`, `passwd`, `pwd`, `passphrase`, `token`, `secret`, `apikey`, `api_key`, `auth`, `authorization`, `session`, `session_id`, `code`, `joinCode`, `inviteCode`, `RixeKey`, `RixeSeat`, and `RIXE2:`, credentials inside URLs, plus standalone game invites. PC, account and player names that Unreal writes itself (`LogInit: Computer:`, `LogInit: User:`, `Join succeeded:`, `?Name=`, `UserId`, `UniqueId`, `LoginId`, `Epic…` ids) are redacted too. Log headings use neutral numbers instead of filenames. Lines mentioning chat or voice, or naming an audio file, are dropped entirely.
- Only with `--attach`: PNG or JPEG files you name (checked by content, max 3, 8 MiB each), copied under neutral names.
- Never collected: user name, machine name, IP, MAC, serial numbers, environment variables. Your free-text fields are not redacted: read them in `preview` before sending.
- A report with identical content is not created twice; `delete` and `purge` remove reports from the queue.

Each report folder holds `report.json` (schema_version 1), `report.txt` (same content), `logs-redacted.txt` (only with logs) and `attachment-N.png|jpg`. `new` and `preview` print all of it.

## Not done yet

- No in-game menu or end-of-match entry (a later Unreal task); the tool is not part of the packaged game.
- No screenshot capture by the game, and no sending: you send the folder yourself.
- No status tracking after sending (spec 69.3 follow-up).

Dependencies: `serde_json`, `sha2`; dev: `tempfile` (same as `Tools/RixeIntegrity`). Checks: `cargo fmt --check`, `cargo clippy --all-targets -- -D warnings`, `cargo test`.
