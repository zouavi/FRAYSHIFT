# Packages the current commit for the tests of Tools/packaged_suite.py. NEVER publish the result: the test
# commands "aim" and "hurt" work in it. They are turned on by a definition given to the build only, so no source file
# changes and the editor is not compiled again. Do not edit the "#define" line of RixeTestCommands.cpp instead: the
# editor target is then compiled and linked again too, with the test commands in it.
# Usage: powershell -ExecutionPolicy Bypass -File Tools\package_test_build.ps1 [-Out D:\RIXE_Builds] [-NoUBA]
# Result: <Out>\dev-<commit>-aim\Windows
param([string]$Engine = "D:\UE_5.8", [string]$Out = "D:\RIXE_Builds", [switch]$NoUBA, [int]$LockTimeoutMin = 60)

$repo = Split-Path $PSScriptRoot -Parent
if (git -C $repo status --porcelain --untracked-files=no) { "FAIL: commit the local changes first"; exit 4 }
$sha = (git -C $repo rev-parse --short=8 HEAD).Trim()
$target = Join-Path $Out "dev-$sha-aim"
if (Test-Path $target) { "FAIL: $target already exists"; exit 5 }

# Same lock as verify.ps1: one Unreal process at a time for every worktree.
$common = (git -C $repo rev-parse --path-format=absolute --git-common-dir).Trim()
$lock = Join-Path (Split-Path $common -Parent) "Saved\RixeTeam\ue.lock"
New-Item -ItemType Directory -Force (Split-Path $lock -Parent) | Out-Null
. (Join-Path $PSScriptRoot "ue_lock.ps1")
if (-not (Enter-UeLock $lock (Get-Date).AddMinutes($LockTimeoutMin))) { "FAIL: Unreal lock still held: $lock"; exit 2 }

$code = 1
$start = Get-Date
try {
    $ubt = "-ProjectDefine:RIXE_TEST_AIM=1"
    if ($NoUBA) { $ubt = "-NoUBA $ubt" }
    $uat = @("BuildCookRun", "-project=$repo\fps.uproject", "-platform=Win64", "-clientconfig=Development",
             "-build", "-cook", "-stage", "-pak", "-archive", "-archivedirectory=$target",
             "-unattended", "-nop4", "-utf8output", "-ubtargs=$ubt")
    & "$Engine\Engine\Build\BatchFiles\RunUAT.bat" @uat
    $code = $LASTEXITCODE
}
finally {
    Exit-UeLock $lock
}
"Package: {0} ({1:N0} s, exit {2}), test build, never publish" -f $target, ((Get-Date) - $start).TotalSeconds, $code
exit $code
