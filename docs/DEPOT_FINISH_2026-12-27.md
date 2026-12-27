# FRAYSHIFT · Finitions de Dépôt

27 décembre 2026 · Branche locale `codex/depot-27` · Unreal Engine 5.8.4, Win64 Development

## Résultat

Sur ce PC, les deux essais après retouche donnent 104,6 et 106,7 FPS en Ultra performance, 77,8 et 82,9 en Équilibré. Les moyennes des trois niveaux supérieurs sont plus basses dans les deux passages. En Très haute qualité, elles passent de 35,6 et 36,4 à 32,4 et 32,9 FPS. En Ultra, les 308 images mesurées après retouche dépassent 50 ms, comme les 321 de référence. Ultra reste trop lent sur cette GTX 1070. Aucun des cinq autres réglages ne franchit 50 ms après retouche pendant ces fenêtres courtes.

Le hall conserve ses deux motrices, son pont roulant, les horloges, la brique et la charpente verte. Le motif de roue ailée relie les arcades aux deux guérites. Les impostes en éventail occupent les ouvertures au-dessus des grilles. Les lames métalliques rythment les évents latéraux en laissant la partie centrale de la verrière ouverte. Les bandes polies et les attaches suivent les quatre rails dans leur réservation, hors des locomotives.

Les deux commits de code partent de `bd825b8`, tête vérifiée de la [PR #444](https://github.com/zouavi/FRAYSHIFT/pull/444) encore ouverte. `f7d3c92` ajuste l’éclairage et les surfaces. `3b2cf66` ajoute les détails et les tests. La simulation Git de fusion de cette révision avec chacun des commits `7f025be` (Estuaire) et `d9d1692` (main) ne signale aucun conflit. Aucun assemblage compilé de ces branches, aucune publication.

## Niveaux et droits

- Les six préréglages conservent leurs valeurs. Le groupe de qualité des matériaux (sg.ShadingQuality) effectivement appliqué commande les ajouts, y compris en Personnalisé. Aux niveaux 0 et 1, aucun nouveau groupe de pièces visible et matériaux du hall d’origine. Des objets masqués sont néanmoins créés au chargement pour assurer le changement à chaud.
- Dès le niveau 2, l’architecture de la gare, les bordures des abris et les variantes des surfaces sont visibles. Au niveau 3, les lames des évents et les surfaces de roulement rejoignent les plaques de voie et l’horloge existantes. En Ultra, les renforts, moyeux, rivets, attaches et le relief supplémentaire des normales sont actifs. La qualité élevée et la très haute qualité partagent le niveau 3 d’ombrage et diffèrent notamment par l’anticrénelage, l’éclairage indirect et les reflets.
- Le soleil conserve son orientation et la portée de ses ombres. Teinte, angle apparent et transition des cascades ont été ajustés. L’effet des cascades dépend du chemin d’ombres actif. L’éclairage du ciel remplit les zones couvertes. Les lampes existantes passent de 75 à 58. Le verre, la peinture, le bois, les salissures et les zones humides exploitent les paramètres PBR existants. Aucun ajout de lumière ni de couche translucide.
- La géométrie ajoutée est définie en C++ par des instances de cubes et cylindres du moteur, soumis aux conditions Epic. Les parties décoratives ne produisent ni collision, ni chevauchement, ni navigation, ni ombre propre. Leurs volumes sont contrôlés par les tests. Aucune modification du niveau, du contenu, de la configuration, des apparitions, de la rotation, des règles ou des classes de jeu.
- Les 64 ressources de `Content/Rixe/Maps/Depot/Hall`, `Lvl_RixeDepot.umap`, `M_FrayPanels` et `M_RixeSurface` ont été comparées au manifeste Git. Les 67 empreintes correspondent, avec la classification `RIXE_ORIGINAL_OWNER_APPROVED` et la licence CC BY-NC 4.0. Pour le hall, voir la décision du 25 décembre, le suivi §246 et les générateurs `rixe_hall_models.py`, `rixe_hall_textures.py`, `rixe_hall_import.py` et `rixe_mapgen.py`. Aucun import externe, achat ni changement de licence. Ce contrôle porte sur ces sources et ne vaut pas audit d’un paquet distribué.

## Comparaison visuelle

Les 26 paires PNG sont des rendus Unreal de 1600 × 900. Deux mannequins fixes complètent les bots mobiles. Les 11 angles de vue en Équilibré et Ultra comprennent le hall, l’arcade, les rails, la verrière, la plaque de voie, la cour, le couloir, la guérite, le passage, le départ et la motrice. Le hall est également capturé aux quatre autres niveaux. Même script PIE, même placement, mêmes délais de stabilisation et réglages moteur contrôlés. Les cinq images d’une exécution interrompue sont exclues. Une série complète a été reprise après la pause.

La roue ailée reste identifiable dans l’axe des motrices, jusque depuis le départ. La bordure des auvents se voit dès Équilibré. Sur la vue des rails en Ultra, les attaches orange et le dessus des rails se distinguent au premier plan. La teinte du verre est discrète et les lames des évents latéraux sont peu visibles dans la vue axiale. Le soleil continue de dessiner le treillis au sol. Les arrière-plans au-delà des grilles restent très simplifiés, les bandes colorées des départs restent très vives et la plaque existante côté fenêtre se lit « 5 ».

Dans le hall, la moyenne pondérée des valeurs sRGB sur 255 (0,2126 R + 0,7152 V + 0,0722 B) évolue ainsi. L’origine des pixels est le coin supérieur gauche.

| Zone fixe | Équilibré avant → après | Ultra avant → après |
|---|---:|---:|
| Brique sous la rampe, x 708–797, y 710–762 | 42,35 → 45,38 | 34,8 → 37,28 |
| Pilier du pont roulant, x 1320–1369, y 260–344 | 139,11 → 131,82 | 148,18 → 142,19 |

Les différences locales dépendent de l’exposition et des passages de bots. Ces valeurs ne démontrent pas à elles seules une meilleure détection des adversaires.

## Temps d’image en jeu

Windows 10, i5-4670K, GTX 1070, D3D12. Deux lancements par version, en mode jeu de l’éditeur hors écran avec profils distincts et bots actifs, sur `/Game/Rixe/Maps/Lvl_RixeDepot`. Sortie 1920 × 1080, VSync désactivée, sans plafond FPS. La commande `rixe.gfx.Sweep 12 quit` teste les six réglages dans l’ordre du tableau et écarte la première seconde de chacun. Les trois premiers utilisent 75 % de résolution interne, les autres 100 %. Les relevés du moteur confirment les onze groupes à 4 en Ultra, avec Lumen actif et sans lancer de rayons matériel sur cette carte.

| Réglage | FPS avant | FPS après | 1 % bas avant | 1 % bas après | Images > 50 ms avant | Images > 50 ms après |
|---|---:|---:|---:|---:|---:|---:|
| Ultra performance | 102,5 / 96,2 | 104,6 / 106,7 | 54,6 / 53,0 | 66,0 / 61,1 | 0 / 0 | 0 / 0 |
| Performance | 74,4 / 72,4 | 83,2 / 82,5 | 39,0 / 31,6 | 56,5 / 62,5 | 1 / 1 | 0 / 0 |
| Équilibré | 75,4 / 72,0 | 77,8 / 82,9 | 52,1 / 36,3 | 49,0 / 60,4 | 0 / 2 | 0 / 0 |
| Qualité élevée | 50,4 / 52,8 | 48,8 / 49,7 | 26,4 / 40,5 | 44,3 / 45,6 | 1 / 0 | 0 / 0 |
| Très haute qualité | 35,6 / 36,4 | 32,4 / 32,9 | 31,1 / 31,5 | 30,1 / 30,9 | 0 / 0 | 0 / 0 |
| Ultra | 14,4 / 14,7 | 14,0 / 13,8 | 13,7 / 14,0 | 13,5 / 12,5 | 159 / 162 | 155 / 153 |

Chaque case indique essai 1 / essai 2. Le 1 % bas correspond à 1 000 divisé par le 99ᵉ percentile du temps d’image en ms. Ordre avant, avant, après, après, avec une interruption entre les deux séries. La charge du PC, les caches et les déplacements des bots varient. Deux essais courts ne suffisent pas pour attribuer un écart au code, garantir 60 FPS ou valider une partie entière.

## Vérifications et limites

- Compilations réussies pour les cibles Win64 Development `fpsEditor` et `fps`. 131 tests RIXE sur 131 réussis, dont `SceneDetail.DepotSurfaces` sur la vraie toiture, `QualityLayers`, `MaterialQuality`, `Passive` et `MenuButtons`. La vérification de carte de l’éditeur ne relève ni erreur ni avertissement.
- Les 272 tests Python réussissent, notamment le contrat du générateur de Dépôt avec l’empreinte des 230 pièces et les 12 départs. Le contrôle `split_spec.py check` réussit. Après un premier arrêt sur SciPy manquant, les versions du projet ont été isolées sous work. Le validateur complet réussit, y compris les générateurs OBJ et PNG et les 18 tests de l’audit des paquets, soit 290 tests Python distincts.
- Parcours vérifié en mode jeu de l’éditeur avec la souris simulée par Slate, au départ de l’accueil, profil vierge. Sélection de Dépôt, création d’un salon privé, « Je suis prêt » puis « Lancer la partie ». Le personnage local apparaît dans `Lvl_RixeDepot`, avec son arme, le radar et le HUD. La capture F9 de 1280 × 720 montre un score de 2–2 à 9 min 46. Même départ (−1800, −1100), orientation 18°, lors des quatre lancements de mesure. Un seul hôte et des bots, sans invité. Au premier essai, PowerShell a découpé l’adresse en deux arguments. L’éditeur a repris l’accueil par défaut après une erreur d’URL puis le salon a écouté sur 0.0.0.0:17767. Aucun invité observé. Au second essai, avec l’adresse entre guillemets, Unreal et Windows ont confirmé une écoute sur 127.0.0.1:17767 et les quatre clics ont mené à nouveau à Dépôt. Les deux tests sont terminés.
- Point à distinguer dans l’accueil, la sélection de Dépôt suivie de « Jouer en local » a laissé la partie dans `Lvl_ArenaShooter`. La sélection a bien pris effet via « Créer un salon privé ». Ce comportement de menu reste inchangé.
- Les journaux de captures avant et après contiennent chacun 20 erreurs génériques `Condition failed` avant la session de jeu. Les quatre journaux de mesures signalent des erreurs des extensions Python de l’éditeur (ToolsetDefinition, AgentSkill) et la même règle manquante pour `GameFeatureData`. Des avertissements Blueprint sur la propriété GI de WBP_RixeMenu et un avertissement de compilation dans RixeAudio.cpp sur `Virtual_Accept` restent à examiner séparément. Aucun de ces points n’a été corrigé ici.

Pas de paquet Windows testé sur cette révision, de second PC, de VM, de serveur dédié ou de validation humaine. Le niveau d’ambition artistique reste à apprécier sur les images et en partie. Aucun label AAA ni validation de phase.
