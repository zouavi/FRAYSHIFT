# Two-PC test: guide for a remote tester

Status: **procedure only, never run.** This guide supports [TWO_PC_TEST.md](TWO_PC_TEST.md) when the second PC belongs to a friend who cannot be helped in person. It does not replace that procedure: the step numbers (A1 to A7, C1 to C6) are the ones defined there. Record results with [TWO_PC_TEST_REPORT_TEMPLATE.md](TWO_PC_TEST_REPORT_TEMPLATE.md).

## 1. Roles

- **Owner (PC A):** hosts the match, keeps the private build and the backup password.
- **Tester (PC B):** joins, plays, sends back the result sheet and sanitised log excerpts.

Use a voice call (Discord or similar). Screen sharing helps but is optional.

## 2. Before the call

Owner sends, privately (never in a public channel or issue):

1. The private test package and its SHA-256.
2. The exact launch command from TWO_PC_TEST.md section 2, with a disposable `-UserDir` (for example `C:\FRAYSHIFT_QA\client`).
3. A blank copy of the report template.

Tester, before extracting the archive:

1. Compute the SHA-256 of the archive (`Get-FileHash <file> -Algorithm SHA256` in PowerShell) and compare it with the owner's value. Stop if it differs.
2. Extract to a folder of their own. Do not copy any `Saved` folder.
3. Create the disposable directory. Never launch the game without `-UserDir` during the test.

## 3. How the two PCs reach each other

The owner picks one route and tells the tester. Record the route in the report: results from different routes are **not** interchangeable.

| Route | Who exposes what | Notes |
|---|---|---|
| Direct, public IP | Owner's public IP is shared with the tester; UDP 7777 forwarded on the owner's router | This is the case the roadmap needs for Internet play. Fails behind carrier-grade NAT (see TWO_PC_TEST.md section 4). |
| Reverse direct | Tester hosts, owner joins | Tester forwards UDP 7777 on their router. Only the tester's IP is shared. |
| Private virtual network (ZeroTier, Tailscale, Radmin VPN) | Each side only sees a private virtual address; no public IP is shared and no router port is opened | Label the run "VPN". **Not verified with this build**: confirm in the report whether the game accepts the virtual address and whether UDP 7777 passes. |

A public IP address identifies a connection and approximate location. Share it only with someone trusted, remove the port forwarding after the test, and prefer the virtual-network route if in doubt.

## 4. During the call

1. Owner hosts (menu M, "Héberger une partie") and gives the address for the chosen route.
2. Tester joins (A1) and says aloud what is on screen at each step.
3. Run A2 to A7 from TWO_PC_TEST.md. TWO_PC_TEST.md repeats only A1 to A7 on a second network (test B); A8 and A9 are same-network steps there. In a remote run, mark A8 and A9 "not run" unless both PCs are on the same LAN.
4. For A6 the tester disables their network for 10 seconds with a timer and reports the time until the game recovers.
5. Run Test C (C1 to C6) only with disposable profiles and a test-only password. The owner sends the backup file privately.

## 5. After the call

Tester sends:

- the filled result sheet;
- the lines of their log containing `NetStats`, `Join succeeded`, `Connection code created`, `RIXE_CODE_REVOKED` or an error;
- a short note on feel: sound, mouse, frame rate.

Before sending anything, remove IP addresses, join codes, passwords and local file paths. Never send a raw log, a save or a backup file in a public place.

Owner then removes the port forwarding rule, if any, and transcribes the result into `SUIVI_PHASES_RIXE.md`.

## 6. What a remote run does not prove

- A8 and A9 (match restart, sound check): not part of the test B repeat in TWO_PC_TEST.md.
- 12 players, IPv6, a dedicated server, the Shipping configuration.
- That the hardware of one tester represents other players.
