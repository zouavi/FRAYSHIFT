# Windows ZIP preflight

For [#257](https://github.com/zouavi/FRAYSHIFT/issues/257), run this on the local candidate before uploading. Python 3.11+ is required. Replace the filename and digest with those of the approved candidate. To verify a transferred ZIP, use the SHA-256 from the trusted origin, not one computed from the copy under test.

```powershell
py -3.12 Tools/release/check_windows_zip.py FRAYSHIFT-candidate.zip --sha256 EXPECTED_64_HEX_DIGITS
```

A failure returns exit code 1 and prints categories and counts without exposing member names. Inspect the staging folder privately, rebuild the archive without private files, and rerun. The script does not extract files, change the artifact, or upload anything.

This is a digest and filename check, not a scan of file contents, a licence review, or evidence that the game starts. Review the staged payload for secrets and private data, and launch the Shipping build on a clean Windows system before reporting #257 done.

Portable regression suite: `python -m unittest discover -s Tools/release -p test_check_windows_zip.py -v`.

## Additional check for a Shipping candidate

```powershell
py -3.11 Tools/release/check_windows_zip.py FRAYSHIFT-candidate.zip --sha256 EXPECTED_64_HEX_DIGITS --require-shipping-layout
```

This option checks for a non-empty `fps.exe` launcher and `fps/Binaries/Win64/fps-Win64-Shipping.exe` in the same staged root (optionally under one wrapper directory). It refuses a Development game (`fps/Binaries/Win64/fps.exe`) left in the same folder, and a package without the Visual C++ runtime installer (`Engine/Extras/Redist/en-us/vc_redist.x64.exe`), which the launcher offers when the PC lacks the runtime. Do not use it for a Development ZIP. Matching filenames do not certify the build configuration; save the actual Shipping packaging log.

`Tools/release/make_release.ps1 -Config Shipping` builds such a candidate, zips it and starts the extracted copy with a new profile. It publishes nothing. A Shipping game writes no log and ignores a map given on the command line: play the host and client match and its restart by hand through the menus, each game with its own `-UserDir`, so that the profile of the PC is not used.
