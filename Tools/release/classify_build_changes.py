#!/usr/bin/env python3
"""Recommande des contrôles d'après une liste explicite de fichiers modifiés.

Outil CONSULTATIF : il n'examine que des noms de chemins. Il n'ouvre aucun des
fichiers listés, ne lance aucune commande et ne valide rien. Il ne dispense
jamais des contrôles Shipping ni de la CI. Tout ce qui n'est pas explicitement
reconnu exige un examen Unreal.
"""

import argparse
import json
import re
import sys
import unicodedata

DOC = "documentation"
RUST = "rust"
DIST = "distribution"
VERIFY = "verification"
UE = "unreal"
CATEGORIES = (UE, RUST, DIST, VERIFY, DOC)

RUST_TOOLS = {
    name.lower(): name
    for name in ("RixeLauncher", "RixeIntegrity", "RixeNetCheck", "RixeBugReport")
}
RUST_EXTENSIONS = {".rs", ".toml", ".lock", ".md", ".txt", ".json"}

DOC_DIRS = {"docs", "spec", "specs", "suivi"}
DOC_EXTENSIONS = {
    ".md", ".txt", ".rst", ".adoc", ".pdf",
    ".png", ".jpg", ".jpeg", ".gif", ".webp", ".svg",
}
ROOT_DOC = re.compile(r"(suivi|spec)([ _.-].*)?\.(md|txt)")

UE_ROOTS = {"source", "config", "content", "localization", "plugins"}
# Répertoires de build ou de sortie générée : examen UE où qu'ils soient.
UE_ANYWHERE = {
    "build", "gen", "generated", "intermediate", "binaries", "saved",
    "deriveddatacache",
}

DIST_DIRS = {"distribution", "licenses", "licences"}
DIST_EXTENSIONS = {"", ".md", ".txt", ".rtf", ".pdf", ".html", ".json", ".toml"}
LICENCE_NAME = re.compile(
    r"(licen[sc]es?|notices?|copying|eula|third[ _-]?party[ _-](licen[sc]es?|notices?))"
    r"([ _-][^.]*)?(\.(md|txt|rtf|pdf|html))?"
)
DIST_METADATA = {"release_manifest.json", "sbom.json", "sha256sums", "sha256sums.txt"}

VERIFY_NAME = re.compile(
    r"(test_)?(validate_project|(validate|verify|check)_release(_[a-z0-9_]+)?)\.py"
)
VERIFY_DIRS = {(), ("tools",), ("tools", "release"), ("scripts",)}
TEST_ROOTS = {("tests",), ("tools", "tests")}
# Exact standalone release checks in the current repository. Build/cook/generators
# are deliberately not included in this allow-list.
RELEASE_CHECKS = {
    "check_windows_zip.py", "verify_runtime_installer.py", "output_proof.py",
    "audit_pak_provenance.py", "collect_third_party_licences.py",
    "test_scan_mixedcase.py", "test_private_rust_tools.py",
}
RELEASE_CHECKS |= {"test_" + name for name in RELEASE_CHECKS if not name.startswith("test_")}
DIST_CHECKS = {"audit_pak_provenance.py", "collect_third_party_licences.py"}
DIST_CHECKS |= {"test_" + name for name in DIST_CHECKS}
UE_DIST_FILES = {"asset_provenance_manifest.json", "asset_provenance_audit.md"}
WINDOWS_DEVICE = re.compile(r"(?:con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\.|$)", re.I)

# « docs/a.md Source/b.md » : plusieurs chemins collés sur une même entrée.
SEVERAL_PATHS = re.compile(r"\.[A-Za-z0-9]{1,10}[\s,;][^/]*/")

CHECKS = {
    UE: ["Examen Unreal obligatoire : décider du build, du cook et des tests UE nécessaires."],
    DIST: ["Revalider la distribution : contenu du paquet, métadonnées, licences et empreintes."],
    VERIFY: [
        "Lancer les tests ciblés des scripts de vérification modifiés.",
        "Relancer le script modifié sur une distribution complète et relire son diff : "
        "un vérificateur modifié ne se prouve pas lui-même.",
    ],
    DOC: ["Vérifier la documentation : liens, exactitude, cohérence avec la version."],
}

MANDATORY = (
    "Les contrôles Shipping et la CI restent obligatoires, quel que soit ce résultat."
)
LIMITS = (
    "Avis fondé sur les seuls noms fournis : rien n'a été exécuté ni validé. "
    "Une liste incomplète (ancien chemin d'un renommage, fichier non suivi) fausse l'avis."
)


def _path_problem(path):
    """Motif de rejet d'un chemin (séparateurs déjà en « / »), sinon None."""
    if not path.strip():
        return "chemin vide"
    if any(unicodedata.category(char).startswith("C") for char in path):
        return "caractère de contrôle ou invisible (ligne name-status ?)"
    if any(char in '<>:"|?*' for char in path):
        return "caractère interdit : chemin absolu, cité, motif ou notation de renommage"
    if path.startswith("/"):
        return "chemin absolu"
    if path.endswith("/"):
        return "répertoire : lister les fichiers"
    for part in path.split("/"):
        if part in ("", ".", ".."):
            return "segment vide, « . » ou « .. »"
        if WINDOWS_DEVICE.match(part):
            return "nom de périphérique Windows réservé"
        if part != part.strip() or part.endswith("."):
            return "segment avec espace en bordure ou point final"
    if SEVERAL_PATHS.search(path):
        return "plusieurs chemins possibles dans une seule entrée"
    return None


def _fold(part):
    # Windows ignore la casse. Les noms non ASCII ne sont pas repliés, pour
    # qu'un sosie Unicode ne soit jamais pris pour un répertoire reconnu.
    return part.lower() if part.isascii() else part


def classify_path(path):
    """Retourne (catégories, outils Rust concernés, motif) pour un chemin."""
    if not isinstance(path, str):
        return {UE}, set(), "entrée invalide : texte attendu"
    path = path.replace("\\", "/")
    problem = _path_problem(path)
    if problem:
        return {UE}, set(), "entrée invalide ou ambiguë : " + problem

    parts = tuple(_fold(part) for part in path.split("/"))
    dirs, name = parts[:-1], parts[-1]
    dot = name.rfind(".")
    extension = name[dot:] if dot > 0 else ""

    # Les motifs Unreal passent avant toute reconnaissance plus légère.
    if parts[0] in UE_ROOTS:
        return {UE}, set(), "répertoire Unreal"
    if extension in (".uproject", ".uplugin"):
        return {UE}, set(), "descripteur Unreal"
    if UE_ANYWHERE.intersection(dirs):
        return {UE}, set(), "répertoire de build ou généré"

    if len(parts) >= 3 and parts[0] == "tools" and parts[1] in RUST_TOOLS:
        tool = RUST_TOOLS[parts[1]]
        inner = parts[2:]
        licence = LICENCE_NAME.fullmatch(name)
        if name == "build.rs":
            return {UE, RUST, DIST}, {tool}, "script de build Rust : examen conservateur"
        if inner[0] != "target" and not any(part.startswith(".") for part in inner):
            if licence or extension in RUST_EXTENSIONS:
                return {RUST, DIST}, {tool}, "outil Rust autonome " + tool
        return {UE, RUST, DIST}, {tool}, "fichier non reconnu dans l'outil Rust " + tool

    if not dirs and name in UE_DIST_FILES:
        return {UE, DIST}, set(), "provenance des ressources : examen Unreal et distribution"
    if dirs == ("tools", "release") and name in RELEASE_CHECKS:
        return ({VERIFY, DIST} if name in DIST_CHECKS else {VERIFY}), set(), "outil de vérification de distribution reconnu"
    known_place = not dirs or dirs[0] in DOC_DIRS | DIST_DIRS or dirs == ("tools",)
    if known_place and (LICENCE_NAME.fullmatch(name) or name in DIST_METADATA):
        return {DIST}, set(), "métadonnées ou licence de distribution"
    if dirs and dirs[0] in DIST_DIRS and extension in DIST_EXTENSIONS:
        return {DIST}, set(), "métadonnées ou licence de distribution"

    if dirs in VERIFY_DIRS and VERIFY_NAME.fullmatch(name):
        return {VERIFY}, set(), "script de vérification"
    if (dirs[:1] in TEST_ROOTS or dirs[:2] in TEST_ROOTS) and extension == ".py":
        return {VERIFY}, set(), "test de vérification"

    if dirs and dirs[0] in DOC_DIRS and extension in DOC_EXTENSIONS:
        return {DOC}, set(), "documentation"
    if not dirs and ROOT_DOC.fullmatch(name):
        return {DOC}, set(), "documentation"

    return {UE}, set(), "chemin inconnu : pas de présomption favorable"


def classify_changes(paths=(), renames=(), copies=(), problems=()):
    """Construit l'avis pour l'ensemble des changements.

    paths : chemins modifiés, ajoutés ou supprimés ;
    renames, copies : couples (ancien, nouveau), les deux côtés étant classés ;
    problems : défauts de lecture de l'entrée, qui imposent l'examen Unreal.
    """
    if isinstance(paths, (str, bytes)):
        raise TypeError("paths doit être une liste de chemins, pas une chaîne")

    entries = [("changement", path) for path in paths]
    problems = list(problems)
    for label, pairs in (("renommage", renames), ("copie", copies)):
        for pair in pairs:
            if not isinstance(pair, (tuple, list)) or len(pair) != 2:
                problems.append(label + " : ancien et nouveau chemins requis")
                continue
            old, new = pair
            if old == new:
                problems.append(label + " : ancien et nouveau chemins identiques")
            entries += [(label + " (ancien)", old), (label + " (nouveau)", new)]
    if not entries:
        problems.append("liste vide : aucun changement à analyser")

    categories = {UE} if problems else set()
    tools = set()
    files = []
    seen = set()
    for change, path in entries:
        if isinstance(path, str):
            if (change, path) in seen:
                continue
            seen.add((change, path))
        found, found_tools, reason = classify_path(path)
        categories |= found
        tools |= found_tools
        files.append({
            "path": path if isinstance(path, str) else repr(path),
            "change": change,
            "categories": [item for item in CATEGORIES if item in found],
            "reason": reason,
        })

    ordered = [item for item in CATEGORIES if item in categories]
    checks = []
    for category in ordered:
        if category == RUST:
            checks += ["Lancer les tests Rust de %s." % tool for tool in sorted(tools)]
            checks.append("Vérifier la distribution de : %s." % ", ".join(sorted(tools)))
        else:
            checks += CHECKS[category]

    return {
        "advisory_only": True,
        "unreal_review_required": UE in categories,
        "categories": ordered,
        "recommended_checks": checks,
        "input_problems": problems,
        "files": files,
        "mandatory": MANDATORY,
        "limits": LIMITS,
    }


def parse_list(data, nul=False):
    """Décode une liste name-only. Retourne (chemins, problèmes)."""
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:
        return [], ["liste illisible : UTF-8 attendu"]
    if nul:
        if text and not text.endswith("\0"):
            return text.split("\0"), ["liste NUL tronquée : terminateur final manquant"]
        paths = text.split("\0")
    else:
        paths = text.replace("\r\n", "\n").split("\n")
    if paths[-1] == "":
        paths.pop()
    return paths, []


def _printable(text):
    return text if text.isprintable() else ascii(text)


def format_text(result):
    lines = ["AVIS CONSULTATIF - ce n'est pas une validation"]
    if result["unreal_review_required"]:
        lines.append("Examen Unreal : OBLIGATOIRE")
    else:
        lines.append("Examen Unreal : aucun motif trouvé dans la liste fournie")
    lines += ["Problème d'entrée : " + _printable(item) for item in result["input_problems"]]
    lines += ["", "Contrôles recommandés :"]
    lines += ["  - " + check for check in result["recommended_checks"]]
    if result["files"]:
        lines += ["", "Fichiers :"]
    for item in result["files"]:
        lines.append("  - %s [%s] %s : %s" % (
            _printable(item["path"]), ", ".join(item["categories"]),
            item["change"], item["reason"],
        ))
    lines += ["", result["mandatory"], result["limits"]]
    return "\n".join(lines)


def main(argv=None):
    parser = argparse.ArgumentParser(
        description="Avis consultatif sur les contrôles à mener selon les fichiers modifiés.",
        epilog=MANDATORY + " Le code de sortie 0 signifie « avis produit », jamais « validé ».",
        allow_abbrev=False,
    )
    parser.add_argument("paths", nargs="*", help="chemins relatifs à la racine du dépôt")
    parser.add_argument("--from-file", metavar="LISTE",
                        help="liste name-only UTF-8, un chemin par ligne ; - pour stdin")
    parser.add_argument("--nul", action="store_true",
                        help="la liste est séparée par des octets NUL (sortie -z)")
    parser.add_argument("--rename", nargs=2, action="append", default=[],
                        metavar=("ANCIEN", "NOUVEAU"))
    parser.add_argument("--copy", nargs=2, action="append", default=[],
                        metavar=("ANCIEN", "NOUVEAU"))
    parser.add_argument("--json", action="store_true", help="sortie JSON")
    args = parser.parse_args(argv)
    if args.nul and args.from_file is None:
        parser.error("--nul exige --from-file")

    paths, problems = list(args.paths), []
    if args.from_file is not None:
        try:
            if args.from_file == "-":
                data = sys.stdin.buffer.read()
            else:
                with open(args.from_file, "rb") as stream:
                    data = stream.read()
        except (OSError, ValueError) as error:
            problems.append("liste illisible : %s" % error)
        else:
            listed, problems = parse_list(data, args.nul)
            if not listed and not problems:
                problems.append("la liste fournie est vide")
            paths += listed

    result = classify_changes(paths, args.rename, args.copy, problems)
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(errors="backslashreplace")
    print(json.dumps(result, indent=2) if args.json else format_text(result))
    return 0


if __name__ == "__main__":
    sys.exit(main())
