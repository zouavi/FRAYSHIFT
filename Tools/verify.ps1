# Runs the local evidence required by CLAUDE.md sections 4-5 for one checkout:
# editor build, RIXE automation tests, CompileAllBlueprints. Takes the shared
# Unreal lock so parallel sessions never run two Unreal processes at once, and
# prints a block to paste into the PR body. Exit code 0 only if every step passed.
# Usage: powershell -ExecutionPolicy Bypass -File Tools\verify.ps1 [-Tests RIXE] [-SkipBlueprints]
param([string]$Engine = "D:\UE_5.8", [string]$Tests = "RIXE", [switch]$SkipBlueprints,
      [int]$LockTimeoutMin = 90)

$ErrorActionPreference = "Stop"
$repo = Split-Path $PSScriptRoot -Parent
$project = Join-Path $repo "fps.uproject"
# The lock lives in the main checkout, shared by every worktree.
$common = (git -C $repo rev-parse --path-format=absolute --git-common-dir).Trim()
$shared = Join-Path (Split-Path $common -Parent) "Saved\RixeTeam"
$lock = Join-Path $shared "ue.lock"
# Outside the repository: Saved/ is not readable by Claude sessions.
$logs = Join-Path $env:TEMP ("rixe-verify\" + (Split-Path $repo -Leaf))
New-Item -ItemType Directory -Force $shared, $logs | Out-Null

. (Join-Path $PSScriptRoot "ue_lock.ps1")
$deadline = (Get-Date).AddMinutes($LockTimeoutMin)
if (-not (Enter-UeLock $lock $deadline)) { Write-Output "FAIL: Unreal lock still held: $lock"; exit 2 }

# Sessions that do not use the lock: wait for their headless editor to exit too (RAM).
while (Get-Process UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
    if ((Get-Date) -gt $deadline) { Exit-UeLock $lock; Write-Output "FAIL: another UnrealEditor-Cmd is still running"; exit 2 }
    Start-Sleep -Seconds 20
}

# Windows PowerShell turns redirected native stderr into terminating errors under "Stop".
$ErrorActionPreference = "Continue"
$results = [ordered]@{}
try {
    $build = Join-Path $logs "build.log"
    & "$Engine\Engine\Build\BatchFiles\Build.bat" fpsEditor Win64 Development "-Project=$project" -WaitMutex *> $build
    if ($LASTEXITCODE -ne 0) {
        $results["Build fpsEditor"] = "FAILED (see $build)"
        Select-String -Path $build -Pattern "error [A-Z]*\d+|: error:|fatal error" | Select-Object -First 15 | ForEach-Object { Write-Output $_.Line }
    }
    else {
        $results["Build fpsEditor"] = "Succeeded"
        # The packaged game is a second target: editor-only code compiles above and fails here.
        $gameBuild = Join-Path $logs "build-game.log"
        & "$Engine\Engine\Build\BatchFiles\Build.bat" fps Win64 Development "-Project=$project" -WaitMutex *> $gameBuild
        if ($LASTEXITCODE -ne 0) {
            $results["Build fps (game)"] = "FAILED (see $gameBuild)"
            Select-String -Path $gameBuild -Pattern "error [A-Z]*\d+|: error:|fatal error" | Select-Object -First 15 | ForEach-Object { Write-Output $_.Line }
        }
        else { $results["Build fps (game)"] = "Succeeded" }
        $editor = "$Engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"

        $testLog = Join-Path $logs "tests.log"
        Remove-Item $testLog -ErrorAction SilentlyContinue
        & $editor $project "-ExecCmds=`"Automation RunTests $Tests; Quit`"" "-testexit=`"Automation Test Queue Empty`"" -unattended -nullrhi -nop4 -nosplash "-abslog=`"$testLog`"" | Out-Null
        $done = @(Select-String -Path $testLog -Pattern "Test Completed\. Result=\{(\w+)\}.*Path=\{([^}]*)\}")
        $failed = @($done | Where-Object { $_.Matches[0].Groups[1].Value -ne "Success" })
        foreach ($f in $failed) { Write-Output "FAILED TEST: $($f.Matches[0].Groups[2].Value)" }
        if ($failed.Count -gt 0) { Select-String -Path $testLog -Pattern "LogAutomationController: Error" | Select-Object -First 15 | ForEach-Object { Write-Output $_.Line } }
        $status = "$($done.Count - $failed.Count)/$($done.Count) success"
        if ($done.Count -eq 0 -or $failed.Count -gt 0) { $status = "FAILED $status (see $testLog)" }
        $results["Automation RunTests $Tests"] = $status

        if (-not $SkipBlueprints) {
            $bpLog = Join-Path $logs "blueprints.log"
            Remove-Item $bpLog -ErrorAction SilentlyContinue
            & $editor $project -run=CompileAllBlueprints -unattended -nullrhi -nop4 -nosplash "-abslog=`"$bpLog`"" | Out-Null
            $exit = $LASTEXITCODE
            $summary = Select-String -Path $bpLog -Pattern "Compiling Completed with (\d+) errors and (\d+) warnings and (\d+) blueprints that failed to load" | Select-Object -Last 1
            if ($null -eq $summary) { $results["CompileAllBlueprints"] = "FAILED (no summary, exit $exit, see $bpLog)" }
            else {
                $g = $summary.Matches[0].Groups
                $text = "$($g[1].Value) errors, $($g[2].Value) warnings, $($g[3].Value) failed to load"
                if ([int]$g[1].Value -gt 0 -or [int]$g[3].Value -gt 0) { $text = "FAILED $text (see $bpLog)" }
                $results["CompileAllBlueprints"] = $text
            }
        }
    }
}
finally { Exit-UeLock $lock }

$sha = (git -C $repo rev-parse --short HEAD).Trim()
if (git -C $repo status --porcelain -- Source Content Config fps.uproject) { $sha = "$sha + uncommitted changes" }
$version = Get-Content "$Engine\Engine\Build\Build.version" -Raw | ConvertFrom-Json
Write-Output ""
Write-Output "Evidence (code $sha, UE $($version.MajorVersion).$($version.MinorVersion).$($version.PatchVersion), one PC):"
foreach ($key in $results.Keys) { Write-Output "- ${key}: $($results[$key])" }
if (@($results.Values | Where-Object { $_ -like "FAILED*" }).Count -gt 0) { exit 1 }
exit 0
