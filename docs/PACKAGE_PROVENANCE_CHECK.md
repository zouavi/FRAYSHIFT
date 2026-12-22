# Check provenance in a Windows package

`Tools/validate_project.py` checks the source inventory and hashes. The release script's UnrealPak check looks for private files and EOS components; it does not compare the cooked project content with the redistribution manifest. The following diagnostic is read-only and does not change licence decisions or publish a build.

Start with the exact source SHA and its manifest. On a private build, capture the complete UnrealPak `-List` output for each `.pak` and check its exit code. For example, on Windows:

```powershell
& "$Engine\Engine\Binaries\Win64\UnrealPak.exe" "$Stage\fps\Content\Paks\fps-Windows.pak" -List > pak-list.txt
if ($LASTEXITCODE -ne 0) { throw "UnrealPak inventory failed" }
python Tools/release/audit_pak_provenance.py --manifest ASSET_PROVENANCE_MANIFEST.json --archive candidate.zip --pak-list pak-list.txt
```

Pass `--pak-list` once for every archive listed. Read the report:

- **0:** The supplied lists contain recognizable project assets and no blocked or unlisted packages were found there. It is not approval to distribute. Check plugins, other files, notices and the accuracy and completeness of the listings independently.
- **1:** A package marked `BLOCKED_PENDING_VERIFICATION` appeared in the supplied lists, or a required notice is missing from the inspected ZIP. Keep the candidate private and ask the owner to resolve it. Do not edit the manifest to suppress the result.
- **2:** Inconclusive, for example unknown packages, unreadable listings, no recognized packages or the presence of IoStore containers. A clean `.pak` list does not cover `.utoc`/`.ucas`. Inventory those containers with the matching UE version and compare their project package paths against the same manifest before deciding on redistribution. For a secondary read-only positive check, capture `retoc list --path candidate.utoc` and pass the listing with `--iostore-list`. A named match can flag a blocked asset, but the absence of matches is not clearance.

## UE 5.8 IoStore containers

Set `$Evidence` to an existing empty directory using an absolute path. Use the matching UnrealPak executable to export each container there. For example, with the current Windows layout and the same source manifest as above, run these commands from the repository root.

```powershell
$Paks = Join-Path $Stage 'fps\Content\Paks'
$Lists = @()
foreach ($Container in Get-ChildItem -LiteralPath $Paks -Filter '*.utoc' -File) {
    $Csv = Join-Path $Evidence ($Container.BaseName + '.csv')
    if (Test-Path -LiteralPath $Csv) { throw "Choose a fresh evidence folder" }
    & "$Engine\Engine\Binaries\Win64\UnrealPak.exe" "-ListContainer=$($Container.FullName)" "-Csv=$Csv"
    if ($LASTEXITCODE -ne 0) { throw "IoStore inventory failed" }
    $Lists += @('--iostore-csv', $Csv)
}
if (!$Lists.Count) { throw "No IoStore containers found" }
python Tools/release/audit_pak_provenance.py --pak-list pak-list.txt @Lists
```

The CSV reader uses the Filename column and counts a package and its sidecars once. Engine files, shader libraries and unnamed chunks do not contribute to the project count. Compare the paths separately with the staging manifest. Keep the CSV files local. Any IoStore input keeps the result inconclusive (2) unless a blocked package or missing notice causes a failure (1).

## Evidence already checked

For the public [test.3 prerelease](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.3), the downloaded ZIP's SHA-256 matched the advertised checksum, all three licence/notice files under `licences/` were present and no standalone EOSSDK DLL appeared in the outer ZIP. The ZIP ships with a `.pak` **and** IoStore files. This outer ZIP check does not inventory the contents of the IoStore containers. The older bundled `README_FIRST.txt` mentions the EOS SDK despite the no-EOS description elsewhere in the notice; the current source notice has already removed that SDK claim. Do not overwrite the old release. Ensure any next candidate uses the current notice and compare it with the package actually built.

Run the portable tests with `python -m unittest discover -s Tools/release -p test_audit_pak_provenance.py -v`. The real Windows cooker and UnrealPak binaries are not exercised by these tests.
