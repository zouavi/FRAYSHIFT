# Read-only class timing evidence helper

The optional helper `Tools/check_live_class_timing.py` reads an existing local Development proof log and prints only an observation and elapsed time. It does not launch a game, upload, publish, or certify an actual release. Do not share raw logs, player names, IDs, IP addresses, or local paths.

```powershell
python -B Tools/check_live_class_timing.py --log <private-log> --click '#RixeMatchSlot1' --before BP_Rixe_AR_C --after BP_Rixe_SMG_C --natural-bot-respawn
```

The explicit `--natural-bot-respawn` mode requires a unique successful menu selection, continuous local living pawn samples, one standalone player, a natural opposing bot death, an observed dead old pawn, normal player spawn, and a distinct live pawn owning and showing the selected item. An ordinary intermediate map pickup must be logged and match the observed item. It rejects artificial test damage or movement-to-target commands, remote/multiple players, ambiguous or sparse observations, early selected-item changes and match restarts. The default simpler mode distinguishes an observed same-live-pawn or different-pawn item change without asserting a natural death.

Exit 0 means the named observation was found, not that Shipping, network/server authority, human gameplay, or release acceptance has passed. Exit 2 means inconclusive or unreadable. The logs are not signed and could be fabricated. This is supplementary development evidence only.

Synthetic regression: `python -B -m unittest discover -s Tools -p test_check_live_class_timing.py -v`.
