# Builds the downloadable Windows test build from a checkout that is exactly origin/main:
# package (Development), refuse private config or secrets in the paks, zip with the
# player notice and licences, start the extracted game once, run the packaged
# listen/restart test, write the SHA-256. It does not publish anything.
# Fetch origin/main first, then use an up-to-date clean checkout.
# Usage: powershell -ExecutionPolicy Bypass -File Tools\release\make_release.ps1
param([string]$Engine = "D:\UE_5.8", [string]$OutRoot = "D:\RIXE_Builds", [int]$LockTimeoutMin = 180)

$ErrorActionPreference = "Stop"
$repo = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$project = Join-Path $repo "fps.uproject"
. (Join-Path $repo "Tools\ue_lock.ps1")

function Fail([string]$message) { Write-Output "FAIL: $message"; exit 1 }

$dirty = git -C $repo status --porcelain --untracked-files=all
if ($LASTEXITCODE -ne 0) { Fail "could not verify checkout cleanliness" }
if ($dirty) { Fail "uncommitted files: use a clean release checkout" }
$head = git -C $repo rev-parse --verify HEAD
if ($LASTEXITCODE -ne 0) { Fail "could not resolve HEAD" }
$baseline = git -C $repo rev-parse --verify refs/remotes/origin/main
if ($LASTEXITCODE -ne 0 -or $head -ne $baseline) { Fail "HEAD is not the fetched origin/main" }
$python = "$Engine\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
if (-not (Test-Path -LiteralPath $python -PathType Leaf)) { Fail "Unreal Python not found: $python" }
$sha = (git -C $repo rev-parse --short=7 HEAD).Trim()
$work = Join-Path $OutRoot "pub-$sha"
$stage = Join-Path $work "Windows"
$buildLog = Join-Path $OutRoot "build-pub-$sha.log"
$zip = Join-Path $work "FRAYSHIFT-test-$sha-win64.zip"
if (Test-Path $work) { Fail "$work already exists" }
New-Item -ItemType Directory -Force $work | Out-Null

$common = (git -C $repo rev-parse --path-format=absolute --git-common-dir).Trim()
$shared = Join-Path (Split-Path $common -Parent) "Saved\RixeTeam"
New-Item -ItemType Directory -Force $shared | Out-Null
$lock = Join-Path $shared "ue.lock"
if (-not (Enter-UeLock $lock (Get-Date).AddMinutes($LockTimeoutMin))) { Fail "Unreal lock still held" }
try {
    # 1. Package
    $ErrorActionPreference = "Continue"
    & "$Engine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$project" -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$work" -unattended -nop4 *> $buildLog
    $exit = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
    if ($exit -ne 0 -or -not (Select-String -Path $buildLog -Pattern "BUILD SUCCESSFUL" -Quiet)) { Fail "packaging failed (exit $exit), see $buildLog" }

    # 2. Nothing private in the paks or beside them
    $forbidden = "(^|/|\\)(User[A-Za-z]*\.ini|[^/\\]*secret[^/\\]*|[^/\\]*\.eos\.json|\.env|[^/\\]*\.(pem|pfx|p12))(`"|$)"
    $paks = @(Get-ChildItem $stage -Recurse -File -Filter *.pak)
    if ($paks.Count -eq 0) { Fail "no staged pak files found" }
    $listed = foreach ($pak in $paks) {
        $pakOutput = & "$Engine\Engine\Binaries\Win64\UnrealPak.exe" $pak.FullName -List
        $pakExit = $LASTEXITCODE
        if ($pakExit -ne 0) { Fail "UnrealPak failed for $($pak.Name) (exit $pakExit)" }
        $entries = @($pakOutput | ForEach-Object { if ($_ -match 'Display: "([^"]+)"') { $Matches[1] } })
        if ($entries.Count -eq 0) { Fail "no recognized entries in $($pak.Name)" }
        $entries
    }
    if (($listed -match '(^|/)EOSSDK[^/]*\.dll$') -or (Get-ChildItem $stage -Recurse -File -Filter 'EOSSDK*.dll')) {
        Fail "unexpected Epic Online Services runtime in package"
    }
    $bad = @($listed | Where-Object { $_ -match $forbidden }) + @(Get-ChildItem $stage -Recurse -File | ForEach-Object FullName | Where-Object { $_ -match $forbidden })
    if ($bad.Count -gt 0) { Fail ("private files staged: " + ($bad -join ", ")) }
    Write-Output ("Config files in the paks: " + (@($listed | Where-Object { $_ -match "\.ini$" -and $_ -match "fps/Config" }) -join ", "))
}
finally { Exit-UeLock $lock }

# 3. Zip: the game, the player notice, the licences; no symbols, manifests or logs
$pack = Join-Path $work "zip-content"
robocopy $stage $pack /E /NFL /NDL /NJH /NJS /NP /XF *.pdb Manifest_*.txt /XD Saved | Out-Null
if ($LASTEXITCODE -ge 8) { Fail "copy failed" }
Copy-Item (Join-Path $repo "Tools\release\PLAYER_NOTICE.txt") (Join-Path $pack "README_FIRST.txt")
New-Item -ItemType Directory -Force (Join-Path $pack "licences") | Out-Null
foreach ($file in "LICENSE", "LICENSE-ARTWORK.md", "THIRD_PARTY_NOTICES.md") { Copy-Item (Join-Path $repo $file) (Join-Path $pack "licences") }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($pack, $zip, "Optimal", $false)
$hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()

# Check Windows paths and the archive layout before extracting it. Development
# previews use the ordinary check, not the Shipping-only layout switch.
$ErrorActionPreference = "Continue"
$zipCheck = & $python (Join-Path $repo "Tools\release\check_windows_zip.py") $zip --sha256 $hash
$zipExit = $LASTEXITCODE
$ErrorActionPreference = "Stop"
Write-Output $zipCheck
if ($zipExit -ne 0) { Fail "Windows ZIP preflight failed (exit $zipExit)" }

# 4. The extracted game starts and stays up, on the default map and on the second one
$clean = Join-Path $work "clean-start"
[System.IO.Compression.ZipFile]::ExtractToDirectory($zip, $clean)
foreach ($run in @(@("default", $null), @("depot", "/Game/Rixe/Maps/Lvl_RixeDepot"))) {
    $gameLog = Join-Path $work ("clean-start-" + $run[0] + ".log")
    $userDir = Join-Path $work ("profile-start-" + $run[0])
    $arguments = @($run[1], "-windowed", "-ResX=1280", "-ResY=720", "-abslog=`"$gameLog`"", "-UserDir=`"$userDir`"") | Where-Object { $_ }
    $game = Start-Process (Join-Path $clean "fps\Binaries\Win64\fps.exe") -PassThru -ArgumentList $arguments
    Start-Sleep -Seconds 75
    $alive = -not $game.HasExited
    if ($alive) { Stop-Process -Id $game.Id -Force; Start-Sleep -Seconds 5 }
    $errors = @(Select-String -Path $gameLog -Pattern "Fatal error|Accessed None|Blueprint Runtime Error|Failed to load map|Failed to load package|Can't find file")
    if (-not $alive -or $errors.Count -gt 0) { Fail "clean start ($($run[0])): alive=$alive, $($errors.Count) errors, see $gameLog" }
}

# 5. Host, client and two match restarts from the extracted ZIP (one PC, loopback)
$ErrorActionPreference = "Continue"
foreach ($map in "arena", "depot") {
    $netTest = & $python (Join-Path $repo "Tools\packaged_listen_restart_test.py") --build $clean --map $map --travels 2 --tag "pub${sha}_$map"
    $netExit = $LASTEXITCODE
    Write-Output ($netTest | Select-Object -First 1)
    Write-Output ($netTest | Select-Object -Last 3)
    if ($netExit -ne 0) { Fail "packaged network test failed on $map" }
}

# Write the public checksum only after every preparation and smoke-test gate passes.
$ErrorActionPreference = "Stop"
if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $hash) {
    Fail "archive changed after validation; no checksum published"
}
Set-Content -LiteralPath "$zip.sha256" ("{0}  {1}" -f $hash, (Split-Path $zip -Leaf)) -Encoding ascii

Write-Output ""
Write-Output "Release files for code $sha (one PC):"
Write-Output "- zip: $zip ($([Math]::Round((Get-Item $zip).Length / 1MB)) MB)"
Write-Output "- SHA-256: $hash"
Write-Output "- package, private-file check, ZIP preflight, clean start and listen/restart tests on both maps: passed"
exit 0
