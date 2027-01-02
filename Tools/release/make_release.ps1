# Builds the downloadable Windows test build from a checkout that is exactly origin/main:
# package, refuse private config or secrets in the paks, zip with the player notice and
# licences, check the ZIP, start the extracted game, run the packaged listen/restart test on
# it, and only then write the SHA-256. It does not publish anything.
# Fetch origin/main first, then use an up-to-date checkout without any uncommitted file.
# -Config Shipping makes a private Shipping candidate: Shipping has no log, no console and
# no map on the command line, so only "starts and stays up" is checked here; the host and
# client match must then be played by hand.
# -Repo packages another checkout than the one this script is in.
# Usage: powershell -ExecutionPolicy Bypass -File Tools\release\make_release.ps1 [-Config Shipping -RuntimeInstaller Separate]
param([string]$Engine = "D:\UE_5.8", [string]$OutRoot = "D:\RIXE_Builds", [int]$LockTimeoutMin = 180,
    [ValidateSet("Development", "Shipping")][string]$Config = "Development", [string]$Repo = "",
    [ValidateSet("Bundled", "Separate")][string]$RuntimeInstaller = "")

$ErrorActionPreference = "Stop"
$repo = if ($Repo) { (Resolve-Path $Repo).Path } else { Split-Path (Split-Path $PSScriptRoot -Parent) -Parent }
$shipping = $Config -eq "Shipping"
function Fail([string]$message) { Write-Output "FAIL: $message"; exit 1 }
if ($shipping -and -not $RuntimeInstaller) { Fail "Shipping requires -RuntimeInstaller Bundled or Separate" }
if (-not $shipping -and $RuntimeInstaller) { Fail "RuntimeInstaller is only for Shipping" }
$runtimeMode = if ($shipping) { $RuntimeInstaller.ToLowerInvariant() } else { "bundled" }
$kind = if ($shipping -and $runtimeMode -eq "separate") { "shipping-separate" } elseif ($shipping) { "shipping" } else { "test" }
$exe = if ($shipping) { "fps\Binaries\Win64\fps-Win64-Shipping.exe" } else { "fps\Binaries\Win64\fps.exe" }
# Microsoft's Visual C++ runtime installers: the launcher fps.exe offers them when the runtime is missing.
$extra = @(if ($shipping -and $runtimeMode -eq "bundled") { "-prereqs" })
$project = Join-Path $repo "fps.uproject"
. (Join-Path $repo "Tools\ue_lock.ps1")

# The archive also takes the notice, the licences and the checks from the checkout, so all of it must be clean.
$dirty = git -C $repo status --porcelain --untracked-files=all
if ($LASTEXITCODE -ne 0) { Fail "could not verify checkout cleanliness" }
if ($dirty) { Fail "uncommitted files: use a clean release checkout" }
$head = git -C $repo rev-parse --verify HEAD
if ($LASTEXITCODE -ne 0) { Fail "could not resolve HEAD" }
$baseline = git -C $repo rev-parse --verify refs/remotes/origin/main
if ($LASTEXITCODE -ne 0 -or $head -ne $baseline) { Fail "HEAD is not the fetched origin/main" }

# The initial check pins an exact commit, not just its short name. The Unreal lock does
# not lock Git: a checkout can change while we wait or while we build/read release files.
# Refuse a detected change at each boundary, including before attesting the final ZIP.
# This is not a continuous filesystem snapshot (changes reverted between checks are not proven absent).
function Assert-ReleaseCheckout([string]$point) {
    $currentHead = git -C $repo rev-parse --verify HEAD
    if ($LASTEXITCODE -ne 0 -or $currentHead -ne $head) { Fail "checkout HEAD changed at $point; discard this release attempt" }
    $currentBaseline = git -C $repo rev-parse --verify refs/remotes/origin/main
    if ($LASTEXITCODE -ne 0 -or $currentBaseline -ne $baseline) { Fail "fetched origin/main changed at $point; discard this release attempt" }
    $currentDirty = git -C $repo status --porcelain --untracked-files=all
    if ($LASTEXITCODE -ne 0) { Fail "could not verify checkout cleanliness at $point" }
    if ($currentDirty) { Fail "uncommitted files at $point; discard this release attempt" }
}
$python = "$Engine\Engine\Binaries\ThirdParty\Python3\Win64\python.exe"
if (-not (Test-Path -LiteralPath $python -PathType Leaf)) { Fail "Unreal Python not found: $python" }
$sha = (git -C $repo rev-parse --short=7 $head).Trim()
if ($LASTEXITCODE -ne 0 -or -not $sha) { Fail "could not abbreviate the pinned commit" }
$name = if ($shipping -and $runtimeMode -eq "separate") { "ship-$sha-separate" } elseif ($shipping) { "ship-$sha" } else { "pub-$sha" }
$work = Join-Path $OutRoot $name
$stage = Join-Path $work "Windows"
$buildLog = Join-Path $OutRoot "build-$name.log"
$zip = Join-Path $work "FRAYSHIFT-$kind-$sha-win64.zip"
if (Test-Path $work) { Fail "$work already exists" }
New-Item -ItemType Directory -Force $work | Out-Null

$common = (git -C $repo rev-parse --path-format=absolute --git-common-dir).Trim()
$shared = Join-Path (Split-Path $common -Parent) "Saved\RixeTeam"
New-Item -ItemType Directory -Force $shared | Out-Null
$lock = Join-Path $shared "ue.lock"
if (-not (Enter-UeLock $lock (Get-Date).AddMinutes($LockTimeoutMin))) { Fail "Unreal lock still held" }
try {
    Assert-ReleaseCheckout "after Unreal lock"
    # 1. Package
    $ErrorActionPreference = "Continue"
    & "$Engine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$project" -platform=Win64 "-clientconfig=$Config" -build -cook -stage -pak -archive "-archivedirectory=$work" $extra -unattended -nop4 *> $buildLog
    $exit = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
    if ($exit -ne 0 -or -not (Select-String -Path $buildLog -Pattern "BUILD SUCCESSFUL" -Quiet)) { Fail "packaging failed (exit $exit), see $buildLog" }
    Assert-ReleaseCheckout "after packaging"

    # 2. Nothing private in the paks or beside them
    $forbidden = "(^|/|\\)(User[A-Za-z]*\.ini|[^/\\]*secret[^/\\]*|[^/\\]*\.eos\.json|\.env|[^/\\]*\.(pem|pfx|p12))(`"|$)"
    $paks = @(Get-ChildItem $stage -Recurse -File -Filter *.pak)
    if ($paks.Count -eq 0) { Fail "no staged pak files found" }
    $listed = @()
    foreach ($pak in $paks) {
        $pakOutput = & "$Engine\Engine\Binaries\Win64\UnrealPak.exe" $pak.FullName -List
        $pakExit = $LASTEXITCODE
        if ($pakExit -ne 0) { Fail "UnrealPak failed for $($pak.Name) (exit $pakExit)" }
        $entries = @($pakOutput | ForEach-Object { if ($_ -match 'Display: "([^"]+)"') { $Matches[1] } })
        if ($entries.Count -eq 0) { Fail "no recognized entries in $($pak.Name)" }
        $listed += $entries
    }
    if (($listed -match '(^|/)EOSSDK[^/]*\.dll$') -or (Get-ChildItem $stage -Recurse -File -Filter 'EOSSDK*.dll')) {
        Fail "unexpected Epic Online Services runtime in package"
    }
    $bad = @($listed | Where-Object { $_ -match $forbidden }) + @(Get-ChildItem $stage -Recurse -File | ForEach-Object FullName | Where-Object { $_ -match $forbidden })
    if ($bad.Count -gt 0) { Fail ("private files staged: " + ($bad -join ", ")) }
    Write-Output ("Config files in the paks: " + (@($listed | Where-Object { $_ -match "\.ini$" -and $_ -match "fps/Config" }) -join ", "))
}
finally { Exit-UeLock $lock }

# 3. Zip: the game, the player notice, the licences; no symbols, manifests or logs. Microsoft asks
# not to ship the Direct3D debug layer (d3d12SDKLayers.dll); the game does not need it. The game is
# for x64 only, so the Visual C++ installer for arm64 is left out.
$pack = Join-Path $work "zip-content"
robocopy $stage $pack /E /NFL /NDL /NJH /NJS /NP /XF *.pdb Manifest_*.txt d3d12SDKLayers.dll vc_redist.arm64.exe /XD Saved | Out-Null
if ($LASTEXITCODE -ge 8) { Fail "copy failed" }
$notice = Get-Content (Join-Path $repo "Tools\release\PLAYER_NOTICE.txt") -Raw
if ($notice -notmatch "Development configuration") { Fail "the player notice no longer names its configuration" }
Set-Content (Join-Path $pack "README_FIRST.txt") $notice.Replace("Development configuration", "$Config configuration") -NoNewline -Encoding ascii
New-Item -ItemType Directory -Force (Join-Path $pack "licences") | Out-Null
foreach ($file in "LICENSE", "LICENSE-ARTWORK.md", "THIRD_PARTY_NOTICES.md") { Copy-Item (Join-Path $repo $file) (Join-Path $pack "licences") }
# The licence text of every third-party part that is linked or shipped; an unknown part stops the release.
$linker = Join-Path $repo ("Intermediate\Build\Win64\x64\fps\$Config\" + (Split-Path $exe -Leaf) + ".rsp")
$ErrorActionPreference = "Continue"
& $python (Join-Path $repo "Tools\release\collect_third_party_licences.py") --engine "$Engine\Engine" --package $pack --linker-file $linker --out (Join-Path $pack "licences\third-party")
$licenceExit = $LASTEXITCODE
$ErrorActionPreference = "Stop"
if ($licenceExit -ne 0) { Fail "third-party licence texts are not complete" }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($pack, $zip, "Optimal", $false)
$hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()

if (-not (Test-Path (Join-Path $pack $exe))) { Fail "$exe is not in the package" }
if ($shipping -and $runtimeMode -eq "bundled" -and -not (Test-Path (Join-Path $pack "Engine\Extras\Redist\en-us\vc_redist.x64.exe"))) { Fail "the Visual C++ runtime installer is not in the package" }
# Windows paths and layout of the archive, before anything is extracted from it.
$layout = @(if ($shipping) { "--require-shipping-layout"; "--runtime-installer"; $runtimeMode })
$ErrorActionPreference = "Continue"
$zipCheck = & $python (Join-Path $repo "Tools\release\check_windows_zip.py") $zip --sha256 $hash $layout
$zipExit = $LASTEXITCODE
$ErrorActionPreference = "Stop"
Write-Output $zipCheck
if ($zipExit -ne 0) { Fail "Windows ZIP preflight failed (exit $zipExit)" }

# Shipping only: the contents of this exact ZIP, then the proof that its Visual C++ installer is Microsoft's.
# The reference is the engine's own copy, never the one of the ZIP; the version must be approved in
# verify_runtime_installer.py. The exit code is 1 until the check answers: one that cannot start has failed.
# The evidence stays in the output folder. check_release_recipe.py expects this block word for word.
if ($shipping) {
    $reference = "$Engine\Engine\Extras\Redist\en-us\vc_redist.x64.exe"
    if (-not (Test-Path -LiteralPath $reference -PathType Leaf)) { Fail "Microsoft reference installer not found in the engine: $reference" }
    $proofKind = if ($runtimeMode -eq "separate") { "game-separate" } else { "game" }
    $about = @("zip: $zip", "zip sha256: $hash", "runtime mode: $runtimeMode", "reference: $reference")
    $ErrorActionPreference = "Continue"
    $global:LASTEXITCODE = 1
    $contents = @(& $python -B (Join-Path $repo "Tools\release\verify_release_contents.py") $zip --sha256 $hash --repo $repo --kind game --runtime-installer $reference --runtime-mode $runtimeMode 2>&1 | ForEach-Object { "$_" })
    $contentsExit = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
    $about + $contents + "exit code: $contentsExit" | Out-File (Join-Path $work "verify-release-contents.log") -Encoding utf8
    Write-Output $contents
    if ($contentsExit -ne 0 -or -not ($contents -cmatch "^PASS: ") -or ($contents -cmatch "^WARNING: ")) { Fail "ZIP contents check failed (exit $contentsExit), see $work\verify-release-contents.log" }
    $ErrorActionPreference = "Continue"
    $global:LASTEXITCODE = 1
    $installer = @(& $python -B (Join-Path $repo "Tools\release\verify_runtime_installer.py") $zip --sha256 $hash --reference $reference --kind $proofKind 2>&1 | ForEach-Object { "$_" })
    $installerExit = $LASTEXITCODE
    $ErrorActionPreference = "Stop"
    $about + $installer + "exit code: $installerExit" | Out-File (Join-Path $work "verify-runtime-installer.log") -Encoding utf8
    Write-Output $installer
    if ($installerExit -ne 0 -or -not ($installer -cmatch "^PROVEN: ")) { Fail "Microsoft runtime installer not proven (exit $installerExit), see $work\verify-runtime-installer.log" }
}

# Every asset of the paks and containers must be cleared in the provenance manifest. The listings are
# made from the staged files; the audit compares the containers with those of the ZIP.
$lists = Join-Path $work "provenance"
New-Item -ItemType Directory -Force $lists | Out-Null
$auditArguments = @("--unrealpak", "$Engine\Engine\Binaries\Win64\UnrealPak.exe")
$packages = @(Get-ChildItem $pack -Recurse -File | Where-Object { $_.Extension -in ".pak", ".utoc" })
for ($i = 0; $i -lt $packages.Count; $i++) {
    $file = $packages[$i]
    $member = $file.FullName.Substring($pack.Length + 1).Replace("\", "/")
    $list = Join-Path $lists ("{0:D2}-{1}.txt" -f $i, $file.Name)
    if ($file.Extension -eq ".pak") {
        & "$Engine\Engine\Binaries\Win64\UnrealPak.exe" $file.FullName -List | Out-File $list -Encoding utf8
        $auditArguments += @("--archive-pak-list", $member, $list)
    }
    else {
        & "$Engine\Engine\Binaries\Win64\UnrealPak.exe" "-ListContainer=$($file.FullName)" "-csv=$list" | Out-Null
        $auditArguments += @("--archive-iostore-csv", $member, $list)
    }
    if ($LASTEXITCODE -ne 0) { Fail "could not list $member" }
}
$ErrorActionPreference = "Continue"
& $python (Join-Path $repo "Tools\release\audit_pak_provenance.py") --manifest (Join-Path $repo "ASSET_PROVENANCE_MANIFEST.json") --archive $zip $auditArguments | Out-File (Join-Path $lists "report.json") -Encoding utf8
$auditExit = $LASTEXITCODE
$ErrorActionPreference = "Stop"
if ($auditExit -ne 0) { Fail "asset provenance audit is not clear (exit $auditExit), see $lists" }

# The public checksum is written only after every gate has passed.
function Write-Checksum {
    if ((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash -ne $hash) { Fail "archive changed after validation; no checksum written" }
    Assert-ReleaseCheckout "before checksum"
    # LF only: "sha256sum -c" takes a carriage return for a part of the file name.
    [System.IO.File]::WriteAllText("$zip.sha256", ("{0}  {1}`n" -f $hash, (Split-Path $zip -Leaf)), [System.Text.Encoding]::ASCII)
}

# 4. The extracted game starts and stays up, on the default map and on the second one
$clean = Join-Path $work "clean-start"
[System.IO.Compression.ZipFile]::ExtractToDirectory($zip, $clean)
$runs = @(, @("default", $null))
if (-not $shipping) { $runs += , @("depot", "/Game/Rixe/Maps/Lvl_RixeDepot") }
foreach ($run in $runs) {
    $gameLog = Join-Path $work ("clean-start-" + $run[0] + ".log")
    # A new profile for each start: the real one of this PC (Shipping) and the extracted folder stay untouched.
    $userDir = Join-Path $work ("clean-start-profile-" + $run[0])
    $arguments = @($run[1], "-windowed", "-ResX=1280", "-ResY=720", "-abslog=`"$gameLog`"", "-UserDir=`"$userDir`"") | Where-Object { $_ }
    $game = Start-Process (Join-Path $clean $exe) -PassThru -ArgumentList $arguments
    Start-Sleep -Seconds 75
    $alive = -not $game.HasExited
    if ($alive) { Stop-Process -Id $game.Id -Force; Start-Sleep -Seconds 5 }
    $errors = @(if (-not $shipping) { Select-String -Path $gameLog -Pattern "Fatal error|Accessed None|Blueprint Runtime Error|Failed to load map|Failed to load package|Can't find file" })
    if (-not $alive -or $errors.Count -gt 0) { Fail "clean start ($($run[0])): alive=$alive, $($errors.Count) errors, see $gameLog" }
}

# 5. Host, client and two match restarts on the extracted ZIP (one PC, loopback)
if ($shipping) {
    Write-Checksum
    Write-Output "Private Shipping candidate for code $sha (one PC):"
    Write-Output "- zip: $zip ($([Math]::Round((Get-Item $zip).Length / 1MB)) MB)"
    Write-Output "- SHA-256: $hash"
    Write-Output "- Microsoft runtime delivery: $runtimeMode (no installer was started)"
    Write-Output "- package, private-file check, ZIP preflight, ZIP contents check, Microsoft runtime installer proof, asset provenance audit and clean start on the default map: passed"
    Write-Output "- evidence: $work\verify-release-contents.log, $work\verify-runtime-installer.log"
    Write-Output "- NOT RUN: log check, second map, host/client match and restart (play them by hand)"
    exit 0
}
$ErrorActionPreference = "Continue"
foreach ($map in "arena", "depot") {
    $netTest = & $python (Join-Path $repo "Tools\packaged_listen_restart_test.py") --build $clean --map $map --travels 2 --tag "pub${sha}_$map"
    $netExit = $LASTEXITCODE
    Write-Output ($netTest | Select-Object -First 1)
    Write-Output ($netTest | Select-Object -Last 3)
    if ($netExit -ne 0) { Fail "packaged network test failed on $map" }
}
$ErrorActionPreference = "Stop"
Write-Checksum

Write-Output ""
Write-Output "Release files for code $sha (one PC):"
Write-Output "- zip: $zip ($([Math]::Round((Get-Item $zip).Length / 1MB)) MB)"
Write-Output "- SHA-256: $hash"
Write-Output "- package, private-file check, ZIP preflight, asset provenance audit, clean start and listen/restart tests on both maps: passed"
exit 0
