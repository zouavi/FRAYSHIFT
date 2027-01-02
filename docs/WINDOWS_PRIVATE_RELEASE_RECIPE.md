# Private Windows release recipe

For [#257](https://github.com/zouavi/FRAYSHIFT/issues/257). Written on 31 December 2026 from a reading of the scripts. **No step has been carried out as part of this recipe**, and no ZIP exists for the commit it was written on. Following it is optional; the checks of `make_release.ps1`, the CI and the approved policies stay as they are. Nothing here publishes.

## 1. Three decisions, never one

| Level | What the owner allows | Freshly installed Windows |
|---|---|---|
| `private-game` | Hand the game ZIP to a chosen person, as a "test build" | May be deferred, if declared |
| `private-launcher` | Also hand over the launcher ZIP; needs every `private-game` line too | May be deferred, if declared |
| `windows-1.0` | Say that the official Windows 1.0 is accepted | **Required, no deferral** |

**Owner decision, 31 December 2026:** the test on a freshly installed Windows is deferred for the private pre-release only. It remains mandatory before the official Windows 1.0. No other line can be deferred, and a failed test is a failure, not a deferral.

## 2. What counts as evidence

| Nature | Examples | What it does not show |
|---|---|---|
| `static` | Script text, CI result, ZIP contents, digest, signature | That the game starts or can be played |
| `real` | Packaging, start, match, rollback, second PC; the environment must be named | Anything about another build, PC or Windows |
| `decision` | Written agreement of the owner | That a test passed |

Evidence counts only for the same commit and the same ZIP SHA-256. Evidence from older builds shows that the method works, not that the candidate does. Unit tests with invented data are not release evidence.

**Stop rule:** an exit code other than 0, unreadable output or missing evidence means stop. Fix the cause, then start again from a new commit and a new ZIP. Never remove a check, change a checked ZIP or move `origin/main` by hand.

## 3. The optional checker

`Tools/release/check_release_recipe.py` (Python 3.11+, standard library) reads local files and Git objects. It starts, installs, downloads and publishes nothing, and no other script calls it.

| Command | Question | 0 | 1 | 2 |
|---|---|---|---|---|
| `gates --repo .` | Are the known checks still in `make_release.ps1`, in order? | Conforming | A check is missing or moved | A script changed since the review: read it again |
| `evidence FILE --level LEVEL` | Is the evidence file complete? | File complete | NO-GO | Unreadable |
| `template --level LEVEL` | Print an empty file | Always | | |

`Tools/release/release_evidence_template.json` is the empty file with every line. Empty, it is refused at all three levels.

Limits:

- `gates` reads text. It does not show that a check works. After an approved change of a release script, review it and update `REVIEWED` in the same pull request.
- `evidence` checks that each proof exists, is unchanged and names the right build. It cannot tell whether a proof is true, or whether one file really supports the line it is attached to.
- "File complete" is therefore **not a GO**. The owner decides.

Tests, with invented data only: `python -m unittest discover -s Tools/release -p test_check_release_recipe.py -v`.

## 4. What the existing scripts do not do

`make_release.ps1 -Config Shipping -RuntimeInstaller Separate` (owner's choice for the private game) already stops on: a checkout that is not clean or not `origin/main`, failed packaging, private files or EOS in the package, missing licence texts, a Microsoft runtime installer inside a separate game ZIP (or a missing one in bundled mode), a wrong Shipping layout, failed contents or Microsoft installer proof (including a contents warning), unclear provenance, or an extracted copy that does not stay up. Still to do by hand:

- `git fetch`: the script compares with the local `origin/main`, which may be old;
- retain the two automatic proof logs and independently check the final ZIP when preparing the J05/J06 evidence;
- starting the root `fps.exe`: the script starts the inner Shipping program directly, so the path that offers the Microsoft installer is not tried;
- the match, the rollback, and a freshly installed Windows ("clean start" is only a new folder on the development PC).

CI builds no game and checks no real ZIP. The `.sha256` is written before the match played by hand: **its existence is not a GO**. It shows that the file has not changed, not who made it. Our programs are not signed, so Windows may warn the player.

## 5. Procedure for the game ZIP

Before starting: Unreal is free, the owner has accepted the merge into `main` and allowed this build, the PC is plugged in and will not sleep. Use one PowerShell window. Replace the values in capitals.

```powershell
$repo = 'CLEAN_CHECKOUT_OF_MAIN'
$engine = 'UNREAL_ROOT'          # the folder that holds Engine\
$out = 'BUILD_OUTPUT_FOLDER'     # outside the repository
$python = "$engine\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
$reference = "$engine\Engine\Extras\Redist\en-us\vc_redist.x64.exe"
$env:PYTHONUTF8 = '1'; $env:PYTHONDONTWRITEBYTECODE = '1'
Set-Location $repo
git fetch origin
if ($LASTEXITCODE -ne 0) { throw 'fetch failed' }
$commit = (git rev-parse HEAD).Trim(); $sha7 = (git rev-parse --short=7 HEAD).Trim()
if ($commit -ne (git rev-parse refs/remotes/origin/main).Trim()) { throw 'HEAD is not origin/main' }
if (git status --porcelain --untracked-files=all) { throw 'checkout not clean' }
$proofs = "$out\recipe-$sha7"
if (Test-Path -LiteralPath $proofs) { throw 'evidence folder already exists' }
New-Item -ItemType Directory $proofs | Out-Null
# Keeps the whole output in a file and stops unless the code is 0.
function Keep([string]$name, [scriptblock]$action) {
    $ErrorActionPreference = 'Continue'
    $global:LASTEXITCODE = 1
    & $action *> (Join-Path $proofs $name)
    $code = $LASTEXITCODE
    Add-Content -LiteralPath (Join-Path $proofs 'codes.txt') "$(Get-Date -Format s) $name code=$code"
    if ($code -ne 0) { throw "$name : code $code. Stop." }
}
```

**J01, J02: commit and CI.** Code 0 from `gh` only means that the list was read: read each conclusion. "Static checks and asset-generator smoke tests", `rust-windows` and the secret scan must be `success`.

```powershell
Keep 'J01-gates.txt' { & $python Tools\release\check_release_recipe.py gates --repo $repo }
Keep 'J02-ci.txt' { gh run list -R zouavi/FRAYSHIFT --commit $commit --json name,conclusion,headSha,url }
Get-Content "$proofs\J02-ci.txt"
```

**J03, J04: build and provenance.** A build may be silent for 30 minutes. `$sha` never changes afterwards.

```powershell
Keep 'J03-make_release.txt' { powershell -NoProfile -ExecutionPolicy Bypass -File Tools\release\make_release.ps1 -Config Shipping -RuntimeInstaller Separate -Engine $engine -OutRoot $out }
$zip = "$out\ship-$sha7-separate\FRAYSHIFT-shipping-separate-$sha7-win64.zip"
$sha = ((Get-Content -LiteralPath "$zip.sha256" -Raw) -split ' ')[0].ToLowerInvariant()
if ((Get-FileHash -Algorithm SHA256 -LiteralPath $zip).Hash.ToLowerInvariant() -ne $sha) { throw 'ZIP changed' }
Copy-Item "$out\ship-$sha7-separate\provenance" "$proofs\J04-provenance" -Recurse
Copy-Item "$zip.sha256", "$out\build-ship-$sha7-separate.log" $proofs
```

**J05, J06: contents and Microsoft installer.** Shipping now runs both checks before writing the checksum, and retains `verify-release-contents.log` and `verify-runtime-installer.log` in the output folder. Copy these into the evidence folder. The commands below independently recheck the same final ZIP, with the `$sha` recorded at J03; neither replaces the other. J05: expect `PASS` and no `WARNING`. J06: expect code 0 and `PROVEN` with `--kind game-separate`; for an explicitly bundled game use `--kind game` and contents `--runtime-mode bundled`. Without a kind the script expects a launcher ZIP and refuses the game. Keep the chosen mode in both proof logs. `$reference` is the approved copy outside the ZIP, on a local disk, never a file taken from the ZIP. Both checks only read files: do not start `vc_redist.x64.exe`. A new digest after an Unreal update needs a new review (`WINDOWS_ZIP_PREFLIGHT.md`), not a replaced value.

```powershell
Keep 'J05-contents.txt' { & $python Tools\release\verify_release_contents.py $zip --sha256 $sha --repo $repo --kind game --runtime-installer $reference --runtime-mode separate }
$signature = Get-AuthenticodeSignature -LiteralPath $reference
$digest = (Get-FileHash -Algorithm SHA256 -LiteralPath $reference).Hash.ToLowerInvariant()
"$($signature.Status) | $($signature.SignerCertificate.Subject) | $digest" | Set-Content "$proofs\J06-reference.txt"
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'O=Microsoft Corporation' -or
    $digest -ne '6ffdeeff6aae9f5dcd52217571b2c2a47de367af8aa3db953542bf25c4c29a0d') { throw 'Microsoft reference refused' }
Keep 'J06-installer.txt' { & $python Tools\release\verify_runtime_installer.py $zip --sha256 $sha --reference $reference --kind game-separate }
```

`J06-installer.txt` is the proof for the J06 line, because it names the ZIP digest; keep `J06-reference.txt` beside it. `PROVEN` covers the origin of the reference installer and the selected ZIP relationship (approved copy included when bundled; absent when separate): not revocation, the right to redistribute, licences, the other programs of the game, or whether anything installs or starts.

**J07: start like a player.** The development PC already has the Microsoft runtime: this does not show that its installation works. Close through the game menu, then check that no process of this folder remains.

```powershell
$game = "$proofs\player-copy"; Expand-Archive -LiteralPath $zip -DestinationPath $game
Start-Process "$game\fps.exe" -ArgumentList '-windowed', '-ResX=1280', '-ResY=720', "-UserDir=`"$proofs\host-profile`""
Start-Sleep 75
$running = @(Get-Process | Where-Object { $_.Path -and $_.Path.StartsWith($game) })
$running | Select-Object Id, Path, StartTime | Format-List | Out-File "$proofs\J07-start.txt"
if (-not ($running.Path -like '*fps-Win64-Shipping.exe')) { throw 'the game is not running' }
```

**J08: match played by hand.** Start `fps.exe` twice with different `-UserDir` folders. Write passed, failed or not done for each: the client joins the host; movement, aim, fire, reload, damage, kill, respawn; same score on both sides and match end; restart with the client still connected; the same on the second map; leave and return; settings and profile kept after a restart. An exit nobody asked for is a **failure** (#296). Note the date, commit, `$sha`, maps, roles, defects and "one PC, loopback".

**J09: rollback.** Follow `WINDOWS_ROLLBACK.md` with an invented profile: old, candidate, old. The old version's SHA-256 comes from an earlier record, not from a calculation made the same day. The public test.10 is refused by the current layout check, so it cannot be the fallback without an owner decision.

**J10, J11: hand over.** The owner reads the player notice, the "test build" status and the limits. Give the ZIP, its `.sha256` and the report to the chosen person only, with no GitHub Release, and compute the digest again **after** the copy.

**J12: freshly installed Windows.** A Windows x64 PC or virtual machine without Unreal, Visual Studio or the Visual C++ runtime. Note the Windows version and the missing runtime **before** the test, compute the ZIP digest there, start the root `fps.exe`, note what the player sees, play a match, close and start again. Never turn off the antivirus, SmartScreen or the firewall to make it pass. If deferred for a private pre-release: leave `not_run`, write the `reason`, add `J12` to `declared_limits` and tell the recipient.

## 6. Launcher ZIP

Blocked until the owner approves a production **public** key. The private key stays with the owner, outside the repository and away from any agent. Without a compiled key the launcher refuses to install, update or start the game, which is intended.

- Build from the same commit, generate the notices with `make_rust_notices.py`, assemble in a new folder with an unchanged copy of `$reference`. The game ZIP stays separate and works alone as the fallback.
- L02, L03: on the **final** ZIP, run `verify_runtime_installer.py` (`PROVEN`; `--kind launcher` is its default) and `verify_release_contents.py --kind launcher --runtime-installer … --rust-notices …` (`PASS`), as in `WINDOWS_ZIP_PREFLIGHT.md`.
- L04, L05: the signed descriptor names the digest and size of the game ZIP; install, play, repair, return to the previous version; wrong signature, digest or older version refused.
- L06: tell the player to run `vc_redist.x64.exe` first, then the launcher, and to use the game ZIP if the launcher fails.
- L07: as J12, with the launcher.

The release address is fixed in the launcher (latest official GitHub release), so a real download test needs a publication, which needs its own owner decision.

## 7. Official Windows 1.0 only

All lines above without any deferral, plus W01 two PCs on one then two networks, W02 leave and return with #296 explained, W03 profile and rollback on the second PC (#254), W04 map balance from both sides, W05 visual approval (#293), W06 a written decision on each open item (#250, #253, #255, #262) and W07 final acceptance (#257).

## 8. Ask for the result

```powershell
& $python Tools\release\check_release_recipe.py template --level private-game | Set-Content -Encoding UTF8 "$proofs\evidence.json"
```

For each line, fill in `result` (`pass`, `fail` or `not_run`), `commit`, `zip_sha256` (empty for J02 and W06), `date` (YYYY-MM-DD), `environment` for `real` lines, and `proof` as `{"path": "file-in-this-folder", "sha256": "…"}`. Then:

```powershell
& $python Tools\release\check_release_recipe.py evidence "$proofs\evidence.json" --level private-game
```

Keep the ZIP, digests, `codes.txt`, logs, notes, `evidence.json` and the fallback version together, locally, until the next accepted version. Never commit them: they contain paths of the PC. Remove addresses, match codes, names and paths before sharing anything.

## 9. If something fails

| When | Do |
|---|---|
| Before the `.sha256` | Keep the output folder and log as evidence; fix in a new commit |
| After the `.sha256`, before handing over | Write `REFUSED.txt` with the reason beside the ZIP; do not hand it over |
| After handing over | Tell the recipient, have the game closed, reopen the old folder with the earlier profile backup |
| Broken launcher | Restore the previous version in the launcher, else use the game ZIP; keep `repair-backups` and `.damaged-*` |
| Microsoft reference refused | Keep the output; do not start the installer; take a trusted copy again |

No rollback deletes or overwrites a player profile.
