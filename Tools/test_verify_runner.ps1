# Portable PowerShell regression test: mocks UnrealEditor-Cmd; no Unreal installation needed.
param([string]$Source = (Join-Path $PSScriptRoot "verify.ps1"))
$ErrorActionPreference = 'Stop'
$tokens = $null
$errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile($Source, [ref]$tokens, [ref]$errors)
if ($errors.Count) { throw ($errors | Out-String) }
$lines = Get-Content -LiteralPath $Source
$start = [Array]::FindIndex($lines, [Predicate[string]]{ param($line) $line.Contains('# Pass one raw command line') })
$end = [Array]::FindIndex($lines, [Predicate[string]]{ param($line) $line.Contains('if (-not $SkipBlueprints)') })
if ($start -lt 0 -or $end -le $start) { throw 'Automation stage not found' }
$stage = [scriptblock]::Create(($lines[$start..($end-1)] -join "`n"))
$bpIf = $ast.Find({
    param($node)
    $node -is [System.Management.Automation.Language.IfStatementAst] -and
        $node.Clauses[0].Item1.Extent.Text -eq '-not $SkipBlueprints'
}, $true)
if ($null -eq $bpIf) { throw 'Blueprint stage not found' }
$bpStage = [scriptblock]::Create($bpIf.Extent.Text)
$SkipBlueprints = $false

$project = 'D:\Project Path\fps.uproject'
$editor = 'D:\Engine Path\UnrealEditor-Cmd.exe'
$Tests = 'RIXE.GraphicsPresets'
$testLog = Join-Path ([IO.Path]::GetTempPath()) "RIXE verify-$PID.log"
$logs = Join-Path ([IO.Path]::GetTempPath()) "RIXE blueprint verify-$PID"
$null = New-Item -Path $logs -ItemType Directory -Force
$bpMockLog = Join-Path $logs "blueprints.log"

function Start-Process {
    param([string]$FilePath, [string]$ArgumentList, [switch]$Wait, [switch]$PassThru, [switch]$NoNewWindow)
    if ($FilePath -ne $editor -or !$Wait -or !$PassThru -or !$NoNewWindow) { throw 'Bad process invocation' }
    if ($case.Blueprints) {
        $expected = '"{0}" -run=CompileAllBlueprints -unattended -nullrhi -nop4 -nosplash -abslog="{1}"' -f $project, $bpMockLog
        if ($case.WritesLog) {
            "Compiling Completed with $($case.Errors) errors and 0 warnings and $($case.FailedLoads) blueprints that failed to load" | Set-Content -LiteralPath $bpMockLog
        }
    }
    else {
        $expected = '"{0}" -ExecCmds="Automation RunTests {1}; Quit" -testexit="Automation Test Queue Empty" -unattended -nullrhi -nop4 -nosplash -abslog="{2}"' -f $project, $Tests, $testLog
        if ($case.WritesLog) {
            "Test Completed. Result={$($case.Result)} Path={RIXE.GraphicsPresets.Example}" | Set-Content -LiteralPath $testLog
        }
    }
    if ($ArgumentList -cne $expected) { throw "Bad command line: $ArgumentList" }
    if ($case.Launches) { [pscustomobject]@{ ExitCode = $case.Exit } }
}
try {
    foreach ($case in @(
        @{ Name='success'; Launches=$true; WritesLog=$true; Result='Success'; Exit=0; ExpectPass=$true }
        @{ Name='process crashed after a success'; Launches=$true; WritesLog=$true; Result='Success'; Exit=1; ExpectPass=$false }
        @{ Name='failed test'; Launches=$true; WritesLog=$true; Result='Fail'; Exit=0; ExpectPass=$false }
        @{ Name='missing log'; Launches=$true; WritesLog=$false; Exit=0; ExpectPass=$false }
        @{ Name='failed launch'; Launches=$false; WritesLog=$false; ExpectPass=$false }
    )) {
        Remove-Item -LiteralPath $testLog -ErrorAction SilentlyContinue
        $results = [ordered]@{}
        & $stage | Out-Null
        $status = $results["Automation RunTests $Tests"]
        if (!$status -or (($status -notlike 'FAILED*') -ne $case.ExpectPass)) {
            throw "$($case.Name): unexpected status '$status'"
        }
        "OK $($case.Name): $status"
    }
    foreach ($case in @(
        @{ Name='Blueprint success'; Blueprints=$true; Launches=$true; WritesLog=$true; Errors=0; FailedLoads=0; Exit=0; ExpectPass=$true }
        @{ Name='Blueprint process exited with error after a clean summary'; Blueprints=$true; Launches=$true; WritesLog=$true; Errors=0; FailedLoads=0; Exit=1; ExpectPass=$false }
        @{ Name='Blueprint failed loads'; Blueprints=$true; Launches=$true; WritesLog=$true; Errors=0; FailedLoads=1; Exit=0; ExpectPass=$false }
        @{ Name='Blueprint missing log'; Blueprints=$true; Launches=$true; WritesLog=$false; Exit=0; ExpectPass=$false }
    )) {
        $results = [ordered]@{}
        & $bpStage | Out-Null
        $status = $results["CompileAllBlueprints"]
        if (!$status -or (($status -notlike 'FAILED*') -ne $case.ExpectPass)) {
            throw "$($case.Name): unexpected status '$status'"
        }
        "OK $($case.Name): $status"
    }
} finally {
    Remove-Item -LiteralPath $testLog -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $logs -Recurse -ErrorAction SilentlyContinue
}
