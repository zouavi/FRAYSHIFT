# RIXE — audit de provenance et comparaison des assets Unreal

## Estuaire hall revision, 20 December 2026

The new level blob `6251f579914a03d41a2bc2940afc7d119e74abdd` replaces the reviewed level below.
The seven material instances are unchanged. The open guard, pump assemblies, wall
trim, clerestory and turbine fittings use the same Engine primitives and existing
materials. Codex authored these changes in Tools/rixe_estuaire.py for the project
owner. No external files were imported. The owner confirmed rights and publication of this
revision under CC BY-NC 4.0, credit FRAYSHIFT by zouavi, excluding Epic references.
All eight sizes and Git blob IDs match the manifest. The 17 December counts below describe the previous revision.

## Estuaire review, 17 December 2026

The owner confirmed rights and approved publication of the original level and its seven material
instances under [CC BY-NC 4.0](https://creativecommons.org/licenses/by-nc/4.0/). Credit FRAYSHIFT by
zouavi. The eight Git blobs match the versions reviewed at 86ac16c. The manifest now lists
586 packages, with 471 under Epic terms, 31 under PolyForm Noncommercial and 84 under CC BY-NC 4.0.

Tools/rixe_estuaire.py generated the layout and palette without imported content. Each instance
references M_RixeSurface. The level's direct package dependencies reported by the UE 5.8 registry
include the seven instances, BP_RixeMatchRules, BP_RixeBotDirector, engine shapes Cube and Cylinder,
an editor light icon and the navigation module. The serialized Arena URL did not resolve as a direct
package dependency. No engine package is added in this change. Epic references retain their own
[Unreal Engine terms](https://www.unrealengine.com/en-US/eula/unreal). This review covers the
eight hash-pinned files only. Recheck any changed package before publishing.

## Mise à jour du 16 décembre 2026

Le manifeste recense 578 paquets : les 471 paquets relevant des conditions d’Epic, inchangés, et 107 créations du projet, dont 31 sous PolyForm Noncommercial et 76 sous CC BY-NC 4.0. Les deux ajouts, `M_RixeWeapon` et `T_RixeWeaponGrain`, sont produits par les scripts du projet ; le propriétaire a approuvé leur licence le 16 décembre 2026.

## Mise à jour du 14 décembre 2026

Le manifeste recense 576 paquets. Les 471 paquets relevant des conditions d’Epic conservent leur classement. Parmi les 105 créations du projet, 31 relèvent de PolyForm Noncommercial et 74 de CC BY-NC 4.0. Le propriétaire a autorisé la diffusion des dix modèles de la série 1, des trois ressources Fray, de la carte Dépôt et de ses quinze matériaux. Les comparaisons ci-dessous décrivent les inventaires antérieurs.

## Historique


**Inventaire :** arbre Git de main au 28 novembre 2026  
**Moteur du projet :** Unreal Engine 5.8  
**Statut :** inventaire exhaustif des chemins binaires ; provenance exacte à confirmer par comparaison à un projet UE 5.8 vierge.

## Résultat quantifié

Le manifeste ASSET_PROVENANCE_MANIFEST.json contient les 539 paquets Unreal présents dans Content : 536 fichiers .uasset et 3 fichiers .umap, pour 167 184 780 octets (159,44 Mio). Chaque entrée conserve le chemin, la taille et l'empreinte Git blob SHA-1.

| Classement actuel du manifeste | Nombre | Taille approximative | Conclusion possible |
|---|---:|---:|---|
| EPIC_TEMPLATE_CANDIDATE_UNVERIFIED | 251 | 153,26 Mio | Forte correspondance de dossiers avec le modèle officiel First Person / Arena Shooter ; les binaires exacts ne sont pas encore comparés |
| RIXE_CANDIDATE_UNVERIFIED | 75 | 5,20 Mio | Contenu placé dans Content/Rixe ; le chemin ne prouve pas l'auteur ni les droits |
| MIXED_MAP_DATA_UNVERIFIED | 213 | 0,98 Mio | Paquets externalisés de deux cartes ; leurs références et leur origine doivent être examinées |
| **Total** | **539** | **159,44 Mio** | Inventaire complet, clearance non attribuée |

## 1. Recensement détaillé des 251 candidats au template Epic

Les 251 paquets sont distribués ainsi :

| Dossier dans Content | Fichiers | Correspondance avec la documentation Epic UE 5.8 |
|---|---:|---|
| Characters | 128 | Epic documente Characters/Mannequins pour le mesh, les matériaux, textures, animations et rigs du personnage à la première personne |
| FirstPerson | 8 | Epic documente les Blueprints et le niveau de base du modèle First Person dans ce dossier |
| LevelPrototyping | 29 | Epic indique que la géométrie des niveaux du modèle se trouve ici |
| Variant_Shooter | 50 | Epic documente les Blueprints d'armes, animations, IA et interface de la variante Arena Shooter dans ce dossier |
| Weapons | 27 | Epic documente ce dossier comme contenant les assets des différents types d'armes |
| Input | 9 | Emplacement plausible pour les ressources d'entrée du template ; le guide UE 5.8 First Person consulté ne détaille pas ces neuf fichiers individuellement |
| **Total** | **251** | Les cinq premières familles représentent 242 correspondances de dossiers explicitement documentées ; Input demeure à contrôler |

Cette correspondance de structure est un indice sérieux, pas une preuve binaire. Les 242 fichiers situés dans les dossiers directement documentés sont de forts candidats au contenu fourni avec le template. La documentation ne donne toutefois pas leurs SHA-1 et ne certifie pas les fichiers précis présents dans ce dépôt.

## 2. Recensement des 213 external actors / objects

Les 213 fichiers sont regroupés sous les dossiers d'acteurs et objets externalisés :

| Chemin de carte | External Actors | External Objects | Total |
|---|---:|---:|---:|
| FirstPerson / Lvl_FirstPerson | 63 | 1 | 64 |
| Variant_Shooter / Lvl_ArenaShooter | 139 | 10 | 149 |
| **Total** | **202** | **11** | **213** |

Ces chemins relient les paquets à deux cartes du projet. Ils ne donnent pas à eux seuls les droits de chaque mesh, matériau, texture, Blueprint ou référence utilisée par les acteurs.

**Point de contrôle à ne pas masquer :** la documentation Epic UE 5.8 consultée nomme la carte de la variante Arena Shooter Lvl_Shooter, tandis que le dépôt contient Lvl_ArenaShooter.umap et ses external actors. Cette différence peut provenir d'un renommage local de la carte, mais elle doit être vérifiée dans Unreal Editor. Elle empêche de traiter les 149 paquets de cette carte comme une preuve d'origine Epic sans examen supplémentaire.

## 3. Recensement des 75 candidats RIXE

| Dossier Content/Rixe | Fichiers |
|---|---:|
| Blueprints | 6 |
| Input | 10 |
| Maps | 1 |
| Materials | 6 |
| Meshes | 1 |
| UI | 8 |
| Weapons | 43 |
| **Total** | **75** |

La famille Weapons contient 8 Blueprints, 17 matériaux et 18 meshes. Le chemin Content/Rixe rend ces fichiers candidats au contenu RIXE, mais il ne prouve pas à lui seul l'auteur, la titularité ni l'absence de dépendances Epic ou tierces. La carte Lvl_RixeRange.umap peut aussi intégrer des éléments d'autres sources.

## 4. Ce qui est démontré à ce stade

- Les 539 chemins, tailles et empreintes Git sont enregistrés individuellement dans le manifeste.
- Les 242 paquets des cinq familles de dossiers documentées par Epic ont une forte correspondance structurelle avec le template First Person / Arena Shooter d'Unreal 5.8.
- Les 9 paquets Input sont un candidat plausible, mais leur correspondance exacte n'est pas établie par le guide First Person UE 5.8 utilisé.
- Les 213 external actors / objects sont associés, par leur arborescence, aux cartes FirstPerson et Arena Shooter du dépôt ; les références internes ne sont pas analysées ici.
- Les 75 paquets Content/Rixe sont isolés comme candidats au contenu propre du jeu, sans déclaration de propriété automatique.

Tous les 539 conservent actuellement :
- source_evidence = null ;
- rights_holder = null ;
- license = UNASSIGNED_PENDING_VERIFICATION ;
- redistribution = BLOCKED_PENDING_VERIFICATION.

La valeur BLOCKED_PENDING_VERIFICATION est un statut de suivi et non un verrou d'accès. Les 539 binaires restent présents dans le dépôt GitHub public et son historique. Ce rapport ne les a ni supprimés, ni déplacés, ni modifiés.

## 5. Comparaison exacte avec un projet UE 5.8 vierge

Un outil a été ajouté : Tools/audit_template_provenance.py. Il compare le SHA-1 Git blob de chaque fichier du manifeste avec les fichiers d'un dossier Content de référence.

Procédure à exécuter sur Windows avec l'installation Unreal 5.8 :
1. Créer un nouveau projet depuis le modèle First Person avec la variante Arena Shooter dans la même installation UE 5.8 que celle utilisée pour RIXE.
2. Ne copier aucun contenu depuis le projet RIXE et ne modifier ni ouvrir/sauvegarder les assets du projet de référence.
3. Laisser Unreal terminer la création du projet, puis fermer l'éditeur.
4. Depuis la racine du dépôt RIXE, lancer :

   python Tools/audit_template_provenance.py --reference-content "C:\CHEMIN\ProjetVierge\Content"

5. Le rapport local ASSET_PROVENANCE_COMPARISON.json classe chaque entrée selon sa comparaison :
   - EXACT_PATH_AND_BINARY_MATCH : même chemin relatif et même SHA-1 Git blob ; preuve forte que les octets sont identiques au fichier de référence.
   - EXACT_BINARY_MATCH_DIFFERENT_PATH : même contenu binaire retrouvé sous un autre chemin du projet de référence.
   - SAME_PATH_DIFFERENT_BINARY : chemin présent, mais octets différents ; cela peut résulter d'une modification, d'une sauvegarde, d'une version ou d'une sérialisation différente.
   - NO_MATCH_FOUND : aucun chemin identique ni binaire identique trouvé ; cela ne prouve pas une origine tierce.

Le script ne change jamais le manifeste, la licence ou le statut de redistribution. Un résultat exact prouve une identité binaire avec le dossier de référence fourni ; il faut donc s'assurer que ce dossier provient bien d'un projet neuf et non modifié du template officiel UE 5.8.

Les GUID et références des external actors / objects peuvent être propres au projet et rendre les comparaisons binaires négatives même si la carte vient du template. Pour ces 213 fichiers, compléter par une inspection dans Unreal Editor : ouvrir les deux cartes, utiliser le Reference Viewer et examiner les dépendances des acteurs externalisés. Ne jamais conclure « tiers » sur un simple échec de hash.

## 6. Exposition du dépôt public

Le dépôt GitHub est public. Le statut prudent du manifeste ne rend pas les binaires privés : ils sont clonables et téléchargeables. Ce point est distinct de leur licéité. La présente mise à jour n'altère pas les fichiers existants ni l'historique Git.

## 7. Politique sur les modèles gratuits Fab

Pour les nouveaux modèles gratuits Fab, appliquer la décision FAB_UNREAL_LICENSE_DECISION_2026-11-28.md :
- accepter uniquement les fiches affichant Fab Standard ou CC BY ;
- pour Fab Standard, garder les sources brutes hors du GitHub public et intégrer l'asset dans le projet selon les conditions ;
- pour CC BY, conserver l'attribution, le lien et la version de licence ;
- traiter séparément toute fiche migrée sous l'ancienne licence UE Marketplace.

Aucun modèle Fab ne doit recevoir PolyForm Noncommercial ou CC BY-NC parce qu'il est intégré à RIXE.

## Sources officielles utilisées

- Unreal Engine EULA : https://www.unrealengine.com/eula/unreal
- Unreal Engine 5.8 — First Person Template : https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-template-in-unreal-engine?application_version=5.8
- Fab — Licences et tarification : https://dev.epicgames.com/documentation/fr-fr/fab/licenses-and-pricing-in-fab
- Fab — Téléchargement de produits gratuits : https://dev.epicgames.com/documentation/en-us/fab/purchasing-and-downloading-assets-in-fab
- Epic — Contenu gratuit distribué sur Fab : https://dev.epicgames.com/documentation/unreal-engine/free-epic-games-content-for-unreal-engine?lang=en-US
- Epic Community Forum — réponse historique sur CC BY : https://forums.unrealengine.com/t/licensing-and-eula-of-engine/108354

**Conclusion :** le manifeste recense exhaustivement les 539 paquets. Les chemins de 242 fichiers correspondent aux familles explicitement documentées par Epic UE 5.8 ; les 9 fichiers Input sont plausibles, les 213 external actors / objects sont liés par arborescence à deux cartes, et les 75 fichiers Content/Rixe sont des candidats au contenu RIXE. La preuve binaire n'est pas encore faite : elle sera obtenue ou infirmée fichier par fichier en exécutant le comparateur sur un projet UE 5.8 vierge.

## 8. Binary comparison result (1 December 2026)

The comparison described in section 5 was run against the exact UE 5.8 wizard layout of the First Person Blueprint template with the Arena Shooter variant, reassembled from the local install (`Tools/bootstrap_template_content.py --assemble-reference`). Results: 333 `EXACT_PATH_AND_BINARY_MATCH`, 123 `SAME_PATH_DIFFERENT_BINARY`, 83 `NO_MATCH_FOUND` (75 `Content/Rixe`, 8 added map packages). The manifest records the evidence per file; see `THIRD_PARTY_NOTICES.md` section 4 and `SUIVI_PHASES_RIXE.md` section 25. The `Lvl_Shooter` / `Lvl_ArenaShooter` question in section 2 is resolved: `Lvl_ArenaShooter` is the map of the Blueprint template's Arena Shooter pack.

## 9. Owner licence decision (1 December 2026)

The owner decided on 1 Dec 2026 to classify the 206 remaining entries: the 123 modified Examples and the 8 added map packages are redistributed as modified Epic Examples under Unreal EULA section 5(b) only (`EPIC_EULA_TERMS_ONLY`, classifications `EPIC_EXAMPLE_DERIVATIVE_MODIFIED` and `EPIC_EXAMPLE_MAP_DATA_ADDED`); the 75 `Content/Rixe` files are original RIXE assets (`RIXE_ORIGINAL_OWNER_APPROVED`: 30 logic/input/UI Blueprints under PolyForm Noncommercial 1.0.0, 45 meshes, materials, textures and the RIXE map under CC BY-NC 4.0). Each entry carries a `clearance` field; `Tools/validate_project.py` enforces the licence per path. Sections 4 and 6 above describe the state before this decision. No qualified legal review was obtained; this is not legal advice.

## 10. Current public-tree inventory — 4 December 2026

The live `main` tree at commit `5ee68118187b8684e2f7f545b0b51792ca14d1e7` contains **547 Unreal packages: 544 `.uasset` and 3 `.umap`**. The current `ASSET_PROVENANCE_MANIFEST.json` contains 547 unique paths. Every current package path is present exactly once in the manifest, no manifest path is missing from the tree, and every recorded Git blob SHA-1 matches the current file at that path. This verifies inventory coverage and hash synchronisation; it does not by itself establish legal clearance.

Current per-file classifications in the manifest:

| Current classification | Files |
|---|---:|
| `EPIC_EXAMPLE_VERIFIED_EXACT` | 331 |
| `EPIC_EXAMPLE_DERIVATIVE_MODIFIED` | 124 |
| `EPIC_EXAMPLE_MAP_DATA_ADDED` | 16 |
| `RIXE_ORIGINAL_OWNER_APPROVED` | 76 |
| **Total** | **547** |

The 76 RIXE-original entries are split into 31 software/logic assets under PolyForm Noncommercial 1.0.0 and 45 artwork/map assets under CC BY-NC 4.0. The remaining 471 entries are marked `EPIC_EULA_TERMS_ONLY`; they are not covered by either RIXE licence.

**Historical-count clarification:** sections 1–9 and the manifest's `provenance_audit` field preserve the earlier 28 November / 1 December snapshots (539 files and the then-current 333 / 123 / 83 binary-comparison result). Those dated results are retained as audit history and are not the current inventory totals. The 4 December totals above come from comparing the live Git tree with every entry in the current manifest. Do not treat this inventory check as a new binary-provenance audit or as qualified legal advice.


## 11. Public-tree inventory — 16 December 2026

Read-only comparison of the complete Git tree at [`5662fed`](https://github.com/zouavi/FRAYSHIFT/commit/5662fed4dc7c7b211434bb692fd23e1e75be2514) with the manifest blob `979b0cd39cfe65ce31128572d8ce71b88bb60c74` at that same commit. The mirror `jeu-unreal` pointed to the same commit at inspection. Section 10 remains a historical snapshot.

- 576 packages (572 .uasset, 4 .umap), 576 manifest entries and 576 unique manifest paths.
- Zero missing package paths, zero Git blob SHA mismatches (including extra manifest paths), zero recorded-size mismatches.
- Zero entries with missing or empty source evidence, rights holder, licence or redistribution fields; zero entries marked blocked, pending or unassigned in licence/redistribution fields.

| Recorded classification | Count |
|---|---:|
| EPIC_EXAMPLE_VERIFIED_EXACT | 329 |
| EPIC_EXAMPLE_DERIVATIVE_MODIFIED | 126 |
| EPIC_EXAMPLE_MAP_DATA_ADDED | 16 |
| RIXE_ORIGINAL_OWNER_APPROVED | 105 |
| Total | 576 |

Recorded licence totals: 329 Epic exact, 142 Epic derivative, 31 PolyForm Noncommercial, 74 CC BY-NC. Redistribution fields: 471 EPIC_EULA_TERMS_ONLY and 105 RIXE_LICENCE. These are recorded classifications, not new rights decisions.

Method: retrieve the recursive Git tree and require an untruncated response; select blob paths ending in .uasset or .umap (case insensitive); compare each path, SHA and size with the manifest at the pinned commit, count unique paths and inspect classification and status fields. All checks above were executed against GitHub metadata and manifest JSON. No binary reference comparison, plugin review, cooked-package inspection or Windows startup was performed. No new legal clearance or release authorization is implied.

Local handoff: before any new release, inspect the exact cooked package using the existing Tools/release/audit_pak_provenance.py and check_windows_zip.py procedures, retain the build SHA and results, and resolve any unclassified dependencies. Continue phase 2 Windows stability work separately (issue #296); the physical two-PC test (#250) remains outstanding. Do not advance phase acceptance on this inventory alone.
