# J08: offline Windows Shipping evidence verifier

Status: **not run**. This read-only tool checks evidence consistency, not whether a real playtest occurred. It requires the exact trusted final game ZIP and its independently recorded SHA-256, full source commit and normal release rules. It starts no game, installer, server or simulator and needs only Python's standard library. The shared `match_evidence_core.py` and `career_file.py` are also used by existing test readers so malformed checksums cannot silently pass. The offline verifier recognizes both v1 and v2 match-history records; do not infer that every mode is implemented in the public checkout.

1. Start two separate fresh test profiles. Never erase or transfer a real player's data. Extract two fresh copies of the exact approved Shipping archive; verify each copy before play, then again after the last restart:

   `python -B Tools/verify_shipping_match_evidence.py copy COPY --zip GAME_ZIP --zip-sha256 EXPECTED_SHA --runtime-installer separate`

   Use `bundled` only when the release recipe actually requires the Microsoft runtime inside the game ZIP. The distribution decision must be explicit, not selected to bypass a refusal. Neither mode certifies the Microsoft signature or the licence clearance.

2. Generate an empty session template with `python -B Tools/verify_shipping_match_evidence.py template`. Record the actual mode, map, normal score/time limits, score, start/end UTC and observations for two complete matches on two distinct maps, using the same two players, restarting each normally after each match. For XP validation use supported team modes, not Gun Game; if the exact candidate has Domination, its own objective counters and XP are checked. Do not invent a map/mode, limit, result or observation. The topology must reflect the actual setup.

3. Keep only the template saved as `session.json` and each test profile's `Career.txt` and `Matches.txt` snapshots under `host` and `guest`, at `0-before`, `1-match`, `1-restart`, `2-match`, `2-restart`. The fresh before folders may be empty. Never include player names, IPs, invitation codes, raw logs or actual user profiles. Keep the evidence directory stable during inspection.

4. Run:

   `python -B Tools/verify_shipping_match_evidence.py evidence EVIDENCE --zip GAME_ZIP --zip-sha256 EXPECTED_SHA --runtime-installer separate --commit EXPECTED_FULL_SHA`

`FILE` is computed from files, `CROSS` compares file data against declarations, and `DECLARED` is only an observation entered by a person. Checksums are not signatures. A successful exit cannot establish that matches were real, restarts occurred, that two physical PCs were used, that the commit and archive were cryptographically bound, or that the release is approved. J08 and external acceptance remain separate manual gates. Run the synthetic tests from `Tools`: `python -B -m unittest test_match_evidence_core test_career_file test_verify_shipping_match_evidence test_shipping_j08_identity`. These fixtures are invented and never prove a real game match.
