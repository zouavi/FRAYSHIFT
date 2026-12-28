# FRAYSHIFT · Stand de tir et Arène
27 décembre 2026 · Étape 04 · Windows Development privé

**Équilibré est le meilleur point de départ sur ce PC.** Le stand atteint 144,1 FPS et Arène 86,9 FPS sur les parcours courts. Sur Arène, le 1 % bas atteint 60,9 FPS dans ce réglage. Ultra reste trop lent avec 22,9 FPS au stand et 18,5 FPS sur Arène. Les deux parcours depuis l’accueil fonctionnent dans le paquet final. Les deux fichiers non commités de la copie d’origine sont intacts.

## Ce qui a changé

La branche locale `codex/stand-arene-27` contient la passe du stand et de l’Arène. Elle part de `bd825b8`, tête vérifiée de la [PR #444](https://github.com/zouavi/FRAYSHIFT/pull/444) encore ouverte. La branche principale était à `d9d1692`. Le jeu et les mesures de cette étape n’incluent pas les travaux séparés sur Dépôt, Estuaire, les correctifs ou les GPU.

- `4d2c3dd` sauvegarde la retouche d’Arène. Galerie vitrée au nord, auvent au sud, structure des passerelles, éclairage court sous les bras et dans l’arche ouest, ajustements du ciel et du soleil. Le comportement propre à Arène reste celui de cette copie.
- `fe70dc1` habille le stand. Une galerie de contrôle vitrée fait face aux baffles acoustiques. La charpente porte un auvent, l’enseigne reçoit un cadre et le blason du fond repose sur un support. Les finitions en acier peint, les dalles sèches et les nuages peints entrent en jeu à partir du niveau 3 du groupe d’ombrage. Le niveau 4 ajoute les fixations et renforce les normales. La lumière arrive de côté. Le soleil est à 5 650 K, avec une source de 1,65° et une intensité d’ombre de 0,91. La lumière du ciel est à 1,18 et la correction d’exposition à −0,30.
- `8249457` recule les deux montants du fond de 6 cm, remonte les nervures et leurs attaches et vérifie les six travées autour de leur axe réel, à x = 300 cm. La limite de hauteur des détails au fond est strictement supérieure à 400 cm.

Dans le code, seuls `RixeArtDirection.cpp`, `RixeSceneDetail.cpp` et `RixeSceneDetailTests.cpp` changent. Les éléments ajoutés sont locaux et décoratifs, sans collision, chevauchement, effet de navigation ni ombre propre. Le réglage du soleil agit sur les ombres de la géométrie existante. Les cibles, départs, repères, règles de jeu, cartes, configuration et rotation n’ont pas changé.

## Parcours et lisibilité

Deux lancements du paquet final avec un profil vierge et des clics simulés par Slate ont vérifié le parcours depuis l’accueil. Le bouton du stand de tir ouvre `Lvl_RixeRange`. Jouer en local ouvre `Lvl_ArenaShooter`. Le jeu signale dans les deux cas le personnage `BP_ShooterCharacter_C`. L’arme, le HUD et les repères apparaissent. La vue d’Arène montre aussi la galerie nord et les bots au combat.

Les preuves locales de l’étape 04 comprennent 20 paires de PNG. La ligne de tir et la passerelle sont disponibles aux six préréglages. La piste, le retour vers l’auvent, le passage central et la porte ouest sont disponibles en Équilibré et Ultra. Les commandes de placement et les relevés de position et d’orientation correspondent entre versions. Les caméras utilisent `BugItGo` en mode fantôme pour les comparaisons. Les sessions de mesure et les deux parcours depuis l’accueil n’emploient pas ce placement. Le temps de jeu, les tirs, les bots et l’ouverture de la porte varient.

**Stand.** Les ombres traversent la piste, les appuis des cibles et les silhouettes bleues se détachent sur le sol plus sombre. En Ultra, les lames du mur droit, les fixations, les dalles, le métal patiné et les nuages sont visibles. La répétition du motif au sol et la simplicité des immeubles lointains se remarquent. Certaines mentions blanches de points de vie manquent de contraste à gauche. Vu de derrière, le texte des cibles reste inversé. Le haut du titre se trouve partiellement hors cadre et derrière le score au départ. Les consignes restent visibles.

**Arène.** Les lampes éclairent les faces inférieures et une partie du sol. Le pilier central conserve une zone foncée. Le repère 03 et l’axe de la passerelle restent dégagés. La porte ouest ne permet pas une mesure fiable du contraste sur un adversaire en mouvement. Aucun changement de placement supplémentaire n’a été retenu.

Luma moyenne des PNG en niveaux de gris sur 255, dans deux rectangles fixes en pixels, origine en haut à gauche. Ces relevés décrivent l’image et ne mesurent pas la détection des joueurs.

| Zone | Équilibré avant → après | Ultra avant → après |
|---|---:|---:|
| Sol du stand, x 150–589 et y 755–809 | 154,3 → 96,4 | 156,7 → 108,7 |
| Pilier sous la passerelle, x 727–842 et y 366–441 | 37,1 → 39,7 | 26,1 → 34,7 |

## Mesures dans les paquets Windows

i5-4670K, GTX 1070, pilote 582.78, Windows 10, D3D12. Paquets `Saved\Winavant\Windows` et `Saved\Winfinal\Windows` dans la copie isolée. Les exécutables lancés viennent de `fps\Binaries\Win64\fps.exe`. Les captures et les journaux sont conservés hors Git. Le paquet intermédiaire `Winapres` a été écarté après les tests de géométrie. Les captures et les mesures avant sont celles du début de la journée. Les mesures après ont eu lieu après la reprise du soir, dans des conditions de charge et de cache potentiellement différentes.

La commande du jeu `rixe.gfx.Sweep 15 quit` enchaîne les six préréglages sur un point de départ fixe par carte, une fois par version, en 1 600 × 900 hors écran, sans son, sans VSync ni plafond FPS, avec profils séparés. Chaque fenêtre dure 15 s, première seconde exclue. Les mesures sont indépendantes des captures. Les chiffres se lisent avant → après. Le « 1 % bas » du jeu correspond à 1 000 divisé par le 99e centile des temps d’image en millisecondes.

### Stand de tir

| Préréglage | FPS moyens | 1 % bas en FPS | P99 en ms | Pic en ms | Images > 50 ms |
|---|---:|---:|---:|---:|---:|
| Ultra performance | 119,0 → 201,0 | 31,6 → 105,9 | 31,64 → 9,44 | 139,93 → 33,8 | 9 → 0 |
| Performance | 119,8 → 148,6 | 83,1 → 119,6 | 12,04 → 8,36 | 24,34 → 9,6 | 0 → 0 |
| Équilibré | 108,6 → 144,1 | 57,9 → 118,4 | 17,26 → 8,45 | 21,69 → 10,34 | 0 → 0 |
| Qualité élevée | 54,1 → 62,4 | 27,9 → 54,9 | 35,79 → 18,2 | 93,3 → 19,86 | 4 → 0 |
| Très haute qualité | 39,7 → 46,0 | 21,9 → 42,4 | 45,7 → 23,58 | 70,02 → 24,22 | 5 → 0 |
| Ultra | 20,3 → 22,9 | 14,7 → 21,9 | 67,81 → 45,74 | 108,56 → 46,94 | 98 → 0 |

### Arène

| Préréglage | FPS moyens | 1 % bas en FPS | P99 en ms | Pic en ms | Images > 50 ms |
|---|---:|---:|---:|---:|---:|
| Ultra performance | 63,5 → 107,8 | 28,3 → 52,7 | 35,36 → 18,98 | 73,25 → 62,81 | 6 → 3 |
| Performance | 59,8 → 88,4 | 27,1 → 62,1 | 36,93 → 16,11 | 50,52 → 19,45 | 1 → 0 |
| Équilibré | 54,0 → 86,9 | 17,9 → 60,9 | 55,86 → 16,42 | 87,55 → 22,59 | 10 → 0 |
| Qualité élevée | 41,4 → 46,0 | 20,0 → 43,3 | 50,09 → 23,07 | 115,1 → 24,11 | 6 → 0 |
| Très haute qualité | 34,1 → 35,7 | 26,1 → 33,9 | 38,35 → 29,48 | 48,01 → 30,74 | 0 → 0 |
| Ultra | 17,4 → 18,5 | 15,7 → 17,8 | 63,87 → 56,11 | 64,68 → 56,29 | 245 → 260 |

Toutes les moyennes observées sont plus hautes sur la seconde série. Les écarts, particulièrement grands sur les profils légers, ne démontrent pas un gain apporté par les retouches. Une seule série par version et la pause de plusieurs heures ne permettent pas non plus d’exclure un surcoût. Sur Arène, Ultra performance conserve trois images au-delà de 50 ms et un pic de 62,81 ms. En Ultra les 260 images mesurées dépassent 50 ms, contre 245 sur 245 avant. Le stand n’en présente aucune après, mais son Ultra reste loin de 60 FPS.

### Contrôle des réglages

Les 11 groupes moteur, la résolution interne et les indicateurs Lumen ont été rapprochés des journaux de chaque prise et de chaque mesure. Ultra performance conserve 75 % de résolution interne et les groupes ombres, éclairage indirect, reflets, post-traitement et ombrage à 0. Performance et Équilibré restent à 75 %. Les trois niveaux supérieurs tournent à 100 % avec Lumen autorisé. Ultra conserve les 11 groupes à 4. Le ray tracing matériel est indisponible sur cette GTX 1070. Aucun préréglage n’a été modifié. Une session indépendante vérifie les matériaux assignés aux composants du stand en Ultra puis leur retour aux panneaux et au ciel simples en Ultra performance.

## Vérifications et limites

- `fpsEditor Win64 Development`, client Win64 et préparation des ressources réussis. Une seule opération Unreal à la fois sous le verrou commun. Les deux tests en échec au premier passage ont identifié deux montants dépassant de 2 cm et sept pièces de la dernière travée hors des bornes du test. Après correction, 130/130 tests RIXE réussis, dont Passive, QualityLayers et MaterialQuality. Aucun contrôle de géométrie n’a été désactivé.
- `split_spec.py check` et `validate_project.py` réussis. 272 tests Python et 18 contrôles de provenance, génération OBJ et PNG incluse. Manifeste contrôlé pour 71 fichiers, avec 71 correspondances Git. Les matériaux du hall et du stand sont des originaux approuvés dans le dépôt. Arène est identifiée comme dérivée d’un exemple Epic. La géométrie emploie les formes du moteur. Aucun import, aucune publication, aucune validation de redistribution.
- Empreintes des originaux relevées dans `D:\frayshift-codex-map-finish`. Les fichiers d’origine, avant et après intervention, et les blobs du commit `4d2c3dd` ont les mêmes SHA-256. La branche `codex/arena-architecture-26` reste sur `bd825b8` avec ses deux modifications non commitées.
- `git merge-tree` ne signale aucun conflit textuel avec Estuaire `7f025be` ou avec `main` à `d9d1692`. Avec Dépôt `d1c0d2b`, deux conflits restent à résoudre. Dans `RixeSceneDetail.cpp`, conserver l’appel de Dépôt avec le niveau entier et celui du stand avec le test du niveau 4. Dans `RixeSceneDetailTests.cpp`, conserver la boucle de Dépôt, retirer l’exclusion du stand et attendre trois couches pour Dépôt et deux pour les autres cartes. Aucune fusion effectuée.
- Point de menu relevé à l’étape 03, à traiter à l’intégration. Après sélection de Dépôt, « Jouer en local » ouvre Arène. Le salon privé respecte la sélection. Aucun changement de ce parcours à l’étape 04.
- Les journaux signalent la dépréciation de `Virtual_Accept` dans RixeAudio, le calcul TSR 16 bits désactivé sur le pilote installé et des priorités de variables graphiques lors des changements de niveau. Les niveaux de modèles d’armes relevés dans les balayages sont 0, 1, 2, 3, 3, 4. Le chargement initial des commandes a pris 427 à 532 ms lors des balayages finaux. Des avertissements RecastNavMesh se trouvent également dans les journaux d’Arène avant et après. Au passage de l’accueil vers le stand, un acteur n’a pas pu être créé pendant la fermeture du monde précédent et le radar a attendu 16,23 ms pour libérer une texture. Le stand indique une horloge inactive en l’absence de règles de match. Ces points restent à examiner séparément.
- Ces fenêtres courtes sur un seul PC ne valident ni la tenue en partie complète, ni d’autres GPU, ni une version Shipping, ni l’acceptation visuelle par un joueur. Aucun essai sur deux PC, machine virtuelle ou serveur dédié. Aucune certification AAA.
