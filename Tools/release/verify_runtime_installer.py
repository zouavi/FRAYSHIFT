"""Proof that the Visual C++ installer of a launcher or game ZIP is Microsoft's file. Read only.

Run on Windows: python verify_runtime_installer.py LAUNCHER.zip --sha256 HEX --reference LOCAL_COPY
For the ZIP of the Shipping game, add: --kind game (installer inside) or --kind game-separate

Extracts, starts, downloads and installs nothing. Prints "PROVEN" and returns 0 only when:
1. the ZIP has the expected SHA-256, and one unambiguous vc_redist.x64.exe beside the launcher;
   with --kind game: the Shipping layout of check_windows_zip.py, and one unambiguous installer at
   exactly Engine/Extras/Redist/en-us/vc_redist.x64.exe, in the folder of fps.exe;
2. the local reference is a version approved below, with a valid Authenticode signature by Microsoft
   that ends at an approved Microsoft root, and it says that it is the x64 Visual C++ installer;
3. the file in the ZIP has the same bytes as that reference.
With --kind game-separate: the same Shipping layout and name rules, no installer name and no copy
of the reference in the ZIP; the installer delivered apart needs its own launcher proof.
Anything missing, unreadable or doubtful is a refusal (1). Invalid arguments return 2.
NOT checked: certificate revocation (that needs the network), the right to redistribute the file,
licences and private data (verify_release_contents.py), whether the launcher or the game
starts, and the other programs of a game ZIP.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys
import zipfile

from check_windows_zip import RUST_TOOL_NAME, audit_entries

INSTALLER = "vc_redist.x64.exe"
GAME_INSTALLER = "Engine/Extras/Redist/en-us/" + INSTALLER  # exact spelling, from the folder of fps.exe
# Approved installers, by SHA-256. A new version is a reviewed change of this list: a valid signature
# alone does not cover every byte of a program, and does not tell an old version from a current one.
APPROVED = {"6ffdeeff6aae9f5dcd52217571b2c2a47de367af8aa3db953542bf25c4c29a0d": "14.50.35719.0"}
# SHA-256 of the root certificate. Windows also trusts roots added on the PC: they do not count here.
MICROSOFT_ROOTS = {"847df6a78497943f27fc72eb93f9a637320a02b561d0a91b09e87a7807ed7c61":
                   "Microsoft Root Certificate Authority 2011"}
MICROSOFT = "Microsoft Corporation"
PRODUCT = re.compile(r"Microsoft Visual C\+\+ .*Redistributable \(x64\).*")
LAUNCHER = re.compile(r"frayshift-launcher.*\.exe", re.I)
PROGRAM_NAME = re.compile(r".*\.(?:exe|com|scr|msi|msix|bat|cmd|ps1|vbs|js|lnk|dll|sys)", re.I)


class NotProven(Exception):
    """The proof is missing or wrong. The text is shown: no local path in it."""


def sha256(stream):
    stream.seek(0)
    return hashlib.file_digest(stream, "sha256").hexdigest()


def find_installer(archive):
    """The only member that a player can take for the installer, or a refusal."""
    entries = archive.infolist()
    paths = audit_entries(entries)
    paths.pop("missing fps.exe at archive root or inside one wrapper", None)
    if paths:
        raise NotProven("ZIP paths: " + ", ".join(sorted(paths)))
    installers, launchers = [], []
    for entry in entries:
        if entry.is_dir():
            if "redist" in entry.filename.casefold():
                raise NotProven("ambiguous name: a folder is named like the installer")
            continue
        folder, _, leaf = entry.filename.rpartition("/")
        if leaf == INSTALLER:
            installers.append(entry)
        elif LAUNCHER.fullmatch(leaf):
            launchers.append(folder)
        elif "redist" in entry.filename.casefold():
            raise NotProven("ambiguous name: another member is named like the installer")
        elif not RUST_TOOL_NAME.fullmatch(leaf):
            # Also stops a look-alike spelling, for example with a Cyrillic letter.
            with archive.open(entry) as stream:
                if PROGRAM_NAME.fullmatch(leaf) or stream.read(2) == b"MZ":
                    raise NotProven("ambiguous content: a program that is neither the launcher nor the installer")
    if len(installers) != 1:
        raise NotProven(f"{len(installers)} members named {INSTALLER}, exactly 1 expected")
    if len(launchers) != 1:
        raise NotProven(f"{len(launchers)} launcher programs, exactly 1 expected")
    if installers[0].filename.rpartition("/")[0] != launchers[0]:
        raise NotProven("the installer is not in the folder of the launcher")
    return installers[0]


def is_pe_dll(stream):
    """Bounded PE-header check, not a signature or complete binary validation."""
    header = stream.read(64)
    if len(header) != 64 or header[:2] != b"MZ":
        return False
    offset = int.from_bytes(header[60:64], "little")
    if not 64 <= offset <= 1024 * 1024:
        return False
    stream.seek(offset)
    pe = stream.read(24)
    return len(pe) == 24 and pe[:4] == b"PE\x00\x00" and bool(int.from_bytes(pe[22:24], "little") & 0x2000)


def find_game_installer(archive, *, separate=False):
    """The installer at its only allowed place in a Shipping game ZIP, or a refusal.

    With separate=True there is no allowed place: the other rules apply and None is returned.
    """
    entries = archive.infolist()
    problems = audit_entries(entries, require_shipping_layout=True,
                             runtime_installer="separate" if separate else "bundled")
    if problems:
        raise NotProven("game ZIP: " + ", ".join(sorted(problems)))
    files = [entry for entry in entries if not entry.is_dir()]
    # The audit has just accepted exactly one fps.exe, at the root or inside one wrapper.
    game, = (entry.filename for entry in files
             if entry.filename.count("/") <= 1 and entry.filename.rpartition("/")[2].casefold() == "fps.exe")
    expected = game[:-len("fps.exe")] + GAME_INSTALLER
    permitted_redist = {game[:-len("fps.exe")] + name for name in (
        "licences/third-party/microsoft-visual-c-redistributable.txt",
        "licences/third-party/microsoft-xaudio-2-9-redistributable.txt",
        "Engine/Binaries/ThirdParty/Windows/XAudio2_9/x64/xaudio2_9redist.dll",
    )}
    installer = None
    if not separate:
        installers = [entry for entry in files if entry.filename == expected]
        if len(installers) != 1:
            raise NotProven("the installer is not at the exact path " + GAME_INSTALLER + " beside fps.exe")
        installer, = installers
    for entry in entries:
        if entry is installer or entry.is_dir() and expected.startswith(entry.filename):
            continue
        if "redist" in entry.filename.casefold() and (entry.is_dir() or entry.filename not in permitted_redist):
            raise NotProven("ambiguous name: another member is named like the installer")
        if entry.is_dir():
            continue
        if installer and (entry.file_size, entry.CRC) == (installer.file_size, installer.CRC):
            raise NotProven("ambiguous content: another member is a copy of the installer")
        # A game has other programs: only plainly named .exe and .dll files are allowed.
        leaf = entry.filename.rpartition("/")[2]
        if leaf.isascii() and leaf.casefold().endswith((".exe", ".dll")):
            # In separate mode an executable renamed .dll must not be accepted by extension alone.
            if separate and leaf.casefold().endswith(".dll"):
                with archive.open(entry) as stream:
                    if not is_pe_dll(stream):
                        raise NotProven("separate game member named DLL is not a PE DLL")
            continue
        with archive.open(entry) as stream:
            if PROGRAM_NAME.fullmatch(leaf) or stream.read(2) == b"MZ":
                raise NotProven("ambiguous content: a program with an unexpected name or type")
    return installer


def check_reference(source, path, read_identity, approved, roots):
    """Facts about the reference, or a refusal. The bytes are those of the open file."""
    digest = sha256(source)
    if digest not in approved:
        raise NotProven("the reference is not an approved version (SHA-256 " + digest + ")")
    identity = read_identity(source, path)
    if identity["status"] != 0:
        raise NotProven(f"the reference has no valid Authenticode signature (0x{identity['status']:08X})")
    if (identity["signer"], identity["organisation"]) != (MICROSOFT, MICROSOFT):
        raise NotProven("the reference is not signed by Microsoft Corporation")
    if identity["root_sha256"] not in roots:
        raise NotProven("the signature does not end at an approved Microsoft root")
    if identity["original_name"].casefold() != INSTALLER or not PRODUCT.fullmatch(identity["product"]):
        raise NotProven("the reference is signed but is not the x64 Visual C++ installer")
    if identity["version"] != approved[digest]:
        raise NotProven("the version of the reference is not the approved one")
    if sha256(source) != digest:
        raise NotProven("the reference changed during the check")
    return {"sha256": digest, "version": identity["version"], "product": identity["product"],
            "signer": identity["signer"], "root": roots[identity["root_sha256"]],
            "root_sha256": identity["root_sha256"]}


def prove(archive_path, archive_sha256, reference_path, *, open_reference, read_identity,
          approved=APPROVED, roots=MICROSOFT_ROOTS, kind="launcher"):
    """Return the facts of the proof or raise NotProven. Tests give their own reader and lists."""
    find = {"launcher": find_installer, "game": find_game_installer,
            "game-separate": lambda archive: find_game_installer(archive, separate=True)}[kind]
    with archive_path.open("rb") as source:
        if sha256(source) != archive_sha256.lower():
            raise NotProven("SHA-256 of the ZIP differs from the expected one")
        source.seek(0)
        with zipfile.ZipFile(source) as archive:
            member = find(archive)
            with open_reference(reference_path) as reference:
                facts = check_reference(reference, reference_path, read_identity, approved, roots)
                size = reference.seek(0, os.SEEK_END)
            if kind == "game-separate":
                for entry in archive.infolist():
                    if not entry.is_dir() and entry.file_size == size:
                        with archive.open(entry) as stream:
                            if hashlib.file_digest(stream, "sha256").hexdigest() == facts["sha256"]:
                                raise NotProven("the game ZIP holds a copy of the installer")
            else:
                if member.file_size != size:
                    raise NotProven("the installer in the ZIP differs from the reference (size)")
                with archive.open(member) as stream:
                    if hashlib.file_digest(stream, "sha256").hexdigest() != facts["sha256"]:
                        raise NotProven("the installer in the ZIP differs from the reference (content)")
    proof = {"zip_sha256": archive_sha256.lower(), "member": member.filename if member else None,
             "size": size, "reference": facts}
    return proof if kind == "launcher" else proof | {"kind": kind}


def open_locked(path):
    """Open for reading; nobody can write, replace or delete the file until it is closed."""
    import ctypes
    from ctypes import wintypes
    import msvcrt
    if str(path.absolute()).startswith("\\\\"):
        raise NotProven("the reference must be on a local disk")
    create = ctypes.WinDLL("kernel32", use_last_error=True).CreateFileW
    create.argtypes = [wintypes.LPCWSTR, wintypes.DWORD, wintypes.DWORD, wintypes.LPVOID,
                       wintypes.DWORD, wintypes.DWORD, wintypes.HANDLE]
    create.restype = wintypes.HANDLE
    generic_read, share_read, open_existing = 0x80000000, 1, 3
    handle = create(str(path.absolute()), generic_read, share_read, None, open_existing, 0, None)
    if handle == wintypes.HANDLE(-1).value:
        raise NotProven("the reference is missing or cannot be read")
    return os.fdopen(msvcrt.open_osfhandle(handle, os.O_RDONLY | os.O_BINARY), "rb")


def windows_identity(source, path):
    """Ask Windows (WinVerifyTrust) about the embedded signature, without network and without window."""
    import ctypes
    from ctypes import POINTER, Structure, byref, c_ubyte, c_void_p, cast, sizeof, wintypes
    import msvcrt
    DWORD = wintypes.DWORD

    class Guid(Structure):
        _fields_ = [("a", DWORD), ("b", wintypes.WORD), ("c", wintypes.WORD), ("d", c_ubyte * 8)]

    class FileInfo(Structure):
        _fields_ = [("size", DWORD), ("path", wintypes.LPCWSTR), ("handle", wintypes.HANDLE), ("subject", c_void_p)]

    class TrustData(Structure):
        _fields_ = [("size", DWORD), ("policy", c_void_p), ("sip", c_void_p), ("ui", DWORD), ("revocation", DWORD),
                    ("choice", DWORD), ("file", POINTER(FileInfo)), ("action", DWORD), ("state", wintypes.HANDLE),
                    ("url", c_void_p), ("flags", DWORD), ("context", DWORD), ("settings", c_void_p)]

    class CertContext(Structure):
        _fields_ = [("encoding", DWORD), ("data", POINTER(c_ubyte)), ("length", DWORD), ("info", c_void_p),
                    ("store", c_void_p)]

    class ProviderCert(Structure):  # only the first fields
        _fields_ = [("size", DWORD), ("cert", POINTER(CertContext))]

    class ProviderSigner(Structure):  # only the first fields
        _fields_ = [("size", DWORD), ("verified_as_of", wintypes.FILETIME), ("certs", DWORD)]

    wintrust, crypt32 = ctypes.WinDLL("wintrust"), ctypes.WinDLL("crypt32")
    verify = wintrust.WinVerifyTrust
    verify.argtypes, verify.restype = [wintypes.HANDLE, POINTER(Guid), POINTER(TrustData)], ctypes.c_long
    state_data = wintrust.WTHelperProvDataFromStateData
    state_data.argtypes, state_data.restype = [wintypes.HANDLE], c_void_p
    get_signer = wintrust.WTHelperGetProvSignerFromChain
    get_signer.argtypes, get_signer.restype = [c_void_p, DWORD, wintypes.BOOL, DWORD], POINTER(ProviderSigner)
    get_cert = wintrust.WTHelperGetProvCertFromChain
    get_cert.argtypes, get_cert.restype = [c_void_p, DWORD], POINTER(ProviderCert)
    get_name = crypt32.CertGetNameStringW
    get_name.argtypes = [c_void_p, DWORD, DWORD, c_void_p, wintypes.LPWSTR, DWORD]

    def attribute(cert, oid):
        text = ctypes.create_unicode_buffer(256)
        get_name(cert, 3, 0, cast(ctypes.c_char_p(oid), c_void_p), text, 256)  # CERT_NAME_ATTR_TYPE
        return text.value

    full = str(path.absolute())
    info = FileInfo(sizeof(FileInfo), full, msvcrt.get_osfhandle(source.fileno()), None)
    # No window (2), a file (1), keep the result (1). Flags: no revocation check, cached data only
    # (no network), no MD2/MD4.
    data = TrustData(size=sizeof(TrustData), ui=2, choice=1, file=ctypes.pointer(info), action=1,
                     flags=0x10 | 0x1000 | 0x2000)
    generic_verify = Guid(0x00AAC56B, 0xCD44, 0x11D0, (c_ubyte * 8)(0x8C, 0xC2, 0, 0xC0, 0x4F, 0xC2, 0x95, 0xEE))
    result = {"status": 0, "signer": "", "organisation": "", "root_sha256": "",
              "product": "", "original_name": "", "version": ""}
    source.seek(0)
    try:
        result["status"] = verify(None, byref(generic_verify), byref(data)) & 0xFFFFFFFF
        if result["status"]:
            return result
        signer = get_signer(state_data(data.state), 0, False, 0)
        if not signer or not signer.contents.certs:
            raise NotProven("Windows gave no signer for the reference")
        # The very chain that Windows has just accepted: first the signer, last the root.
        leaf = get_cert(signer, 0).contents.cert
        root = get_cert(signer, signer.contents.certs - 1).contents.cert.contents
        result["signer"], result["organisation"] = attribute(leaf, b"2.5.4.3"), attribute(leaf, b"2.5.4.10")
        result["root_sha256"] = hashlib.sha256(ctypes.string_at(root.data, root.length)).hexdigest()
    finally:
        data.action = 2  # release the result
        verify(None, byref(generic_verify), byref(data))

    version = ctypes.WinDLL("version")
    version.GetFileVersionInfoSizeW.argtypes = [wintypes.LPCWSTR, c_void_p]
    version.GetFileVersionInfoW.argtypes = [wintypes.LPCWSTR, DWORD, DWORD, c_void_p]
    version.VerQueryValueW.argtypes = [c_void_p, wintypes.LPCWSTR, POINTER(c_void_p), POINTER(wintypes.UINT)]
    length = version.GetFileVersionInfoSizeW(full, None)
    block = ctypes.create_string_buffer(max(length, 1))
    value, count = c_void_p(), wintypes.UINT()
    if not length or not version.GetFileVersionInfoW(full, 0, length, block) or \
            not version.VerQueryValueW(block, r"\VarFileInfo\Translation", byref(value), byref(count)) or count.value < 4:
        raise NotProven("the reference has no version information")
    language, codepage = cast(value, POINTER(wintypes.WORD))[0:2]
    for key, name in (("product", "ProductName"), ("original_name", "OriginalFilename"), ("version", "FileVersion")):
        if version.VerQueryValueW(block, rf"\StringFileInfo\{language:04x}{codepage:04x}\{name}",
                                  byref(value), byref(count)) and count.value:
            result[key] = ctypes.wstring_at(value).strip()
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--sha256", required=True, help="trusted SHA-256 of the ZIP")
    parser.add_argument("--reference", type=Path, required=True,
                        help="local copy of Microsoft's vc_redist.x64.exe; read, never started")
    parser.add_argument("--kind", choices=("launcher", "game", "game-separate"), default="launcher",
                        help="contents of the ZIP: the launcher (default), the Shipping game with or without installer")
    args = parser.parse_args(argv)
    if not re.fullmatch(r"[a-fA-F0-9]{64}", args.sha256):
        parser.error("--sha256 must be 64 hexadecimal digits")
    try:
        if sys.platform != "win32":
            raise NotProven("Authenticode signatures can only be checked on Windows")
        facts = prove(args.archive, args.sha256, args.reference,
                      open_reference=open_locked, read_identity=windows_identity, kind=args.kind)
    except NotProven as error:
        print(f"NOT PROVEN: {error}", file=sys.stderr)
        return 1
    except Exception as error:  # a check that breaks is never a pass; its text could hold a private path
        print(f"NOT PROVEN: could not be checked ({type(error).__name__})", file=sys.stderr)
        return 1
    print(json.dumps(facts, indent=2, sort_keys=True))
    claim = ("the reference is the approved Microsoft file and the game ZIP holds no copy of it. "
             if args.kind == "game-separate" else "the installer in the ZIP is the approved Microsoft file. ")
    print("PROVEN: " + claim + "NOT CHECKED: revocation, redistribution rights, licences, startup"
          + (", other programs of the game." if args.kind != "launcher" else "."))
    return 0


if __name__ == "__main__":
    sys.exit(main())
