# Field notes: verified pitfalls on this PC and repo

Read once before building, testing or shipping. Add a line when a new pitfall costs more than a few minutes.

## Tools
- `gh`: `"C:/Program Files/GitHub CLI/gh.exe"`, always with `-R zouavi/FRAYSHIFT` (the git remote still shows the old owner name).
- Python is only a Store stub: use `D:/UE_5.8/Engine/Binaries/ThirdParty/Python3/Win64/python.exe` (no numpy/PIL: `validate_project.py` runs all static checks, including the manifest, and skips only the generator smoke tests). Run it before pushing.

## Build and test
- This PC is the slow part, not the model: 4-core CPU and the repo and engine on a 5400 rpm hard disk, so builds wait on the disk (a verification takes 10-15 min). Run at most two building lanes, group related small items into one PR, and never start a second Unreal process.
- One command for the PR evidence (build, `RIXE.*` tests, CompileAllBlueprints, under the Unreal lock): `powershell -NoProfile -ExecutionPolicy Bypass -File Tools/verify.ps1` in the background. Do not take the lock yourself around it. Logs: `%TEMP%\rixe-verify\<worktree>`.
- Never name a shell variable `TMP` or `TEMP` around `Build.bat`: it loops forever on "already running".
- Run `Build.bat` / RunUAT from PowerShell with full paths. A full editor build can take 20-40 min when RAM is nearly full: run it in the background.
- A new module dependency needs a full build (Live Coding fails at link). Keep Live Coding edits to `.cpp` files.
- Stop PIE before compiling a Blueprint; save right after each successful compile.
- Automation tests: `UnrealEditor-Cmd <uproject> -ExecCmds="Automation RunTests RIXE; Quit" -unattended -nullrhi -nop4 -abslog=<file>`; check the log for failures, not only the exit code.
- Git Bash rewrites a leading `/Game/...` argument: append `?listen` or set `MSYS_NO_PATHCONV=1`.
- `ECVF_Cheat` console variables are refused from ini files; test-only CVars use `ECVF_Default` inside `#if !UE_BUILD_SHIPPING`.
- A new worktree compiles shaders for 10+ min on its first rendering run; use `-RenderOffscreen` so no window covers the owner's screen.
- RIXE weapons are local non-replicated actors: `HasAuthority` is true on clients for them; gate server work with `IsServer`.

## Git and CI
- Never `git stash` (shared by all worktrees), never force-push.
- Gitleaks scans all refs and history: a random-looking hex constant near "Key" or "Secret" fails it for good. Use dull test values such as `0x42`.
- Any `Content/*.uasset|.umap` change needs its `ASSET_PROVENANCE_MANIFEST.json` entry (git blob sha, bytes, classification, `asset_count`); entries sorted by path, 2-space JSON, LF.
- Do not open or edit PRs through the GitHub connector: it shows a form the owner may not see. Use `gh pr create --body-file`.

## Merge flow (one PR at a time)
1. `gh pr update-branch <n>` (strict required check).
2. Wait for CI: `gh event listen --resource <PR url> --event com.github.pull_request.check_suite.status.changed.v1 --count 1 --timeout 60s`, then `gh pr checks <n> --required`.
3. `gh pr merge <n> --squash --match-head-commit <sha> --body-file <message ending with the attribution line>`.
4. Verify CI on `main` and `main` == `jeu-unreal` (the mirror lags about a minute).
