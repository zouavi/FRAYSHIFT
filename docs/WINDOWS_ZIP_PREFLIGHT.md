# Windows ZIP preflight

For [#257](https://github.com/zouavi/FRAYSHIFT/issues/257), run this on the local candidate before uploading. Python 3.11+ is required. Replace the filename and digest with those of the approved candidate. To verify a transferred ZIP, use the SHA-256 from the trusted origin, not one computed from the copy under test.

```powershell
py -3.11 Tools/release/check_windows_zip.py FRAYSHIFT-candidate.zip --sha256 EXPECTED_64_HEX_DIGITS
```

An archive-check failure returns exit code 1. An invalid or missing command-line argument returns exit code 2. Path-check failures print categories and counts without exposing member names. Inspect the staging folder privately, rebuild the archive without private files, and rerun. The script does not extract files, change the artifact, or upload anything.

This is a digest and filename check, not a scan of file contents, a licence review, or evidence that the game starts. Review the staged payload for secrets and private data, and launch the actual Shipping build on a clean Windows system before reporting #257 done. A passing preflight on the public test.9 Development ZIP does not count.

Portable regression suite: `python -m unittest discover -s Tools/release -p test_check_windows_zip.py -v`.
