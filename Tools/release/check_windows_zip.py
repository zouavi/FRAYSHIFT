"""Read-only preflight for a local FRAYSHIFT Windows release ZIP.

Run: python Tools/release/check_windows_zip.py ARCHIVE.zip --sha256 EXPECTED_HEX
This checks archive paths, not secrets inside files, licenses, or game startup.
"""
import argparse
from collections import Counter
import hashlib
from pathlib import Path, PureWindowsPath
import re
import sys
import zipfile


PRIVATE_DIRS = {".git", ".idea", ".vs", "intermediate", "saved",
                "deriveddatacache", "appdata", "crashreports"}
PRIVATE_SUFFIXES = {".log", ".sav", ".dmp", ".pem", ".key", ".pfx", ".p12"}
PRIVATE_NAMES = {"career.txt", "id_rsa", "id_ed25519", "credentials.json"}
# Save files are private even when copied out of Saved/ by mistake. Keep
# Version.txt unrestricted by itself: it is also a common release metadata name.
PLAYER_DIRS = {"rixelocal", "rixesafety", "savegames", "crashes", "logs"}
PLAYER_NAMES = {"career.txt", "career.bak", "matches.txt", "matches.bak",
                "profile.txt", "profile.bak", "friends.txt", "friends.bak",
                "servers.txt", "servers.bak", "blocked.txt", "backupfolder.txt",
                "graphics.json", "graphics.json.bak", "logcleanuppending.txt",
                "pseudonym.txt", "pseudonym.bak", "controlprofiles.json", "controlprofiles.json.bak",
                "loadingscreen.jpg", "loadingscreen.txt", "serverbans.txt", "serveradmin.log.old",
                "display-before.txt", "rixeepic.txt", "gameusersettings.ini"}
PLAYER_KEPT_COPY = re.compile(
    r"(?:career|matches|profile|friends|servers|blocked|version|graphics|pseudonym|controlprofiles)\."
    r"(?:corrupt|conflict|before-import|illisible)-[0-9]{8}-[0-9]{6}(?:-[0-9]+)?\.(?:txt|bak|json)"
)
PLAYER_EXPORT = re.compile(r"rixe-statistiques-[0-9]{8}-[0-9]{6}(?:-[0-9]+)?(?:-parties)?\.(?:csv|json)")


# Course records can contain the local player's random identifier in the filename.
PLAYER_TRIAL = re.compile(r"(?:[0-9a-f]{32}|guest)-(?:canopy|drift)-(?:v3-open|v2-flow-(?:easy|hard))-move2\.txt")


def local_player_artifact(path):
    # RixeSaveFile::Write appends one .tmp suffix to the destination.
    leaf = path[-1].removesuffix(".tmp")
    return (bool(PLAYER_DIRS.intersection(path)) or leaf in PLAYER_NAMES or
            bool(PLAYER_KEPT_COPY.fullmatch(leaf)) or bool(PLAYER_EXPORT.fullmatch(leaf)) or
            bool(PLAYER_TRIAL.fullmatch(leaf)) or
            leaf.endswith((".rixe", ".sav", ".sav.bak")))
# Manifest trial_audio_private_preview: never put this track in a release ZIP.
PRIVATE_PREVIEW_MEDIA_NAMES = {"drift.wav"}


SHIPPING_GAME_PATH = ("fps", "binaries", "win64", "fps-win64-shipping.exe")
DEVELOPMENT_GAME_PATH = ("fps", "binaries", "win64", "fps.exe")
# The launcher starts this file when the Visual C++ runtime is missing on the PC.
RUNTIME_INSTALLER_PATH = ("engine", "extras", "redist", "en-us", "vc_redist.x64.exe")
# Written by collect_third_party_licences.py with the licence texts.
LICENCE_INDEX_PATH = ("licences", "third-party", "index.txt")
# The launcher and the player tools (Rust) are delivered in their own ZIP, never in the game ZIP.
RUST_TOOL_NAME = re.compile(r"(?:frayshift-launcher|rixe-(?:integrity|bugreport|netcheck)).*\.exe", re.I)


def audit_entries(entries, *, require_shipping_layout=False, runtime_installer="bundled"):
    if runtime_installer not in ("bundled", "separate"):
        raise ValueError("runtime_installer must be bundled or separate")
    if runtime_installer == "separate" and not require_shipping_layout:
        raise ValueError("separate mode requires Shipping layout")
    problems = Counter()
    seen = set()
    files = {}
    for entry in entries:
        name = entry.orig_filename.replace("\\", "/").rstrip("/")
        parts = name.split("/")
        if any(not p or p in {".", ".."} or ":" in p or
               p != p.rstrip(" .") or PureWindowsPath(p).is_reserved() or
               any(ord(c) < 32 or c in '<>"|?*' for c in p) for p in parts):
            problems["invalid Windows path"] += 1
            continue
        key = tuple(p.casefold() for p in parts)
        leaf = key[-1]
        if (PRIVATE_DIRS.intersection(key) or leaf in PRIVATE_NAMES or
                leaf == ".env" or leaf.startswith(".env.") or
                any(leaf.endswith(ext) for ext in PRIVATE_SUFFIXES)):
            problems["private or development-only path"] += 1
        if local_player_artifact(key):
            problems["private local-player artifact"] += 1
        if leaf in PRIVATE_PREVIEW_MEDIA_NAMES and not entry.is_dir():
            problems["private-preview-only media"] += 1
        if key in seen:
            problems["duplicate Windows path"] += 1
        seen.add(key)
        if (entry.external_attr >> 16) & 0o170000 == 0o120000:
            problems["symbolic link"] += 1
        if entry.flag_bits & 1:
            problems["encrypted entry"] += 1
        if not entry.is_dir() and not entry.orig_filename.endswith("\\"):
            files[key] = entry.file_size
    if any(path[:i] in files for path in seen for i in range(1, len(path))):
        problems["file also used as directory"] += 1
    launchers = [path for path in files if path[-1] == "fps.exe" and len(path) <= 2]
    if not launchers:
        problems["missing fps.exe at archive root or inside one wrapper"] += 1
    elif rust_tools := sum(bool(RUST_TOOL_NAME.fullmatch(path[-1])) for path in files):
        problems["Rust launcher or tool in the game ZIP"] += rust_tools
    if launchers and require_shipping_layout:
        if len(launchers) != 1:
            problems["multiple Windows launcher locations"] += 1
        else:
            launcher, = launchers
            shipping_game = launcher[:-1] + SHIPPING_GAME_PATH
            if not files[launcher]:
                problems["empty Windows launcher"] += 1
            if shipping_game not in files:
                problems["missing Shipping executable beside the launcher staging tree"] += 1
            elif not files[shipping_game]:
                problems["empty Shipping executable"] += 1
            # A folder packaged twice keeps the first, Development, game beside the new one.
            if launcher[:-1] + DEVELOPMENT_GAME_PATH in files:
                problems["Development executable beside the Shipping one"] += 1
            if runtime_installer == "bundled":
                if not files.get(launcher[:-1] + RUNTIME_INSTALLER_PATH):
                    problems["missing or empty Visual C++ runtime installer"] += 1
            else:
                # Separate mode admits only the two expected executables, not a renamed installer or setup.
                unexpected = [path for path in files if path[-1].endswith(".exe")
                              and path not in (launcher, shipping_game)]
                if any(path[-1].startswith(("vc_redist", "ueprereqsetup")) for path in unexpected):
                    problems["runtime installer in a game ZIP declared without one"] += 1
                if any(not path[-1].startswith(("vc_redist", "ueprereqsetup")) for path in unexpected):
                    problems["unexpected executable in separate game ZIP"] += 1
            if not files.get(launcher[:-1] + LICENCE_INDEX_PATH):
                problems["missing or empty third-party licence index"] += 1
            # Microsoft asks not to ship the Direct3D debug layer.
            if any(path[-1] == "d3d12sdklayers.dll" for path in files):
                problems["Direct3D debug layer"] += 1
            # The game is for x64 only: the arm64 installer is of no use and would be redistributed for nothing.
            if runtime_installer == "bundled" and any(path[-1] == "vc_redist.arm64.exe" for path in files):
                problems["Visual C++ installer for another processor"] += 1
    return problems


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--sha256", required=True, help="trusted 64-digit SHA-256")
    parser.add_argument("--require-shipping-layout", action="store_true",
                        help="require the expected FRAYSHIFT Shipping executable layout")
    parser.add_argument("--runtime-installer", choices=("bundled", "separate"),
                        help="with the Shipping layout: Visual C++ installer in this ZIP (default) or not")
    args = parser.parse_args(argv)
    if not re.fullmatch(r"[a-fA-F0-9]{64}", args.sha256):
        parser.error("--sha256 must be 64 hexadecimal digits")
    if args.runtime_installer and not args.require_shipping_layout:
        parser.error("--runtime-installer needs --require-shipping-layout")
    runtime_installer = args.runtime_installer or "bundled"
    try:
        # Keep the same open handle for digest and archive inspection.
        with args.archive.open("rb") as source:
            if hashlib.file_digest(source, "sha256").hexdigest() != args.sha256.lower():
                print("FAIL: SHA-256 mismatch", file=sys.stderr)
                return 1
            source.seek(0)
            with zipfile.ZipFile(source) as archive:
                problems = audit_entries(archive.infolist(),
                                         require_shipping_layout=args.require_shipping_layout,
                                         runtime_installer=runtime_installer)
    except (OSError, zipfile.BadZipFile, UnicodeError):
        print("FAIL: archive could not be read as a ZIP", file=sys.stderr)
        return 1
    if problems:
        # Deliberately omit member names: they may contain personal data.
        for reason, count in sorted(problems.items()):
            print(f"FAIL: {reason} ({count})", file=sys.stderr)
        return 1
    if args.require_shipping_layout:
        print(f"PASS: SHA-256, ZIP paths and expected Shipping layout (runtime installer: {runtime_installer}); "
              "build configuration, payload contents and startup not checked.")
    else:
        print("PASS: SHA-256 and ZIP paths; payload contents and startup not checked.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
