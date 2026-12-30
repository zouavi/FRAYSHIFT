"""Portable, conservative inventory of literal UE localization keys (not an Unreal gather).

Run from the repo root: python Tools/localization_inventory.py [--write]
Without --write, check the tracked snapshot and the optional draft translations.
"""
from __future__ import annotations

import argparse
import ast
import bisect
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
INVENTORY = Path("Localization/Draft/source_inventory.json")
DRAFT = Path("Localization/Draft/translations.json")
TOKEN = re.compile(r'(?P<comment>//[^\n]*|/\*[\s\S]*?\*/)|(?P<string>"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\')|(?P<name>[A-Za-z_]\w*)|(?P<symbol>[^\s])')
PLACEHOLDER = re.compile(r"\{[A-Za-z0-9_]+\}")


def tokens(text):
    return [(m.group(), m.start()) for m in TOKEN.finditer(text) if m.lastgroup != "comment"]


def literal(ts, pos):
    values = []
    while pos < len(ts) and ts[pos][0].startswith('"'):
        values.append(ast.literal_eval(ts[pos][0]))
        pos += 1
    if not values:
        raise ValueError("non-literal parameter")
    return "".join(values), pos


def macro_args(ts, pos, count):
    if ts[pos][0] != "(":
        raise ValueError("not a macro call")
    pos += 1
    args = []
    for i in range(count):
        value, pos = literal(ts, pos)
        args.append(value)
        if ts[pos][0] != ("," if i < count - 1 else ")"):
            raise ValueError("non-literal parameter")
        pos += 1
    return args


def scan(text):
    ts = tokens(text)
    offsets = [m.start() for m in re.finditer("\n", text)]
    namespace = None
    keys, unresolved, hardcoded = [], [], []
    from_string = 0
    for i, (tok, offset) in enumerate(ts):
        line = bisect.bisect_left(offsets, offset) + 1
        following = [item[0] for item in ts[i:i+7]]
        if following[:3] == ["#", "define", "LOCTEXT_NAMESPACE"]:
            namespace, _ = literal(ts, i+3)
        elif following[:3] == ["#", "undef", "LOCTEXT_NAMESPACE"]:
            namespace = None
        elif tok in ("LOCTEXT", "NSLOCTEXT") and following[1:2] == ["("]:
            try:
                args = macro_args(ts, i+1, 2 if tok == "LOCTEXT" else 3)
                ns, key, source = (namespace, *args) if tok == "LOCTEXT" else args
                if ns is None:
                    raise ValueError("missing namespace")
                keys.append((ns, key, source, line))
            except (ValueError, SyntaxError, IndexError) as err:
                unresolved.append({"line": line, "macro": tok, "reason": str(err)})
        elif following[:5] == ["FText", ":", ":", "FromString", "("]:
            from_string += 1
            try:
                if ts[i+5][0] == "TEXT" and ts[i+6][0] == "(":
                    value, end = literal(ts, i+7)
                    if ts[end][0] == ")" and ts[end+1][0] == ")":
                        hardcoded.append({"line": line, "text": value})
            except (ValueError, SyntaxError, IndexError):
                pass
    return keys, unresolved, hardcoded, from_string


def build(root):
    source = root / "Source/fps"
    keys = {}
    unresolved = []
    candidates = []
    for path in sorted(source.rglob("*")):
        if path.suffix not in (".cpp", ".h", ".inl") or path.name.endswith("Tests.cpp") or "Tests" in path.parts:
            continue
        rel = path.relative_to(root).as_posix()
        found, skipped, raw, from_string = scan(path.read_text(encoding="utf-8-sig"))
        for ns, key, text, line in found:
            ident = (ns, key)
            item = keys.setdefault(ident, {"namespace": ns, "text_id": key, "fr_source": text, "references": []})
            if item["fr_source"] != text:
                raise ValueError(f"conflicting source text for {ident!r} in {rel}:{line}")
            item["references"].append(f"{rel}:{line}")
        unresolved.extend(dict(entry, file=rel) for entry in skipped)
        if from_string:
            candidates.append({"file": rel, "from_string_calls": from_string, "literal_text_candidates": raw})
    bp = sorted(path.relative_to(root).as_posix() for path in (root / "Content/Rixe/UI").glob("*.uasset"))
    return {"scope": "Literal C++ UE text macros in Source/fps, excluding *Tests.cpp and Tests directories; Blueprint text and dynamic strings not extracted.",
            "keys": [keys[k] for k in sorted(keys)], "unresolved_macro_calls": unresolved,
            "from_string_review": candidates, "ui_assets_for_gather": bp}


def validate_drafts(inventory, translations):
    expected = {f"{entry['namespace']},{entry['text_id']}": entry["fr_source"] for entry in inventory["keys"]}
    for ident, values in translations.items():
        if (ident not in expected or not isinstance(values, dict) or set(values) - {"en", "zh-Hans", "ja"}
                or "en" not in values or not all(isinstance(v, str) and v.strip() for v in values.values())):
            raise ValueError(f"invalid draft entry: {ident}")
        original = sorted(PLACEHOLDER.findall(expected[ident]))
        if any(sorted(PLACEHOLDER.findall(v)) != original for v in values.values()):
            raise ValueError(f"placeholder mismatch: {ident}")


def normalize_po(text: str) -> str:
    """Drop only the redundant UE comment when msgctxt contains the same identifier."""
    def deduplicate(match):
        if not match["context"].endswith("," + match["identifier"]):
            raise ValueError("UE comment and PO context disagree")
        return match["metadata"]

    return re.sub(r'^#\. Key:[ \t]+(?P<identifier>\w+)\n'
                  r'(?P<metadata>(?:#[^\n]*\n)*msgctxt "(?P<context>[^"\n]*)"$)',
                  deduplicate, text, flags=re.MULTILINE)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="refresh the inventory snapshot")
    parser.add_argument("--normalize-po", action="store_true", help="remove duplicate UE identifier comments after export")
    args = parser.parse_args()
    if args.normalize_po:
        for language in ("fr", "en", "zh-Hans", "ja"):
            po = ROOT / "Content/Localization/FRAYSHIFT" / language / "FRAYSHIFT.po"
            original = po.read_text(encoding="utf-8")
            normalized = normalize_po(original)
            if normalized != original:
                po.write_text(normalized, encoding="utf-8", newline="\n")
    inventory = build(ROOT)
    rendered = json.dumps(inventory, ensure_ascii=False, indent=2) + "\n"
    path = ROOT / INVENTORY
    drafts_path = ROOT / DRAFT
    translations = json.loads(drafts_path.read_text(encoding="utf-8")) if drafts_path.exists() else {}
    validate_drafts(inventory, translations)
    if args.write:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(rendered, encoding="utf-8", newline="\n")
    elif path.read_text(encoding="utf-8") != rendered:
        raise SystemExit("Inventory out of date: run with --write and review the diff.")
    print(f"{len(inventory['keys'])} distinct literal keys; {sum(len(k['references']) for k in inventory['keys'])} references; "
          f"{len(inventory['unresolved_macro_calls'])} unresolved macros; "
          f"{sum(c['from_string_calls'] for c in inventory['from_string_review'])} FromString calls to review; "
          f"{sum(len(c['literal_text_candidates']) for c in inventory['from_string_review'])} literal FromString candidates; "
          f"{sum('en' in v for v in translations.values())} unvalidated EN drafts; "
          f"{sum('zh-Hans' in v for v in translations.values())} unvalidated zh-Hans drafts; "
          f"{sum('ja' in v for v in translations.values())} unvalidated JA drafts; "
          f"{len(inventory['ui_assets_for_gather'])} UI assets listed, not parsed.")


if __name__ == "__main__":
    main()
