# Check provenance in a Windows package

`Tools/validate_project.py` checks the source inventory and hashes. The release script's UnrealPak check looks for private files and EOS components; it does not compare the cooked project content with the redistribution manifest. The following diagnostic is read-only and does not change licence decisions or publish a build.

Start in the repository checkout for the exact source SHA of the candidate. Replace the three placeholders below. Use the SHA-256 from the candidate's trusted build record, not from the copy you are checking. This PowerShell example checks the ZIP before extraction, inventories every `.pak` from a new extraction of that ZIP, and passes each exact ZIP-relative path to the auditor. Allow space for the extracted build.

```powershell
$ErrorActionPreference = 'Stop'
$Zip = (Get-Item -LiteralPath 'D:\FRAYSHIFT\candidate.zip').FullName
$ExpectedSha = 'EXPECTED_64_HEX_DIGITS'
$PakTool = 'C:\UE_5.8\Engine\Binaries\Win64\UnrealPak.exe'
if (-not (Test-Path -LiteralPath $PakTool -PathType Leaf)) { throw 'UnrealPak not found' }
python Tools/release/check_windows_zip.py $Zip --sha256 $ExpectedSha
if ($LASTEXITCODE -ne 0) { throw 'ZIP preflight failed; do not extract' }

$Work = Join-Path (Split-Path -Parent $Zip) ('provenance-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $Work
$Extracted = Join-Path $Work 'extracted'
Expand-Archive -LiteralPath $Zip -DestinationPath $Extracted
$Paks = @(Get-ChildItem -LiteralPath $Extracted -Recurse -File -Force -Filter '*.pak' | Sort-Object FullName)
if ($Paks.Count -eq 0) { throw 'No .pak files; keep the candidate private' }
$AuditArgs = @('--manifest', 'ASSET_PROVENANCE_MANIFEST.json', '--archive', $Zip)
for ($i = 0; $i -lt $Paks.Count; $i++) {
    $Pak = $Paks[$i]
    $Member = $Pak.FullName.Substring($Extracted.Length + 1).Replace('\', '/')
    $Listing = Join-Path $Work ('pak-{0:D3}.txt' -f ($i + 1))
    & $PakTool $Pak.FullName -List | Out-File -LiteralPath $Listing -Encoding utf8
    if ($LASTEXITCODE -ne 0 -or (Get-Item -LiteralPath $Listing).Length -eq 0) {
        throw 'UnrealPak listing failed; keep the candidate private'
    }
    $AuditArgs += @('--archive-pak-list', $Member, $Listing)
}
$Report = Join-Path $Work 'provenance.json'
python Tools/release/audit_pak_provenance.py @AuditArgs | Out-File -LiteralPath $Report -Encoding utf8
$AuditExit = $LASTEXITCODE
if ((Get-FileHash -LiteralPath $Zip -Algorithm SHA256).Hash -ne $ExpectedSha) {
    throw 'ZIP changed; discard this report and repeat on the new candidate'
}
Write-Host "Audit exit: $AuditExit; local report: $Report"
```

Read the result below. Keep the report and its archive SHA-256 together and private. Plain `--pak-list` is still useful for standalone diagnostics and positive findings, but cannot satisfy ZIP coverage.

- **0:** The supplied lists contain recognizable project assets and no blocked or unlisted packages were found there. It is not approval to distribute. Check plugins, other files, notices and the accuracy and completeness of the listings independently.
- **1:** A package marked `BLOCKED_PENDING_VERIFICATION` appeared in the supplied lists, or a required notice is missing from the inspected ZIP. Keep the candidate private and ask the owner to resolve it. Do not edit the manifest to suppress the result.
- **2:** Inconclusive, for example missing ZIP member coverage, unknown packages, unreadable listings, no recognized packages or the presence of IoStore containers. A clean `.pak` list does not cover `.utoc`/`.ucas`. Inventory those containers with the matching UE version and compare their project package paths against the same manifest before deciding on redistribution. For a secondary read-only positive check, capture `retoc list --path candidate.utoc` and pass the listing with `--iostore-list`. A named match can flag a blocked asset, but the absence of matches is not clearance.

## UE 5.8 IoStore containers

Continue in the same PowerShell session, from the repository root. Use the matching UnrealPak executable to export each container of the extracted ZIP, then repeat the audit with both kinds of listing.

```powershell
$Lists = @()
foreach ($Container in Get-ChildItem -LiteralPath $Extracted -Recurse -File -Filter '*.utoc') {
    $Csv = Join-Path $Work ($Container.BaseName + '.csv')
    if (Test-Path -LiteralPath $Csv) { throw "Two containers have the same name" }
    & $PakTool "-ListContainer=$($Container.FullName)" "-Csv=$Csv"
    if ($LASTEXITCODE -ne 0) { throw "IoStore inventory failed" }
    $Lists += @('--iostore-csv', $Csv)
}
if (!$Lists.Count) { throw "No IoStore containers found" }
python Tools/release/audit_pak_provenance.py @AuditArgs @Lists
```

The CSV reader uses the Filename column and counts a package and its sidecars once. Engine files, shader libraries and unnamed chunks do not contribute to the project count. Compare the paths separately with the staging manifest. Keep the CSV files local. Any IoStore input keeps the result inconclusive (2) unless a blocked package or missing notice causes a failure (1).

## Evidence already checked

For the test.3 prerelease (withdrawn on 24 December 2026), the downloaded ZIP's SHA-256 matched the advertised checksum, all three licence/notice files under `licences/` were present and no standalone EOSSDK DLL appeared in the outer ZIP. The ZIP ships with a `.pak` **and** IoStore files. This outer ZIP check does not inventory the contents of the IoStore containers. The older bundled `README_FIRST.txt` mentions the EOS SDK despite the no-EOS description elsewhere in the notice; the current source notice has already removed that SDK claim. Do not overwrite the old release. Ensure any next candidate uses the current notice and compare it with the package actually built.

Run the portable tests with `python -m unittest discover -s Tools/release -p test_audit_pak_provenance.py -v`. The real Windows cooker and UnrealPak binaries are not exercised by these tests.
