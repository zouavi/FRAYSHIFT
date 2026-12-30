# RIXE — Suivi vérifiable des phases

**Point sur les phases au 14 décembre 2026** — [État et preuves](#3-état-des-phases) · [Plan PC](docs/PC_COMPLETION_PLAN.md)
**Dépôt canonique :** `zouavi/FRAYSHIFT` (anciennement `zallyx62/FRAYSHIFT` et `zallyx62/fps-` ; les anciennes URL redirigent)  
**Référence fonctionnelle :** `spec/INDEX.md` et les fichiers `spec/*.md`. `CAHIER_DES_CHARGES_RIXE.md` est un miroir généré ; ne pas l'éditer directement.

Ce document enregistre l'avancement réellement démontré et les preuves associées. Il ne remplace ni la spécification source `spec/`, ni les consignes de travail de `CLAUDE.md`, ni le journal d'implémentation Unreal, ni le registre spécialisé des licences.

## 1. État de référence GitHub — audit du 29 novembre 2026 (snapshot pré-PR #68)

**Vérifié le 29 novembre 2026**, immédiatement après la fusion de la PR #67 et avant la création de la présente PR #68. Les valeurs ci-dessous sont le snapshot exact à cet instant (base `main` : `f8a7a1305e7573be34fb5287a27bd10ae742a92c`) :

| Élément | État vérifié |
|---|---|
| Branche canonique `main` | `f8a7a1305e7573be34fb5287a27bd10ae742a92c` |
| Branche miroir `jeu-unreal` | SHA identique à `main` |
| Branches distantes listées par l'API | 58 |
| Pull requests ouvertes | 0 |
| Protection de `main` et `jeu-unreal` | Non active : `protected=false` |
| Rulesets de dépôt retournés par l'API | Aucun |
| Validation GitHub Actions de `main` | Réussie — [exécution 46202778112](https://github.com/zallyx62/fps-/actions/runs/46202778112) |
| Synchronisation de `jeu-unreal` | Réussie — [exécution 46202778144](https://github.com/zallyx62/fps-/actions/runs/46202778144) |
| Validation GitHub Actions de `jeu-unreal` | Réussie — [exécution 46202791584](https://github.com/zallyx62/fps-/actions/runs/46202791584) |

La PR #67 corrige la description des cibles de shaders dans `UNREAL.md` pour l'aligner sur `Config/DefaultEngine.ini`. Sa validation de pull request a réussi avant fusion. Les 58 branches sont conservées : aucune branche n'a été supprimée pendant cet audit. Leur présence ne prouve pas qu'elles contiennent du travail encore nécessaire ou inutile ; ne pas les supprimer sans comparaison de leurs commits et de leurs arbres.

Les workflows verts attestent uniquement les contrôles statiques et tests d'outils définis dans `.github/workflows/validate.yml` ; ils ne compilent pas Unreal, ne valident pas les Blueprints et ne démontrent ni le réseau ni une build Windows récente.

**Limite administrative :** les protections serveur restent désactivées. L'API retourne `protected=false` pour les branches et aucun ruleset ; la lecture détaillée de la protection de branche répond `403 Resource not accessible by integration`. L'intégration GitHub disponible ne fournit pas d'action d'écriture pour les rulesets/protections ; ce point reste une opération de paramètres GitHub, non corrigible par un commit de fichiers.

**Mise à jour du 29 novembre 2026 :** les rulesets de `.github/rulesets/` ont été importés ; `main` et `jeu-unreal` renvoient `protected=true`. Le relevé ci-dessus est historique ; l'état courant et les contrôles à refaire sont dans `GITHUB_BRANCH_PROTECTION.md`.

## 1c. Snapshot GitHub du 4 décembre 2026 (historique, remplacé par le contrôle du 5 décembre)

- Branche canonique `main` : `5ee68118187b8684e2f7f545b0b51792ca14d1e7`.
- Branche miroir `jeu-unreal` : SHA identique à `main` au moment du contrôle.
- Les règles de protection `Protect main`, `Protect jeu-unreal` et `Protect tags` sont toutes actives. `main` et `jeu-unreal` sont signalées comme protégées par l'API.
- Validation de `main` : exécution #543 réussie ; synchronisation du miroir : exécution #166 réussie ; validation de `jeu-unreal` : exécution #544 réussie. Ces contrôles restent statiques et ne valident pas Unreal ou le réseau réel.
- Quatre branches de travail antérieures restent présentes et divergentes : `chore/git-lfs-tracking`, `claude/decision-online-modes`, `claude/phase3-group` et `claude/phase4-public-lobby`. Elles n'ont pas été supprimées ; leurs différences doivent être examinées avant toute décision de nettoyage.
- Secret Scanning, Push Protection et Dependabot alerts n'ont pas pu être vérifiés via les endpoints disponibles ; consulter les paramètres de sécurité GitHub.


## 1b. État de référence GitHub — audit du 24 novembre 2026 (historique)

> **Historical snapshot, superseded.** Historical state verified on 25 November 2026: `main` = `jeu-unreal` = `19c4ab5` (merge of PR #31), then PR #32 (M5 + L8) merged as `40270b4`. Superseded by the live snapshot below; always re-read GitHub before relying on branch counts.

L'état ci-dessous a été relevé directement sur GitHub avant cette PR de maintenance, au commit `345295ea2ab8d2b6417f1b81f4e3d0d26290cbf1`.

| Élément | État vérifié |
|---|---|
| Branche de référence | `main` |
| Branche miroir | `jeu-unreal` |
| SHA de référence des deux branches | `345295ea2ab8d2b6417f1b81f4e3d0d26290cbf1` |
| PR ouvertes | 0 à l'ouverture de cet audit |
| Fichiers suivis | 589 |
| Entrées de l'arborescence récursive | 944, dossiers compris |
| Assets Unreal | 536 `.uasset` et 3 `.umap` |
| Fichiers sous `Content/` | 541 |
| Somme des tailles des fichiers suivis | 165 779 240 octets ; ce n'est ni la taille du clone ni celle de tout l'historique Git |
| Blobs Git strictement identiques | Aucun doublon détecté |
| Validation du dépôt | Réussie — [exécution 45291809769](https://github.com/zallyx62/fps-/actions/runs/45291809769) |
| Synchronisation du miroir | Réussie — [exécution 45291809767](https://github.com/zallyx62/fps-/actions/runs/45291809767) |

L'arborescence récursive a été récupérée intégralement, sans troncature. La comparaison des blobs ne détecte que les fichiers strictement identiques ; elle ne révèle pas les doublons fonctionnels à l'intérieur des Blueprints ou des assets Unreal.

**Snapshot vérifié au début de la consolidation du 28 novembre 2026 (historique) :** `main` = `jeu-unreal` = `99689e41c2affd4476e42750830e64594ed82e58` ; 40 branches distantes ; 0 pull request ouverte. Les workflows #163 (`main`) et #164 (`jeu-unreal`) avaient réussi sur ce SHA. Ce relevé est remplacé par le snapshot live ci-dessous.

**Snapshot historique — commit `c789c248ef68792ff8e226454137f8fd30282739` (28 novembre 2026) :** `main` = `jeu-unreal` = `c789c248ef68792ff8e226454137f8fd30282739` ; 45 branches distantes ; 0 pull request ouverte. La synchronisation du miroir (#51) avait réussi, mais les validations #178 (`main`) et #179 (`jeu-unreal`) échouaient à `Validate specification aggregate` : `CAHIER_DES_CHARGES_RIXE.md` contenait une mise à jour de la section 12 absente de `spec/012-chronologie-maitresse-et-ordre-obligatoire-de-re.md`. Cette divergence a ensuite été corrigée et les validations ont repassé au vert ; cet ancien état n'est plus l'état courant. Les deux branches renvoyaient alors `protected=false` et aucun ruleset n'était retourné par l'API.

**Snapshot vérifié après PR #58, juste avant ce lot documentaire (28 novembre 2026) :** `main` = `jeu-unreal` = `91d74ff0ec134c858258e9c81a3a0809e7e42aa1` ; 49 branches distantes ; 0 pull request ouverte. La validation `main` #46186280597, la synchronisation du miroir #46186280645 et la validation `jeu-unreal` #46186293450 ont toutes réussi. Aucun fichier ni asset n'a été supprimé. Les branches `main` et `jeu-unreal` renvoient toujours `protected=false` et aucun ruleset n'est configuré ; leur protection GitHub n'est donc pas active. Ce relevé est daté et doit être revérifié après toute modification ultérieure du dépôt.

### Branches historiques

À la date de référence, le dépôt comptait 14 branches : `main`, `jeu-unreal`, dix anciennes branches `docs/*` et deux branches `maintenance/*`. La comparaison déjà effectuée des dix branches documentaires avec `main` n'a révélé que des différences documentaires et l'ancien fichier `Tools/.gitignore`, déjà supprimé de `main`. Leurs pull requests associées sont fusionnées ; elles peuvent être supprimées après vérification finale de leurs références.

Les deux branches `maintenance/*` sont divergentes par rapport à `main` selon l'API GitHub. Leurs arbres finaux n'ont pas été certifiés identiques et elles n'ont pas de pull request ouverte. Elles sont conservées : ne pas les supprimer avant d'avoir comparé précisément leurs arbres et récupéré tout changement utile. La suppression des pointeurs de branches n'est pas disponible via l'intégration utilisée pendant cet audit.

**Update 25 November 2026:** the four `maintenance/*` branches were squash-merged through PRs #15, #21, #22 and #23, which is why GitHub reports them as divergent. A per-file comparison shows that `main` contains all of their changes; no unmerged work remains on them. They can be deleted with the owner's approval.

La règle du cahier des charges reste inchangée : `main` est la branche canonique et `jeu-unreal` est un miroir, pas une branche de développement indépendante.

### Protection GitHub

GitHub renvoie `protected=false` pour les deux branches et aucun ruleset n'est présent dans la réponse de l'API. L'intégration ne permet pas de lire le point de terminaison détaillé de protection. La protection côté serveur n'est donc pas confirmée : ne jamais présenter ces branches comme protégées.

**Mise à jour du 29 novembre 2026 :** cette limite est levée (protections actives, voir `GITHUB_BRANCH_PROTECTION.md`) ; elle est conservée ici comme historique.


## État historique vérifié sur GitHub — 5 décembre 2026

Contrôle effectué après la fusion de la PR #173. Le dépôt canonique est désormais `zouavi/FRAYSHIFT`.

| Élément | État vérifié |
|---|---|
| `main` | `15a9d19d609f1adf5832029cd29ef8c3594972fe` |
| `jeu-unreal` | SHA identique à `main` au moment du contrôle |
| Rulesets | `Protect main`, `Protect jeu-unreal` et `Protect tags` actifs |
| Protection de `main` et `jeu-unreal` | `protected=true` |
| Pull requests ouvertes | 0 au moment du contrôle |
| Branches distantes | 8 au total : `main`, `jeu-unreal` et six branches de travail |

Branches de travail présentes au moment du contrôle : `chore/git-lfs-tracking`, `ci/workflow-timeouts`, `claude/decision-online-modes`, `claude/phase3-group`, `claude/phase4-public-lobby` et `docs/agent-eos-status-2026-12-05`. Leur présence ne dit pas si leur contenu doit être conservé, fusionné ou supprimé ; comparer chaque branche avec `main` avant toute décision.

Validations associées au commit courant :

- [Validation de `main` — exécution 47564456895](https://github.com/zouavi/FRAYSHIFT/actions/runs/47564456895) : réussie.
- [Synchronisation du miroir — exécution 47564456881](https://github.com/zouavi/FRAYSHIFT/actions/runs/47564456881) : réussie.
- [Validation de `jeu-unreal` — exécution 47564475219](https://github.com/zouavi/FRAYSHIFT/actions/runs/47564475219) : réussie.

Ces workflows vérifient les contrôles statiques et outils configurés dans le dépôt. Ils ne compilent pas Unreal, ne prouvent pas la compilation des Blueprints, ne vérifient pas une build Windows récente et ne démontrent pas le jeu sur deux machines ou sur Internet.

**Sécurité GitHub :** l'état de Secret Scanning, Push Protection, Dependabot alerts et Private vulnerability reporting n'a pas pu être lu via l'intégration disponible. Ces paramètres restent à confirmer directement dans GitHub Settings ; leur état n'est pas présumé actif ou inactif.


## 2. Autorité de la spécification

La source de vérité fonctionnelle est composée de `spec/INDEX.md` et des fichiers de section `spec/*.md`. Elle contient **89 sections principales numérotées** (sections 1 à 89). `CAHIER_DES_CHARGES_RIXE.md` est un miroir agrégé généré depuis ces fichiers : il ne doit pas être édité directement. `ROADMAP.md` résume l'ordre des phases ; le présent suivi consigne les preuves et blocages réellement observés.

- Les exigences approuvées, exclusions, décisions, priorités, dépendances et critères d'acceptation sont définis dans `spec/` et les registres de décisions qui la complètent.
- Aucune exigence approuvée ne peut être supprimée, rétrogradée ou rendue facultative sans décision explicite du propriétaire.
- Avant une tâche, rechercher les exigences concernées dans `spec/INDEX.md`, puis lire intégralement les sections pertinentes et leurs dépendances.
- Pour un audit global, une vérification d'originalité ou un travail transversal, étendre l'analyse à la spécification entière et aux registres de décisions applicables.
- En cas de chevauchement, rattacher le travail au système propriétaire existant et conserver les références croisées. En cas de contradiction entre décisions approuvées, demander un arbitrage plutôt que deviner.

## 3. État des phases

**Phases 0 and 1 were accepted by the owner on 24 November 2026; no other phase is declared validated.** Les anciens essais dans l'éditeur et les contrôles statiques GitHub ne remplacent pas les preuves exigées par le cahier des charges.

| Phase | Critère à démontrer | Statut | Preuve ou blocage actuellement enregistré |
|---|---|---|---|
| 0 — Sécurisation et état des lieux | Sauvegardes vérifiées, audit de l'environnement, état reproductible et blocages identifiés | **Validée** (owner acceptance, 24 Nov 2026) | Evidence recorded in section 8 (verified backup, environment audit, secret scan) |
| 1 — Première boucle FPS Windows jouable | Build Windows empaquetée et partie complète reproductible sur une carte pilote | **Validée** (owner acceptance, 24 Nov 2026) | Packaged Development build `aeaf808` tested locally with bots (section 8); not distributed, no network test (network tests belong to Phase 2) |
| 2 — Fondations FPS et réseau | Boucle stable sur Arena, autorité serveur, bots, mesures et essais réseau progressifs | **En cours, non vérifiée** | Détail par critère ci-dessous. |
| 3 — Profil local et connexion privée | Profil et amis persistants, codes manuels, confidentialité sans service central | **Non vérifiée** | §§78–90, 106, 150, 190, 191, 211, 215 et 223. Sur un PC, aucun client ne reçoit l’adresse d’un autre client (§223). Vérifier la connexion entre deux PC, avec les alias. |
| 4 — Hébergement par les joueurs et les communautés | Hôte joueur stable, installation du serveur dédié et connexions depuis plusieurs réseaux | **Non vérifiée** | Cible `fpsServer` et [guide](docs/DEDICATED_SERVER.md) (§96), modération (§§107, 133, 182). Aucun exécutable dédié testé (#253). |
| 5 — Progression et sauvegardes locales | Persistance, migration, récupération, export chiffré et réinitialisation | **Non vérifiée** | §§81–85, 92, 95, 106, 120–122, 124, 171, 177, 189, 202, 224, 225 et 244. Vérifier les XP sur deux machines (#255) et la restauration sur un second PC (#254). |
| 6 — Qualité et préparation de l’alpha | Non-régression, performances multi-matériels, droits, build Shipping sur système propre et retour arrière | **Non vérifiée** | Mesures Development (§§159–160, 170, 219, 222), limites du propriétaire atteintes (§§237 et 238). Paquet Shipping de `b42195e` joué par un hôte et un client sur le PC de développement (§220). Test.10 publique en Shipping (§233). Droits tranchés (§230). ZIP privé antérieur `9bd404c` (§251), puis `f10f6a4` contrôlé, avec deux manches bots achevées (§262). Reste à jouer des parties humaines, le lancer sur un Windows propre (#257) et mesurer sur un autre matériel. |
| 7 — Version PC Windows | Périmètre 1.0 intégré, testé, documenté et accepté | **Non vérifiée** | [Périmètre approuvé](DECISIONS_PC_SCOPE_2026-12-12.md). Le Jeu d’armes a été gagné en paquet sur l’échelle complète (§216), puis l’hôte est revenu à l’accueil et a lancé une partie par équipes sans relancer le jeu (§§187, 216 et 223). Interface, couleurs, historique et passe visuelle : §§239 à 247. État de chaque exigence : [tableau 1.0](docs/WINDOWS_1_0_REQUIREMENTS.md). Restent ouverts l’élimination au corps à corps et l’essai sur deux machines (#262), la lisibilité des couleurs (#263) et la finition des cartes (#293). |
| 8 — Steam Deck | Partie sur matériel physique via Proton | **Différée** | Validation formelle de la phase 7 requise. |
| 9 — Consoles | Accès, certification, licences, budget et tests réels | **Différée** | Phases 7 et 8 et accord du propriétaire requis. |

### Phase 3 — alias et révocation d’une invitation sur Arena (20 décembre 2026)

Le paquet Windows Development correspondant à `d137333` a passé les sept contrôles de `Tools/net_private_game_test.py --build <Windows>` sur un PC sans rendu. Le test utilise quatre processus avec des dossiers utilisateur distincts et des pseudonymes fictifs. L’adresse seule est refusée. Le code donne accès à la partie. Après révocation, une nouvelle tentative avec la même copie du code échoue et l’invité présent reste connecté. Les deux tableaux de scores montrent les mêmes alias distincts.

Le test confirme la lecture des deux pseudonymes locaux et cherche ces noms et les identifiants de profil de 32 caractères dans les journaux des autres processus. Aucun trouvé. Les journaux de développement peuvent contenir des options de connexion privées, dont `RixeKey`. Les garder en local. Cette observation ne vérifie ni le contenu de tous les paquets ni la confidentialité des adresses entre clients sur des machines distinctes.

### Phase 3 — code privé et révocation sur Dépôt (20 décembre 2026)

Sur le même paquet Development Windows correspondant à `d137333`, le test des invitations a également passé les sept contrôles sur Dépôt, avec des profils isolés et sans rendu, exclusivement sur `127.0.0.1`. Le lanceur de vérification a sélectionné `/Game/Rixe/Maps/Lvl_RixeDepot` et demandé la liaison sur l’adresse locale. Les journaux ont confirmé le chargement de Dépôt par l’hôte et l’invité. Après révocation, l’invité était toujours connecté et une nouvelle tentative avec le même code a été refusée. Aucun fichier de code de test ne subsistait après l’essai.

Aucun journal brut, pseudonyme réel ou code n’est publié. Le test à deux PC et sur deux réseaux reste ouvert (#250) ; cette preuve locale ne valide pas toute la phase 3.

### Phases 3, 4, 5 et 7 — partie privée, modération et Jeu d’armes sur un PC (20 décembre 2026)

Base `064e3f7` sur Windows, UE 5.8, Arena, éditeur sans rendu. Le module existant provient de la copie Estuaire à l’arborescence Git identique. Aucun changement de code du jeu.

- `Tools/net_gate_test.py` a réussi ses 4 contrôles. Après exclusion, l’invité a tenté de reprendre la même place avec le même code. Le serveur a refusé la connexion et l’hôte est resté seul.
- `Tools/net_moderation_test.py` a réussi ses 7 contrôles, dont l’exclusion par un modérateur, le maintien du témoin connecté et la persistance du bannissement après redémarrage. Le premier lancement à froid a dépassé 90 s avant l’écoute du serveur. Le second a utilisé le délai standard de 300 s.
- `Tools/match_rules_test.py --editor D:/UE_5.8 --case gungame --time-limit 90 --rename --tag nova20` a réussi ses 14 contrôles. Le premier client a changé de pseudo au palier 1. Les trois tableaux de fin de manche contenaient chacun les trois joueurs, sans doublon. Les deux clients ont suivi la relance sans reconnexion. Le pseudo de test a repris sa valeur de profil à la manche suivante.
- Les 68 tests Unreal de la suite RIXE ont réussi (code de sortie 0), dont les tests de profil local et de sauvegarde.
- Les 54 tests Python de `unittest discover -s Tools` ont réussi, dont quatre tests sur les traces de changement de pseudo.
- Sur une compilation locale réservée aux essais (`-ProjectDefine:RIXE_TEST_AIM=1`), `Tools/match_rules_test.py --editor D:/UE_5.8 --case gungame --time-limit 600 --aim --require-win --tag win20` a réussi ses 21 contrôles. En 213 s, le serveur a compté dix éliminations entre joueurs, couvrant les huit armes. Au palier 8, le pistolet a donné la victoire au tireur avant la limite de temps. Les deux clients ont suivi la relance. Les 123 relevés des trois processus montrent des compteurs de carrière et des XP inchangés, conformément aux règles du mode.
- `Tools/split_spec.py check` et `Tools/validate_project.py` ont réussi avec les dépendances du dépôt.

Limites — trois joueurs, sans renommage au-delà du premier palier. Les journaux du mode `-game` signalent des erreurs de démarrage GameFeatureData et Python des plugins Unreal (ToolsetDefinition, AgentSkill) hors des contrôles réseau. Aucun essai empaqueté ou entre PC distincts dans cette série. Statut des phases inchangé.

### Phase 2 — coupure et reconnexion sur Arena et Dépôt (20 décembre 2026)

Base `8bbe15a`, UE 5.8, Windows Development empaqueté, un PC, un hôte et deux clients sans rendu. Le premier essai sur Dépôt a révélé une lecture de l’ancien état de partie par le HUD du client reconnecté. Le contrôle renforcé a ensuite détecté sur les deux cartes une lecture du contrôleur d’un bot après destruction du personnage. Le client libère désormais les références à son ancien état sans écraser un éventuel remplaçant. Le gestionnaire de bots laisse le moteur supprimer le contrôleur avec le personnage.

Après correction, `Tools/net_conditions_test.py --build <Windows> --map depot --profile bad` et le même essai avec `--map arena` ont réussi. Le client A subit la simulation réseau et une suspension de 45 s. B reste connecté. Un nouveau processus A2 rejoint ensuite la partie. Les deux clients suivent la relance suivante et détectent le départ de l’hôte sans quitter le jeu.

| Carte | Aller-retour médian A / B / A2 (ms) | Délai avant exclusion de A (s) | Départ de l’hôte détecté par B (s) |
|---|---|---|---|
| Dépôt | 359,7 / 26,0 / 362,6 | 30,5 | 60,6 |
| Arena | 363,8 / 24,9 / 362,4 | 30,3 | 60,9 |

Les contrôles ont vérifié les cartes chargées et les journaux des quatre processus par essai. Les 69 tests Unreal et 58 tests Python ont réussi. Une exécution finale par carte, avec limite de score à 20 et délai serveur à 30 s. Ces essais locaux ne valident ni Internet ni la disparition définitive de la sortie intermittente de Dépôt (#296).

### Phase 2 — preuves par critère au 26 décembre 2026

Référence du suivi : `main` et `jeu-unreal` à `a8a39b0`. Chaque entrée conserve le commit et les conditions de son essai. Les expériences EOS, dont les §§65–74, sont historiques. La [décision du 6 décembre](DECISIONS_ZERO_DATA_2026-12-06.md) s’applique depuis le §78 et le retrait figure au §150.

| Point du §12.2 | Preuve disponible | Vérification restante |
|---|---|---|
| 1. Boucle pilote | §§8, 26, 37, 48, 75–76. Partie locale, fin de manche et redémarrage. 28 essais automatiques en paquet, dont ceux des commandes, sont passés (§251). | Rejouer le parcours à la main sur le paquet candidat, HUD en mouvement compris. |
| 2. Autorité serveur | §§9–24, 30–31, 36–40, 130–131. Correctifs ciblés du score, des actions et de la réplication. Même résultat chez l’hôte et le client avec latence et pertes (§223) et après une coupure (§§191 et 211). | Deux machines (#250). |
| 3. Déplacements et interactions | §§44, 55–57. Prédiction du déplacement, glissade, franchissement et portes. | Deux machines (#250). Les vues de l’hôte et de deux clients ont été comparées sur un paquet, et les balles n’arrêtent plus leur propre tireur (§223). |
| 4. Équipes et bots | §§20, 54, 99 et 157. Chevauchements observés sans blocage prolongé reproduit. | Deux machines (#250). Les places et les équipes concordent chez l’hôte et les clients avant et après une relance (§223). Les personnages traversent réellement les cibles d’Arena depuis la [PR 399](https://github.com/zouavi/FRAYSHIFT/pull/399) (§217, #292). |
| 5. Réseau progressif | §§59, 61–63, 76, 89 et 152. Boucle locale et VM sur une machine. | [Deux PC et réseaux distincts](docs/TWO_PC_TEST.md) (#250). La fermeture intermittente (#296) n’a pas été reproduite depuis ; l’arrivée pendant une relance est corrigée (§235), ainsi que le HUD affiché deux fois (§252). |
| 6. Budgets provisoires | §§53, 64 et 158–160. À 20 personnages, Arena atteint 16,93 ms au 95e centile pour une cible de 16,7 ms. Mesures suivantes aux §§170, 218, 219 et 222. Le propriétaire a relevé les limites du thread de jeu à 20 personnages le 24 décembre ; les deux cartes les respectent (§§237 et 238, #251 fermée). | Autre matériel. [Comparer les captures](docs/PHASE2_BENCHMARK.md) avec le même préréglage et la même population après un changement. |
| 7. Classé | Exigence maintenue au §12.2. Aucun mode classé dans le code, la configuration, les Blueprints et les écrans (§223). | Conserver le classé désactivé et refaire ce contrôle sur la build candidate. |

La carte pilote suffit pour le critère de phase 2. Depot et les modes retenus restent à vérifier avant l’alpha. Les [anciens résumés](https://github.com/zouavi/FRAYSHIFT/blob/34ca7cf/SUIVI_PHASES_RIXE.md#3-état-des-phases) sont conservés dans l’historique.

## 4. Portée des contrôles automatisés

Le workflow `.github/workflows/validate.yml` exécute `python Tools/split_spec.py check`, installe les dépendances épinglées de `Tools/requirements.txt`, puis lance `python Tools/validate_project.py`. Le validateur contrôle notamment l'index et l'ordre des sections, la structure du cahier, la syntaxe des scripts Python et du prototype JavaScript (si Node est disponible), l'équilibre des délimiteurs DSL, les références de plugins et leur portée, les cartes/classes Unreal configurées et les assets associés, les paramètres réseau/entrée suivis, les métadonnées d'armes ainsi que les générateurs d'assets (smoke tests OBJ/PNG). Le périmètre exact reste défini dans le workflow et le script.

Un résultat vert signifie uniquement que les vérifications statiques et les tests de génération exécutés ont réussi. Il ne prouve pas que le projet a été ouvert dans Unreal Engine, que les Blueprints ou shaders compilent, que le serveur dédié peut être construit, que le réseau fonctionne, ni qu'une build Windows est jouable.

Une exécution GitHub Actions réussie ne suffit jamais à déclarer une phase validée.

## 5. Preuves obligatoires pour chaque tentative de validation

Pour chaque critère de phase testé, enregistrer :

- La phase et le critère d'acceptation exacts.
- La branche et le SHA du code du jeu réellement testé, séparément de tout commit documentaire.
- La version d'Unreal, la configuration (Development/Shipping), la plateforme et le matériel pertinent.
- La build ou l'artefact exact et son emplacement ou lien vérifiable, si produit.
- La procédure reproductible, le nombre de joueurs/clients, la topologie réseau et les conditions du test.
- Le résultat observé : réussi, échoué, non exécuté ou non vérifié ; joindre les journaux et artefacts utiles.
- Les régressions, limites, blocages et actions correctives.
- La décision explicite de franchissement ou non du critère, avec responsable et date.

Ne jamais transformer un commit documentaire, un contrôle Python, une synchronisation Git ou un test PIE isolé en preuve de build Windows, de fonctionnement sur Internet ou de franchissement de phase.

## 6. Mise à jour du suivi et prochaine action vérifiable

Mettre à jour ce registre dans le même lot de travail lorsqu'un test réel, une modification du dépôt ou un changement de statut intervient.

- Récupérer à nouveau les têtes des branches et les résultats des workflows ; ne jamais présenter un ancien relevé comme l'état courant.
- Distinguer le SHA documentaire du SHA exact du code testé.
- Conserver le statut **Non vérifiée** tant que toutes les preuves du critère ne sont pas disponibles.
- Indiquer explicitement les contrôles non exécutés et leur raison.
- Ne pas laisser entendre qu'une surveillance automatique continue entre les sessions est en place.

**Prochaine action au 23 décembre 2026** — Choix du propriétaire sur le coût du processeur à 20 personnages (§222, [#251](https://github.com/zouavi/FRAYSHIFT/issues/251)), puis essais sur deux PC et deux réseaux ([#250](https://github.com/zouavi/FRAYSHIFT/issues/250)). Les trois derniers contrôles de la phase 2 qu'un seul PC permettait sur un paquet sont faits (§223).

## 7. Correctif technique ciblé — 24 novembre 2026

**Pull request :** [#23 — restauration de la visibilité des armes après la visée](https://github.com/zallyx62/fps-/pull/23)

- **Fichier corrigé :** `Tools/dsl/scope_apply.dsl`. À la désactivation de la lunette, les meshes d'armes en vue subjective sont maintenant réaffichés, comme le mesh du personnage. Ils restent masqués uniquement pendant l'affichage de la lunette.
- **Validation renforcée :** `Tools/validate_project.py` vérifie désormais l'équilibre des parenthèses et la fermeture des chaînes de caractères dans les scripts de `Tools/dsl/`, puis contrôle la règle de visibilité des armes pour prévenir cette régression.
- **Commit du correctif DSL :** `3df8b0ddc8707556821c96780e42b5527e10db0e`.
- **Commit contenant les nouveaux contrôles :** `fa9cacf82941c80f4516fd4cd1b5635a9ace3a83`.
- **Merge note:** PR #23 was squash-merged into `main` as `d0c3b23`; the two commits above exist only on the PR #23 branch.
- **CI :** validation GitHub Actions n° 81 réussie — [exécution 45294161509](https://github.com/zallyx62/fps-/actions/runs/45294161509). Les contrôles statiques et tests de génération ont réussi.

**Limite de preuve :** aucun chargement du projet dans Unreal, aucune compilation de Blueprint, aucun test de la visée en jeu et aucune build Windows n'ont été effectués dans cette opération. Le contrôle DSL vérifie la structure et la règle ciblée ; il ne remplace pas le compilateur ni l'exécution Unreal. À la date de la PR #23, les phases 0 à 7 restaient donc **Non vérifiées** et aucun critère de phase n'est déclaré franchi.

## 8. Phase 0–1 evidence — Windows Development build (24 November 2026)

**Branch:** `phase1/windows-dev-build` (based on `main` @ `d0c3b23`). **Status of phases 0 and 1:** accepted by the owner on 24 November 2026 (see the end of this section).

### Phase 0 — backup and environment

- Backup `D:\RIXE_Backups\fps58-20261124-082425.tar` (982 entries, read back and verified). The local folder `D:\fps 5.8` matched `main` @ `d0c3b23` (content and config identical; only CRLF noise, `git diff -w` empty).
- Environment: Unreal Engine 5.8 (`D:\UE_5.8`), Visual Studio 2022, Windows 10 Enterprise 19045, 4 cores / 16 GB RAM, NVIDIA GTX 1070 (driver 582.28). `GameplayStateTree` forces a code build of the game target.
- Secret scan of tracked files: no secret found. Untracked `RixeSource/` (OBJ/PNG sources) is left out of Git.

### Code commits (game code, separate from this documentation commit)

| Commit | Change |
|---|---|
| `006a31c3c7ea7828d3793a278ac4acc3aad21a3d` | Asset Manager rule for `GameFeatureData` (unblocks the cook); MCP plugins (`ModelContextProtocol`, `MCPClientToolset`, `AllToolsets`) restricted to the Editor target, so the game no longer ships the MCP runtime / HTTP server |
| `04355ca095651a8c48769a276224feffef8ad4f7` | `GameFeatureData` rule marked editor-only (removes a handled ensure at game startup) |
| `34eeea3335fc95905c3c90ad08b696e924e6c4f6` | Broken asset references removed (`BP_WobbleTarget` material override, stale `SM_DoorFrame_Edge` path); `BP_RixeMatchRules` not spatially loaded |
| `aeaf8088656f08e4a2f9c26826c4cc457c6230b1` | `ScoreLimit` override on the arena instance (75) reset to the class default **20**, per owner decision of 24 Nov 2026 |

### Builds (RunUAT BuildCookRun, Win64, Development, cook + stage + pak + archive)

| Code commit | Result | Output (local only, not distributed) |
|---|---|---|
| `d0c3b23` | **Failed** (ExitCode 25, missing `GameFeatureData` rule) | — |
| `006a31c` | Successful, cook 0 errors / 0 warnings | `D:\RIXE_Builds\dev-006a31c` |
| `04355ca` | Successful | `D:\RIXE_Builds\dev-04355ca` |
| `34eeea3` | Successful, cook 0 errors / 0 warnings | `D:\RIXE_Builds\dev-34eeea3` |
| `aeaf808` | **Successful**, cook 0 errors / 0 warnings, ~965 MB | `D:\RIXE_Builds\dev-aeaf808` |

No MCP module appears in the staging manifests of `aeaf808`. **No download link exists**: the build is not published, because the licence audit (specification section 25) blocks any distribution.

### Tests

Map `Lvl_ArenaShooter`, mode `BP_ShooterGameMode`, single local player plus bots on both teams. Launch: `fps.exe -windowed -ResX=1280 -ResY=720 -log`.

1. **Packaged `aeaf808`, unattended run** (24 Nov 2026, 09:01–09:09 UTC; log and screenshots in `D:\RIXE_Builds\evidence-aeaf808`): 6 victories in about 7 minutes ("VICTOIRE DE L'EQUIPE ROUGE/BLEUE" at 09:03:11, 09:04:17, 09:05:21, 09:06:27, 09:07:38 and 09:08:44), each followed about 6 s later by `ProcessServerTravel` to the arena. Screenshots show the victory banner with **ROUGE 20** (09:07:39, 09:08:45) and a reset score after the restart (09:08:00). The game was closed with a normal window close and the log ends with `LogExit: Exiting.`. No missing package, no ensure, no Blueprint script error and no crash.
2. **Hands-on play on packaged `04355ca`** (computer use, approved by the owner): movement, mouse look, shooting (ammo bar decreases), reload (R), damage taken, death and respawn, and the team score increasing in the HUD. Victory was not reached in that run because the limit was still 75. Victory at the limit was then confirmed on `aeaf808` (test 1).
3. Earlier supporting runs: unattended run on packaged `006a31c` (two victories and restarts) and a PIE run (victory and ServerTravel).

### Known non-blocking issues (recorded, not fixed)

- 24 `LogRHI: Error: Failed to create compute pipeline` (D3D12 SM6) at startup on the GTX 1070; the game keeps running normally.
- Debug StateTree text ("Attacking in Place", "No LoS", …) is drawn above bots in Development builds.
- After each restart: `LogCrowdFollowing: Unable to find RecastNavMesh`, `OSS: Cannot create session 'GameSession': session already exists`, and `SpawnActor failed because we are in the process of tearing down the world`.
- `NPC stuck` messages on `BP_WobbleTarget`.

### Limits of this evidence

- Single machine, single local player and bots only. **This is not a network, multi-machine or Internet test.**
- No test from a clean machine, no Shipping build, and no verified download link.
- The score is the prototype elimination counter, not the final contribution score of specification section 3.
- **Decision on passing phases 0 and 1:** accepted by the owner in chat on 24 November 2026, on the basis of this evidence and its limits. Both are now **Validée**.

## 9. Phase 2 — combat server-authority audit (24 November 2026)

**Phase 2 criterion addressed:** step 2 of specification section 12.2 (verify and strengthen server authority on sensitive actions; fix desyncs, double events, abusable RPCs and replication inconsistencies), against specification section 5.

- **Code state audited:** `main` @ `6825461` (Blueprints unchanged since `aeaf808`).
- **Method:** the graphs of 31 combat-related Blueprints were exported as text through the editor MCP. The text was then read statically by six independent auditors (fire/ammo, damage, death/score, client RPCs, movement, teams/bots), and each finding was challenged by two verifiers.
- **Report:** `AUDIT_PHASE2_COMBAT_AUTHORITY.md`. It contains 57 verified raw findings, deduplicated into 37 entries (1 high after the H2 correction, 9 medium, 8 split medium/low, 18 low), plus 5 refuted items and the list of paths that are already correctly server-authoritative.
- **Post-audit correction:** finding H2 ("Blue victory never restarts") is **refuted by runtime evidence**. The packaged `aeaf808` logs show a restart after Blue victories; the export prints a node shared by two branches only once.
- **Main remaining risk (H1):** the single client RPC `ServerRixeAction` accepts fire/reload/swap/loadout actions without checking that the pawn is alive or that the match is running, and without rate limits.

**Limits:** static reading only. Nothing in this audit was executed, so every finding is **not verified at runtime** until it is reproduced in a multi-client test. RPC flags (Run on Server, Reliable) are not visible in the export. Phase 2 stays **Non vérifiée**.

**Next verifiable action:** fix H1 (alive/match-state guard on `ServerRixeAction`, stop firing on death), then test it with a listen server and one client in PIE and on a packaged build. (Done: sections 10–11.)

**Owner decisions needed before the related fixes:** suicide and team-kill scoring (S3), sprint/fire exclusivity, ADS time, bot respawn delay, and whether C++ CharacterMovement work is acceptable (S7).
## 10. Phase 2 — audit fix H1: server-side guard on `ServerRixeAction` (24 November 2026)

Scope: specification section 12 (Phase 2, step 2, server authority) and audit `AUDIT_PHASE2_COMBAT_AUTHORITY.md` finding H1 (PR #25, merged into `main` as `fb55909`). Phase 2 stays **Non vérifiée**.

### Change (code commit `5d7b18e`, branch `phase2/h1-server-action-guard`, base `main` `6825461`)

- `BP_ShooterPlayerController`: new pure-logic function `RixeCanAct(Action) -> bool`. Chat (Action 3) is always allowed; every other action requires a controlled `BP_ShooterCharacter` that is not dead (`IsDead`, i.e. `Current HP <= 0`) and a match that is not over (`BP_RixeGameState.WinningTeam == 0`; if the GameState cast fails the action is allowed, as before).
- `ServerRixeAction` (Run on Server) now branches on `RixeCanAct` before the existing action chain; a rejected action does nothing. No other graph was changed.
- Not in this change (remaining H1 items from audit section 6): clearing `bFiringRep` / `StopFiring` in the authority Die path, and `StopFiring` in both Die graphs on every machine (also S2).

### Tests

1. **PIE, listen server + 1 remote client** (editor, same machine, 24 Nov 2026 ~17:35–17:45 UTC; Play settings changed in memory only and restored): the client connected (`Join succeeded`); bots played several matches to victory with automatic restart while the client was connected.
   - **Verified:** a live client holding fire reached the server through `ServerRixeAction` (server-side `bFiringRep = true` on the client's pawn, `RemoteRole = AutonomousProxy`).
   - **Not verified:** that the server rejects fire from a dead client or after victory. The editor tooling could not set `Current HP` or `WinningTeam` on PIE actors, and the client's pawn was destroyed/recreated around deaths and match restarts before a read could be taken. One attempt during a victory read `bFiringRep = false`, but the GameState had already been reset, so it is not evidence.
   - Log: 4 `Blueprint Runtime Error` lines in `BP_ShooterCharacter` `Update Health UI` (`OnRep_Current HP` and EventGraph) accessing the remote client's destroyed `BP_ShooterPlayerController` during the first match restart. Not in a graph touched by this change; recorded as a new finding for a later fix.
2. **Packaged Development Win64 build of `5d7b18e`** (`RunUAT BuildCookRun`, same parameters as section 8; cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB, output `D:\RIXE_Builds\dev-5d7b18e`, log `D:\RIXE_Builds\build-dev-5d7b18e.log`). As in section 8, the build uses the local working tree, including local `Config/*.ini` changes that are not committed. (Clarified 25 Nov 2026: those local `Config/*.ini` and `fps.uproject` differences are line endings only, with no content change; see `.gitattributes` `eol=lf`.)
3. **Smoke run of that build** (17:47–17:52 UTC, single local player plus bots, log copied to `D:\RIXE_Builds\evidence-5d7b18e\smoke-5d7b18e-fps.log`): 3 victories (17:49:13 blue, 17:50:29 red, 17:51:44), each followed about 6 s later by `ProcessServerTravel`. Hands-on (computer use): holding fire empties the ammo bar and `R` refills it. The game was closed with a normal close and the log ends with `LogExit: Exiting.`. No Blueprint runtime error, no ensure, no crash.

### Limits

- Single machine. No separate-machine, LAN or Internet test.
- The rejection paths of the guard (dead player, match over) are not demonstrated at runtime; they need a manual two-player test or a test hook.
- No download link exists; the build is not distributed (specification section 25).

### Other observation

- `origin/jeu-unreal` (`d0c3b23`) does not match `origin/main` (`6825461`) at the time of this test; the mirror is out of date. (Resolved: the mirror was verified equal to `main` at `19c4ab5` on 25 November 2026.)

## 11. Phase 2 — audit fix H1 remainder and S2: stop firing on death (24 November 2026)

Scope: audit section 6 item 2 (H1 core, Die part) and S2. Stacked on section 10 (branch `phase2/h1-stop-fire-on-death`, based on `phase2/h1-server-action-guard`). Phase 2 stays **Non vérifiée**.

### Change (code commit `b3ccb4e`)

- `BP_ShooterCharacter` `Die`: on authority, after `Set w/ Notify bDeadRep = true`, also `Set w/ Notify bFiringRep = false` (proxies run `RepStopFire`). Then, on every machine, `IsValid(CurrentWeapon)` → `StopFiring`, before the existing death sequence.
- `BP_ShooterNPC` `Die`: calls the existing `StopShooting` first (on authority it clears `bShootingRep`; on every machine it stops the weapon).
- Review: a Blueprint DSL export after saving, compared with the pre-change export, shows only these additions.

### Tests

1. **PIE, listen server + 1 remote client** (same machine, ~18:00–18:03 UTC): the client's fire reaches the server, deaths and respawns happen, and a match ends in victory followed by `ServerTravel`. No `Blueprint Runtime Error` or `Accessed None` in that run.
   - **Not verified:** a dead pawn stops firing at the exact moment of death. Fire could not be held through a natural death, because the magazine empties and the weapon stops by itself. The 5 s window after death was not observed.
2. **Packaged Development Win64 build of `b3ccb4e`**: cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB, output `D:\RIXE_Builds\dev-b3ccb4e`.
3. **Unattended smoke run** (18:06–18:14 UTC, single local player plus bots, log `D:\RIXE_Builds\evidence-b3ccb4e\smoke-b3ccb4e-fps.log`): 6 victories, each followed about 6 s later by `ProcessServerTravel`. Normal close, `LogExit: Exiting.`. No Blueprint runtime error, no ensure, no crash.
   - **Not run:** hands-on fire/reload check on this build (computer-use access to the game window was declined). Section 10 covers that check for `5d7b18e`.

### Limits

Single machine only. No second client on another machine. Not verified that proxies show no shots after a death.

## 12. Phase 2 — audit fix M4 + L6: friendly fire from the authoritative team (24 November 2026)

Scope: audit section 6 item 3. Stacked on sections 10–11 (branch `phase2/m4-authoritative-friendly-fire`). Phase 2 stays **Non vérifiée**.

### Change (code commit `bdce5e2`)

- `BP_ShooterProjectileBase`:
  - New `RixeTeamOf(Actor) -> (Team, Known)`: reads `Team Byte` from `BP_ShooterCharacter` or `BP_ShooterNPC`; `Known = false` otherwise.
  - `BeginPlay` caches the instigator's team in `RixeInstTeam` / `RixeInstTeamKnown`.
  - New `RixeFriendlyAuth` replaces `RixeFriendly` in `ProcessHit`. A hit is friendly when the shooter's cached team equals the victim's authoritative team, the victim is not the shooter and the victim is alive. An unknown shooter team counts as friendly (L6).
  - The old `RixeFriendly`, which compared the possibly stale `RixeTeamRep`, is removed. It had no other caller.
- `BP_ShooterCharacter` `EventSetTeam`: also calls `RixeSetHP(SafeDivide(Current HP, Max HP), Team Byte)`, so `RixeTeamRep` is correct as soon as the team is assigned.
- Review: the DSL export after saving shows only these changes. An independent 3-lens static review of the before/after exports (gameplay semantics, networking/timing, regressions) found no defect.

### Tests

1. **PIE, listen server + 1 remote client** (same machine, ~18:25–18:28 UTC):
   - Right after spawn, the server read the client's team-1 pawn as `Team Byte = 1` and `RixeTeamRep = 1`. Before this fix `RixeTeamRep` could stay 0 for up to about 1 s.
   - Enemy damage applies (the host pawn was at 70 HP), and a victory was followed by `ServerTravel`.
   - No `Blueprint Runtime Error` and no `Accessed None`.
2. **Packaged Development Win64 build of `bdce5e2`**: cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, output `D:\RIXE_Builds\dev-bdce5e2`.
3. **Unattended smoke run** (18:31–18:34 UTC, log `D:\RIXE_Builds\evidence-bdce5e2\smoke-bdce5e2-fps.log`): 2 victories, each followed by `ProcessServerTravel`, then a normal close with `LogExit: Exiting.`. No Blueprint runtime error.

### Not verified / limits

- The audit's targeted tests were not run as described: a newly respawned enemy client hit within 1 s, and a teammate shot that must not apply. They need two human players.
- Single machine only.

### Pre-existing issues noted by the review (not changed)

- Direct hits on `BP_RixeTarget` never reach `RixeApplyHit`, because `ProcessHit` only continues for `Character` (audit S5).
- Bots spawned by `BP_ShooterNPCSpawner` instead of the bot director never receive a team.

## 13. Phase 2 — audit item M8 (team ↔ colour ↔ PlayerStart tag): refuted, no code change (24 November 2026)

**Owner decision (24 Nov 2026):** team 0 = RED, team 1 = BLUE, for tint, PlayerStart tags and score labels.

### Verification (editor `main` + stacked branches, no asset modified)

Node-level reading through the editor MCP (`get_node_infos`), plus the engine source:

- **Engine rule:** in `K2Node_Select.cpp` (UE 5.8, `Engine/Source/Editor/BlueprintGraph/Private`), a bool-indexed Select has "Option 0" = False and "Option 1" = True.
- **Humans:**
  - `BP_ShooterGameMode.ChoosePlayerStart` uses a byte-indexed Select with `Option 0 = "RED"` and `Option 1 = "BLUE"`, so team 0 maps to RED.
  - `BP_ShooterPlayerController` respawn uses the same Select, again team 0 → RED.
- **Bots:** `BP_RixeBotDirector.SpawnBot` uses a bool Select. Its index is `Team == 0`, with False → "BLUE" and True → "RED", so team 0 maps to RED.
- **Tint:** `SelectVector(red, blue, bPickA = (Team == 0))` for players and bots, so team 0 is red.
- **Score and victory:**
  - `TeamScores[X]` counts deaths of team X, so `RedScore = TeamScores[1]` is team 0's points.
  - "VICTOIRE DE L'EQUIPE ROUGE" (`WinningTeam = 1`) fires when team 1's deaths reach the limit, which is a team 0 win.
- **Why the audit was wrong:** the audit read the DSL export, which prints Select options in an order that does not match the pins. This is the same kind of export artefact as H2.

### Runtime check (PIE, listen server + 1 client, ~18:43–18:48 UTC)

- **PlayerStart positions in the level:** RED at y ≈ −1050 to −1450, BLUE at y ≈ +1348 to +1506.
- **Humans at spawn:** the team-0 human was at y = −1350 / −1450 (RED); the team-1 human was at y = +1348 / +1506 (BLUE).
- **Freshly spawned bots:** a team-1 bot was at (−606, 1603), next to a BLUE start; a team-0 bot was at (−717, −1413), on the RED side. Older bots had already moved and were not used as evidence.
- **Process note:** during the check a literal swap in `SpawnBot` was tried, found wrong against the engine source, and reverted before any save. `git status` shows no asset change.

### Status

- M8: **refuted, no change needed**.
- Still open: audit M9 (team assignment by PlayerArray parity) and NPCs from `BP_ShooterNPCSpawner` with no team.

## 14. Phase 2 — audit fix M1: action 9 (loadout) cannot refill used weapons (24–25 November 2026)

Scope: audit section 6 item 5 (M1). Branch `phase2/m1-loadout-once-per-life`, based on `main` @ `f482fcd`. Phase 2 stays **Non vérifiée**.

### Change (code commit `29780b3`; earlier iterations `bcbb37b` v1 and `fc26862` v2 are superseded)

All in `BP_ShooterPlayerController`; server-side state only, no new replicated variable:

- **Per-life weapon-use gate.** New bool `RixeWeaponsUsed`. `RixeNoteWeaponUse(Action)` runs in `ServerRixeAction` right after `RixeCanAct` and sets it for actions 1 (fire), 2 (swap) and 6 (reload). `RixeApplyLoadoutTo` clears it, so every new pawn (`EventOnPossess`) and every loadout rebuild starts unused. Outside `Lvl_RixeRange`, action 9 rebuilds the weapons only while the flag is false.
- **Normalized loadout.** `RixeNormalizeLoadout(Text, Fallback)` rebuilds the string from exactly 6 integer fields, clamped like `RixeBuildLoadout` / `RixeEquip` (primary 0–5, secondary 6–7, attachments 0–63, skins 0–6). A string without exactly 6 fields keeps the previous value. The no-op check compares the pawn's loadout with the effective string (empty → default `0,6,0,0,0,0`).
- **Action 9 always stored.** `RixeCanAct` now exempts action 9 (like chat), so a choice made while dead or after the round is kept for the next spawn. Applying still requires alive and round undecided: `RixeTryApplyLoadout` calls `RixeCanAct(0)`.
- **Cooldown without lost clicks.** Re-applies are at most one per second; a change blocked by the cooldown arms a non-looping `RixeLoadoutRetry` timer, which re-runs `RixeTryApplyLoadout` with the latest stored string. The existing 10 s spawn window in `RixeServerAction2` is unchanged.

### Review

- v1 (2-lens workflow): 3 defects (refill once per life after shooting; dropped first sync on the range; first-life sync consumed the slot). Fixed in v2.
- v2 (two independent adversarial workflows, 2 and 3 lenses, each finding re-checked by refuters): confirmed **fire → swap (action 2) → resend action 9** still refilled and reset refire (medium/high); raw-string no-op bypass; 1 s cooldown dropping quick Arsenal clicks; action 9 lost while dead. All fixed in v3.
- v3 (3-lens workflow, 2 refuters per finding): no medium or high finding. Two low findings fixed before commit (retry no longer re-checks the 10 s age; attachment and skin fields clamped). Remaining nits are listed under limits.

### Tests

1. **PIE, listen server + 1 remote client** (editor, same machine, 24 Nov 2026 22:40–22:52 UTC; play settings changed in memory and restored):
   - At spawn, server-side controllers: host `RixeLoadoutSrv = "0,7,2,0,0,0"`, `RixeLoadoutLastTime ≈ 0.33`; remote client `"0,7,2,0,0,0"`, `≈ 2.07`; `RixeWeaponsUsed = false`. Both pawns have `RixeLoadout = "0,7,2,0,0,0"` on the server and on the client.
   - After a victory and `ProcessServerTravel` (22:47:29) and the client's `Join succeeded`: new controllers again applied the loadout (`LastTime ≈ 0.33` and `≈ 2.68`), same pawn values on both sides.
   - No `Blueprint Runtime Error`, `Accessed None` or script error in the editor log for these runs.
   - **Investigation note:** the empty `RixeLoadoutSrv` reported in the previous handover was read from the client world's copy of the controller (`UEDPIE_1`). These variables are server-only and not replicated, so they are always empty there. The server copy was correct; no defect.
2. **Packaged Development Win64 build of `29780b3`** (`RunUAT BuildCookRun`, same parameters as section 8): cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB, output `D:\RIXE_Builds\dev-29780b3`, log `D:\RIXE_Builds\build-dev-29780b3.log`. As before, the build uses the local working tree including uncommitted local `Config/*.ini` changes. (Clarified 25 Nov 2026: those local `Config/*.ini` and `fps.uproject` differences are line endings only, with no content change; see `.gitattributes` `eol=lf`.)
3. **Unattended smoke run** (23:01–23:04 UTC, single local player plus bots, log `D:\RIXE_Builds\evidence-29780b3\smoke-29780b3-fps.log`): 2 victories (23:02:35 red, 23:03:46 blue), each followed about 6 s later by `ProcessServerTravel`. The game was closed with a normal window close and the log ends with `LogExit: Exiting.`. No Blueprint runtime error, no `Accessed None`, no ensure, no crash.

### Not verified / limits

- The exploit sequences (fire → swap → resend 9, equivalent strings, rapid Arsenal clicks on the range, a choice made while dead) were checked statically by the reviews only. No modified client was used, and the editor tooling cannot send RPCs, so they are **not verified at runtime**.
- If a player fires, swaps or reloads before the client's first action 9 reaches the server (about 0.3 s for the host, about 2 s for a remote client in PIE), that first life keeps the default loadout; the choice applies from the next spawn.
- The possession rebuild does not start the 1 s cooldown, so a spawn can rebuild weapons twice within 1 s (nit, no refill: weapons are unused).
- `Lvl_RixeRange` still allows one rebuild per second with no weapon-use check, as the audit allows for the solo range.
- Single machine only; not a network or Internet test.

## 15. Phase 2 — audit fix M2: action 6 reload runs on the server weapon (25 November 2026)

Scope: audit section 6 item 6 (M2). Branch `phase2/m2-server-reload`, based on `main` @ `d9b8363`. Phase 2 stays **Non vérifiée**.

### Change (code commit `38f298e`; only `BP_ShooterPlayerController` and `BP_ShooterWeaponBase`)

- **Single reload path.** `ServerRixeAction` action 6 now clears `bFiringRep` and calls `RixeServerReload`, which calls `RixeReload` on the server copy of the pawn's current weapon. The fixed 1.6 s `Delay` + refill block is removed, so the weapon's own `RixeReloadTime` (minimum 0.5 s) applies to host and remote clients alike, and the existing guard (not already reloading, magazine not full) applies to forged action 6 calls.
- **Cancel on swap.** `RixeCancelReload` (clears `RixeReloading` and the `RixeReloadDone` timer) runs in the weapon's `DeactivateWeapon` event, so the weapon swapped to is never refilled by an earlier reload.
- **No fire while reloading.** For actions 1/other, `RixeSyncReloading` copies the current weapon's `RixeReloading` to the controller, and `bFiringRep` is only set when not reloading. `RixeFire` also refuses to fire while `RixeReloading`.
- A temporary debug function (`RixeDbgReload`, PrintString on reload completion) left by the previous session was removed before commit.

### Tests

1. Both Blueprints compile; `BP_ShooterWeaponBase` saved without compile error in the editor log.
2. **PIE, listen server + 1 remote client + bots** (editor, same machine, 25 Nov 2026 08:46–08:50 UTC): two complete rounds, each followed by `ProcessServerTravel` (08:48:11 and 08:49:52). Server-side weapon instances read through the editor tooling showed per-class values (e.g. AR `RixeReloadTime = 2.1`, magazine 30; revolver 2.6, magazine 6) and `RixeReloading = false` at rest. No `Blueprint Runtime Error`, `Accessed None` or script error in the editor log for the run.
3. **PIE input test, remote client** (25 Nov 2026 08:53–08:58 UTC; input sent to the `NetMode: Client 1` window through the editor Slate automation tooling; state read on the server copy of the client pawn's weapon):
   - Fire then R with the AR (`RixeReloadTime = 2.1`): server magazine 30 → 20, `RixeReloading` true about 0.4–0.7 s after R (RPC plus throttled background tick), refilled to 30 about 2.3 s later, so the weapon's reload time applies, not the old fixed 1.6 s.
   - Fire, R, then swap (Gamepad face button top, mapped to `IA_SwapWeapon`) while reloading: current weapon becomes the revolver, the AR stays at 21 with `RixeReloading` false and is not refilled 3 s later; the revolver is untouched (6/6). Cancel-on-swap works.
   - No `Blueprint Runtime Error`, `Accessed None` or script error in the editor log for these runs.

### Not verified / limits

- A forged action 6 (modified client) was not sent; the editor tooling cannot send raw RPCs. The server guard (not reloading, magazine not full) is checked statically.
- Timings were measured with the editor in the background at a throttled tick rate; they show the order of magnitude, not frame-accurate values.
- No packaged build of this commit; single machine only, not a network or Internet test.
- Other locally modified assets (`BP_ShooterCharacter`, `BP_ShooterNPC`, `BP_RixeGameInstance`, `WBP_RixeMenu`, `BP_ShooterProjectileBase`) and the `Config/*.ini` / `fps.uproject` line-ending-only changes are **not part of this commit**; their origin is unverified and they stay uncommitted.

## 16. Phase 2 — audit fix M5 + L8: play freezes after victory (25 November 2026)

Scope: audit section 6 item 7 (M5 + L8). Branch `phase2/m5-match-phase`, based on `main` @ `19c4ab5`. Phase 2 stays **Non vérifiée**.

### Change (code commit `4f509b1`, which also adds this section; only `BP_ShooterGameMode`, `BP_ShooterPlayerController`, `BP_RixeBotDirector`)

- **Match phase source.** The replicated `WinningTeam` in `BP_RixeGameState` (0 = match running) is the match phase; no new variable.
- **Scoring frozen, victory checked synchronously (M5, L8).** `EventIncrementTeamScore` calls a new `RixeApplyTeamScore`: when `WinningTeam != 0` the score is not changed; otherwise it increments, updates `RedScore`/`BlueScore` and calls `BP_RixeMatchRules.CheckScore` immediately, so the limit is detected on the kill that reaches it (no 0.5 s poll overshoot). The 0.5 s poll stays as a fallback.
- **Player respawn gated.** The pawn `OnDestroyed_Event` now calls `RixeRespawnPawn`, which respawns (via `RixeSpawnAtTeamStart`, same PlayerStart-tag logic as before) only while `WinningTeam == 0`.
- **Bot refill gated.** The director timer now calls `RixeGatedDirectorTick`, which runs `DirectorTick` only while `WinningTeam == 0`.
- `ServerRixeAction` was already gated on `WinningTeam` by `RixeCanAct` (H1).

### Tests

1. All three Blueprints compile and were saved without compile error.
2. **PIE, listen server + 1 client + bots** (editor, same machine, 25 Nov 2026 09:12–09:13 UTC), `ScoreLimit` lowered at runtime on the server `BP_RixeMatchRules` instance:
   - Run 1 (limit 6): victory logged 09:12:36.3; server state read during the window: Red 6, Blue 3, `WinningTeam` 1 while bots kept fighting (pawns fell to 1, no new pawn spawned). `servertravel` at 09:12:42.3, then scores 0/0 and pawns refilled.
   - Run 2 (limit 3): victory 09:13:11.0 with Red 3, Blue 1 (exactly the limit); during the window no new pawn index appeared; `servertravel` at 09:13:17.0.
   - No `Blueprint Runtime Error`, `Accessed None` or script error for these runs (the two `GetCurrentLevel` errors come from the editor tooling during PIE).

### Not verified / limits

- One state read per window (editor tooling latency); the freeze is inferred from the exact-limit scores despite continued deaths and from the absence of new pawns.
- Remote client respawn and HUD display of the frozen state were not checked visually.
- No packaged build of this commit; single machine only, not a network or Internet test.
- The other locally modified assets and `Config/*.ini` / `fps.uproject` changes listed in section 15 remain uncommitted and are not part of this change.

## 17. Phase 2 — audit fix S1: server-side validation of `ServerRixeAction` (25 November 2026)

Scope: audit section 6 item 8 (S1). L13 (sprint rules) is **not** in this change: it needs the owner decisions listed in audit section 6 (sprint/fire exclusivity, forward-only sprint). Branch `phase2/s1-action-validation`, based on `phase2/m5-match-phase` @ `4f509b1`, then merged with `main` @ `3676b90`. Phase 2 stays **Non vérifiée**.

### Change (code commit `af521de`; only `BP_ShooterPlayerController`)

- **Single gate for the RPC.** `ServerRixeAction` now calls `RixeServerGate(Action, Text)` instead of `RixeCanAct(Action)`. The gate runs `RixeValidateAction` first and, only if it passes, the existing `RixeCanAct` state guard (alive pawn, `WinningTeam == 0`, H1). `RixeCanAct` itself is unchanged because `RixeTryApplyLoadout` reuses it as a state check; putting the validator there would have consumed rate-limit tokens on internal calls.
- **`RixeValidateAction`** (server side, per controller):
  - whitelist: `Action` must be 0..9;
  - payload: `Text` longer than 256 characters is refused (chat is still cut to 100 and loadout to 40 by the existing code; other actions never read `Text`);
  - rate limit: token bucket of 30, refilled at 30 tokens per second (`RixeActTokens`, `RixeActTokenTime`); the bucket starts full (class default 30) so the first actions after spawn (loadout) are never dropped;
  - every refused call increments `RixeActDropped`; the first drop and every 100th drop are written to the log (`RIXE S1 dropped action=<n> total=<n>`), so a flood cannot flood the log.
- **Per-action cooldowns from the audit's "smallest fix":** action 9 already has the 1 s cooldown and once-per-life rule (M1); action 6 is already refused while reloading or with a full magazine (M2). A server cooldown on action 2 (swap) is **left to M3**: swap is still replicated as a toggle counter, so dropping one swap on the server would desynchronize the client permanently.
- `RixeActionSig` is an event dispatcher signature, not a function, so it was left unchanged; the validator is the new function `RixeValidateAction`.
- **Defects found and fixed before commit** (PIE):
  - the refill was computed from pure nodes that the Blueprint VM re-evaluated after `RixeActTokenTime` was updated, so the elapsed time was always 0 and every action was dropped; values are now captured from the Set nodes' outputs;
  - with an empty initial bucket the host's first action (loadout, t ≈ 0) was dropped; fixed by the class default of 30.

### Tests

1. Blueprint compiles and saves without error; the four graphs (`ServerRixeAction`, `RixeServerGate`, `RixeValidateAction`, `RixeCanAct`) were read back through the editor MCP and match the intent.
2. **PIE, listen server + 1 remote client + bots** (editor, same machine, 25 Nov 2026 09:35–09:38 UTC). Python `call_method` runs an event locally instead of sending an RPC, so the flood was run on the **server copy** of the remote client's controller, which executes exactly the body of a received RPC. Values read on that server copy:
   - 4 normal actions (4, 5, 7, 8): accepted, tokens 30 → 26, `dropped = 0`;
   - 25 invalid codes (99, -1, 10): all refused, `dropped = 25`, tokens unchanged; log `RIXE S1 dropped action=99 total=1`;
   - 10 oversized texts (300 characters, actions 3 and 9): all refused, `dropped = 35`;
   - 60 calls in one frame (action 5): 30 accepted, 30 refused, `dropped = 65`, tokens 0;
   - 2 s later, 4 normal actions: accepted (tokens refilled), `dropped` unchanged.
3. **Real network path** (same session): 30 right-click aim toggles in the client window (about 60 RPCs over several seconds) reached the server through the gate (`RixeActTokenTime` 0.82 → 53.98) with `dropped = 0`, so normal fast play is not throttled. At start, no drop was logged for the host or the client.
4. No `Blueprint Runtime Error`, `Accessed None` or script error in the editor log for these runs.
5. **Packaged Development Win64 build of `af521de`:** `RunUAT BuildCookRun`, same parameters as section 8; cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB, output `D:\RIXE_Builds\dev-af521de`, log `D:\RIXE_Builds\build-dev-af521de.log`. The build uses the local working tree; its `Config/*.ini` / `fps.uproject` differences are line endings only.
6. **Unattended smoke run of that build** (25 Nov 2026 09:53–09:56 UTC, single local player plus bots, log `D:\RIXE_Builds\evidence-af521de\smoke-af521de-fps.log`): 2 victories, each followed by `ProcessServerTravel` (09:55:00, 09:56:08); 0 `RIXE S1 dropped` lines (normal play never throttled); no `Blueprint Runtime Error` or `Accessed None`; closed with a normal window close. The 24 startup `Failed to create pipeline state` D3D12 errors are identical in every earlier smoke log (`5d7b18e` to `29780b3`): pre-existing, not a regression.

### Not verified / limits

- A real client cannot send invalid codes or more than 30 actions per second without a modified client; the flood was verified on the server-side execution path, not through the network driver.
- Single machine; no LAN, separate-machine or Internet test.
- L13 and the swap cooldown (M3) are not addressed here.
- The other locally modified assets and the untracked `RixeSource/` folder are not part of this change.

**Next verifiable action:** audit section 6 item 9 (M3: replicated absolute weapon index plus a server swap cooldown), or the owner decisions that unblock L13, S3 and S6.

## 18. Phase 2 — audit fix M3: replicated absolute weapon index (25 November 2026)

Scope: audit section 6 item 9 (M3). Branch `phase2/m3-weapon-index`, based on `main` @ `9bece55`. Phase 2 stays **Non vérifiée**.

### Working-tree decision before this change

The editor checkout still held five locally modified, never-committed assets of unverified origin (`BP_ShooterCharacter`, `BP_ShooterNPC`, `BP_RixeGameInstance`, `WBP_RixeMenu`, `BP_ShooterProjectileBase`, saved 25 Nov 2026 00:24; see sections 15–17). M3 must edit `BP_ShooterCharacter`, and binary assets cannot separate those unknown edits from new work. They were backed up with checksums to `D:\RIXE_Backups\uncommitted-assets-2026-11-25` (copies verified byte-identical), and the checkout was reset to `main`. A string comparison of the binaries showed that the local `BP_ShooterCharacter` had lost the `Event Tick` that drives aim, scope and HUD bars (`ReceiveTick` present on `main`, absent locally); the committed version, which was already tested in build `29780b3`, is the baseline. The backup lets the owner restore them if they were intended.

### Change (code commit `1c4ae92`; only `BP_ShooterCharacter` and `BP_ShooterPlayerController`)

- **Absolute index.** New replicated RepNotify int `RixeWeaponIdxRep` on `BP_ShooterCharacter` (class default 1 = primary, which `RixeBuildLoadout` equips: index 0 is the secondary, index 1 the primary).
- **Server swap.** `ServerRixeAction` action 2 now calls `RixeServerSwap` on the pawn instead of incrementing the `SwapCountRep` toggle counter. After the existing S1 and `RixeCanAct` gates (valid action, alive, match running), the server sets `RixeWeaponIdxRep = (RixeWeaponIdxRep + 1) % weapons` with a 0.15 s server cooldown. The next index is computed from the replicated index, not from `CurrentWeapon`, because a listen-server host has already swapped locally before the server code runs.
- **Apply.** `OnRep_RixeWeaponIdxRep` calls `RixeApplyWeaponIdx` (deactivate current, set and activate `OwnedWeapons[index]`, no-op when already equipped or index invalid) on every non-locally-controlled copy: proxies and the server copy of remote pawns. Initial replication gives late joiners the right weapon.
- **Owner reconciliation.** The owning player keeps its instant local swap (input graphs unchanged). `RixeOnWeaponActivated` records `RixeLocalSwapTime`; `RixeWeaponReconcile`, called from the existing locally-controlled `Event Tick` branch, applies the server index 0.5 s after the last local activation. This corrects swaps the server refused (cooldown, dead, match over) instead of leaving the client on a different weapon.
- **Loadout rebuild.** `RixeAfterLoadout`, called at the end of `RixeBuildLoadout`, resets the server index to 1 so a server-side rebuild and the clients' rebuilds agree.
- `SwapCountRep` / `OnRep_SwapCountRep` / `RepSwap` are left in place but no longer driven by the server.
- Swapping during a reload stays allowed (it cancels the reload, section 15).

### Tests

1. Both Blueprints compile and save without error; the new graphs and the `ServerRixeAction` action 2 branch were read back through the editor MCP.
2. **PIE, listen server + 1 remote client + bots** (editor, same machine, 25 Nov 2026 10:21–10:25 UTC). The helper logs, for every `BP_ShooterCharacter` in both worlds, the owned weapons, the current weapon and its index, and `RixeWeaponIdxRep`:
   - start: all copies AR (index 1), `rep = 1`;
   - **server cooldown:** 5 `RixeServerSwap` calls in one frame on the server copy of the client's pawn → one accepted (`rep` 1 → 0), four refused; the owning client, which had not swapped locally, converged to Revolver (index 0) within the 0.5 s window, so all copies agree;
   - **real client swap** (mouse wheel in the client window): server copy and owning client both Revolver, `rep = 0`; the host's pawn stays AR on both sides;
   - **5 fast real swaps** (mouse wheel burst): server copy and owning client agree (Revolver, `rep = 0`);
   - **host swap** (mouse wheel in the listen-server window): host pawn Revolver, `rep = 0`, on the server and on the client's proxy (no double swap);
   - two matches ended and restarted during the session; no `Blueprint Runtime Error`, `Accessed None` or script error from the game.
3. **Packaged Development Win64 build of `1c4ae92`:** `RunUAT BuildCookRun`, same parameters as section 8; cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB, output `D:\RIXE_Builds\dev-1c4ae92`, log `D:\RIXE_Builds\build-dev-1c4ae92.log`. Built from a clean checkout of the branch (no local asset or config differences).
4. **Unattended smoke run of that build** (25 Nov 2026 13:31–13:34 UTC, single local player plus bots, log `D:\RIXE_Builds\evidence-1c4ae92\smoke-1c4ae92-fps.log`): 2 victories, each followed by `ProcessServerTravel` (13:33:16, 13:34:21); no `Blueprint Runtime Error` or `Accessed None`; 0 `RIXE S1 dropped` lines; closed with a normal window close. The 24 startup D3D12 `Failed to create pipeline state` errors are the same pre-existing ones as in every earlier smoke log.

### Not verified / limits

- Synthetic keyboard input does not reach the PIE windows in this setup (the `1` / `2` weapon keys were not exercised); the mouse wheel uses the same swap chain (`ServerRixeAction 2` then local next-weapon swap).
- No emulated latency or packet loss, and no late-join client test (late join relies on the initial replication of `RixeWeaponIdxRep`).
- Single machine; no LAN, separate-machine or Internet test.
- Bots (`BP_ShooterNPC`) are not affected by this change.

**Next verifiable action:** audit section 6 item 10 (S6 + L2: reset ADS/sprint flags on possess and in Die; single ADS source). The server ADS timing part waits for the owner's decision on aim time.

## 19. Phase 2 — audit fix S6 + L2 (single ADS source): reset server ADS/sprint state (25 November 2026)

Scope: audit section 6 item 10. Branch `phase2/s6-ads-sprint-reset`, based on `main` @ `3c34bbc`. Phase 2 stays **Non vérifiée**.

### Change (code commit `829c1a4`; only `BP_ShooterPlayerController` and `BP_ShooterWeaponBase`)

- New controller function `RixeResetMoveState`: clears `RixeAdsSrv` and `RixeSprintSrv`; when the controlled pawn is a valid `BP_ShooterCharacter`, also clears its `RixeSprinting` and `bRixeADS` and calls `RixeApplySpeed`. It is called at the end of `EventOnPossess` and after `RixeRespawnPawn` in `OnDestroyed_Event` (the validity check avoids `Accessed None` when no pawn is respawned after victory).
- `RixeIsAds` (weapon): on authority, the controller's `RixeAdsSrv` is the only ADS source (previously `bRixeADS OR RixeAdsSrv`). Non-authority copies and bots keep the local `bRixeADS`, which only drives cosmetic recoil and local spread.
- **Not in this change:** the server ADS time (L2 remainder). It needs the aim-time rule from the owner decision on ADS time.
- A stray empty `OnDestroyed_Event_21` custom event created by the editor tooling was deleted before saving.

### Tests

1. Both Blueprints compile with warnings as errors; `RixeResetMoveState`, `RixeIsAds` and the two event chains were read back through the editor MCP.
2. **PIE, listen server + 1 remote client + bots** (editor, same machine, 25 Nov 2026 13:51–13:53 UTC; helper `Saved/rixe_s6_test.py`, not shipped):
   - baseline: server copy of the client's controller `AdsSrv=False SprintSrv=False`, walk speed 570, `RixeIsAds=False`;
   - armed (server body of `RixeServerAction2` for actions 7 then 4, as if the client was aiming and sprinting): `AdsSrv=True SprintSrv=True`, walk 399, server `RixeIsAds=True`; the client's own copy is unaffected;
   - the server destroys the client's pawn: a new pawn is spawned and possessed, `AdsSrv=False SprintSrv=False`, `bRixeADS=False`, walk 570, `RixeIsAds=False` on server and client copies;
   - one match ended and restarted during the session (13:52:09); no `Blueprint Runtime Error` or `Accessed None`.
3. **Packaged Development Win64 build of `829c1a4`:** `RunUAT BuildCookRun`, same parameters as section 8; cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB, output `D:\RIXE_Builds\dev-829c1a4`, log `D:\RIXE_Builds\build-dev-829c1a4.log`. Built from a clean checkout of the branch (no local asset or config differences).
4. **Smoke run of that build** (25 Nov 2026 14:02–14:07 UTC, single local player plus bots, log `D:\RIXE_Builds\evidence-829c1a4\smoke-829c1a4-fps.log`): 4 victories (red, red, blue, blue), each followed by `ProcessServerTravel`; 0 `Blueprint Runtime Error`, `Accessed None` or `RIXE S1 dropped` lines; closed through the in-game menu `QUITTER`, log ends with `LogExit: Exiting.`. The 24 startup D3D12 `Failed to create pipeline state` errors are the same pre-existing ones.

### Not verified / limits

- `call_method` runs the server body locally; the network RPC path for actions 7/4 was not re-sent in this run. Hold-to-aim with real mouse input was not exercised.
- Single machine; no LAN, separate-machine or Internet test.
- Observation: during this smoke run, the window close button and a `WM_CLOSE` sent to the process did not quit the game; the in-game `QUITTER` button did. Recorded for a later check (earlier smoke runs closed with the window close button).

**Next verifiable action:** audit section 6 item 11 (M9 + L15: assign teams once on login onto the smaller human team; `GetTeam` on the character returns its team).

## 20. Phase 2 — audit fix M9 + L15: team assignment on login (25 November 2026)

Scope: audit section 6 item 11. Branch `phase2/m9-team-assign`, based on `main` @ `9be0598`. Phase 2 stays **Non vérifiée**.

### Change (code commit `9aeeb98`; only `BP_ShooterGameMode` and `BP_ShooterCharacter`)

- `BP_ShooterGameMode`: new function `RixeAssignTeam(Player)`. For a valid `BP_ShooterPlayerController` whose `bTeamAssigned` is false, it counts the other assigned player controllers per team, sets the team through `BPI_Teammate SetTeam` onto the smaller team (tie: RED, team 0), and sets `bTeamAssigned`. The previously unused `bTeamAssigned` controller variable is reused.
- It is called from `OnPostLogin` (previously empty) and at the start of `ChoosePlayerStart`, as a fallback. The `PlayerArray` index parity rule and its orphaned pure nodes were removed from `ChoosePlayerStart`.
- `bUseSeamlessTravel` is false on the GameMode, so each match restart re-creates the controllers and assigns teams again.
- L15: `BP_ShooterCharacter` `GetTeam` (`BPI_Teammate`) now returns `Team Byte` instead of the constant 0.

### Tests

1. Both Blueprints compile with warnings as errors; `RixeAssignTeam`, `ChoosePlayerStart`, `OnPostLogin` and `GetTeam` were read back through the editor MCP.
2. **PIE, listen server + 3 remote clients + bots** (editor, same machine, 25 Nov 2026 14:16–14:18 UTC; helper `Saved/rixe_m9_test.py`, not shipped; the server-side controller list is logged with team, `bTeamAssigned` and pawn team):
   - start: 4 controllers, RED=2 BLUE=2, all assigned, each pawn's team matches its controller;
   - one BLUE client disconnects: RED=2 BLUE=1;
   - a RED client reconnects (`open 127.0.0.1:17777` in its world): with RED=1 BLUE=1 among the others it is assigned RED (tie rule);
   - **target scenario:** the last BLUE client reconnects while RED=2 BLUE=0: it is assigned **BLUE** (`BP_ShooterPlayerController_C_5 team=1`). The previous parity rule would have given index 2 → RED (3 vs 0).
3. **Packaged Development Win64 build of `9aeeb98`:** `RunUAT BuildCookRun`, same parameters as section 8; cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB, output `D:\RIXE_Builds\dev-9aeeb98`, log `D:\RIXE_Builds\build-dev-9aeeb98.log`.
4. **Smoke run of that build** (25 Nov 2026 14:21–14:25 UTC, single local player plus bots, log `D:\RIXE_Builds\evidence-9aeeb98\smoke-9aeeb98-fps.log`): 2 victories (blue, red), each followed by `ProcessServerTravel`; 0 `Blueprint Runtime Error`, `Accessed None` or `RIXE S1 dropped` lines; quit through the in-game `QUITTER` button, log ends with `LogExit: Exiting.`; the same 24 pre-existing D3D12 PSO errors.

### New findings (pre-existing, not caused by this change; recorded for later fixes)

- **Reconnect UI errors:** when a PIE client reconnects, `WBP_RixeHealthBar` (`Refresh`), `WBP_RixeHUD` (`Refresh HUD`) and `UI_ShooterBulletCounter` keep reading the client's previous `BP_ShooterCharacter` after it is destroyed (about 190 `Blueprint Runtime Error` lines, "pending kill or garbage"). The widgets need an `IsValid` guard or to unbind when their pawn is destroyed.
- **Late join, bots:** on a joining client, `BP_ShooterNPC` `Start Firing` / `Stop Firing` read `Weapon` before it is replicated (`Accessed None`, about 14 lines). Needs an `IsValid` guard on the client path.
- **Window close button:** in the packaged builds `829c1a4` and `9aeeb98`, the window close button does not quit the game (confirmed twice); the in-game `QUITTER` button does.

### Not verified / limits

- Single machine. Disconnect and reconnect were driven by console commands in the PIE client worlds, not by separate game instances or machines.
- The team-switch case (a player changing team voluntarily) does not exist in the game yet and was not tested.

**Next verifiable action:** audit section 6 item 12 (S4: respawn through a GameMode request with fallback, validity checks and retry). The owner direction for the four pending decisions is recorded in `DECISIONS_GAMEPLAY_2026-11-25.md` (PR #40); it unblocks L2 (server ADS time), L13 (sprint rules), S3 (suicide and team-kill scoring) and the bot respawn delay, which follow in the audit order.

## 21. Phase 2 — audit fix S4: respawn through a GameMode request (25 November 2026)

Scope: audit section 6 item 12. Branch `phase2/s4-respawn-request`, based on `main` @ `72f744d`. Phase 2 stays **Non vérifiée**.

### Change (code commit `d3c5f54`; only `BP_ShooterGameMode` and `BP_ShooterPlayerController`)

- `BP_ShooterGameMode`:
  - `RixeRequestRespawn(PC) -> Result` returns 1 (not allowed) for an invalid controller, a controller that is being destroyed (logout), or a finished match (`WinningTeam != 0`). Otherwise it calls `RixeSpawnFor`.
  - `RixeSpawnFor(PC)` returns 0 if the controller already has a pawn. Otherwise it picks a random team-tagged `PlayerStart` (same team → tag mapping as before), falls back to any `PlayerStart`, and returns 2 (retry) if there is none.
  - `RixeSpawnAt(PC, Start)` spawns `BP_ShooterCharacter` with `AdjustIfPossibleButAlwaysSpawn` and possesses it only if the spawn is valid (0), otherwise returns 2.
  - New `EventOnLogout`: destroys the exiting controller's pawn, if any.
- `BP_ShooterPlayerController` `RixeRespawnPawn` calls `RixeRequestRespawn`. On result 2 it retries every 0.5 s, at most 10 times (new `RixeRespawnTries`). `RixeSpawnAtTeamStart` is no longer called; it is left in place.
- The respawn delay chosen in `DECISIONS_GAMEPLAY_2026-11-25.md` (TDM 3.0 s) is **not** part of this change; it belongs to the bot/player respawn-delay item.

### Tests

1. Both Blueprints compile with warnings as errors; the four functions and the two events were read back through the editor MCP.
2. **PIE, listen server + 1 remote client + bots** (editor, same machine, 25 Nov 2026 14:28–14:38 UTC; helper `Saved/rixe_s4_test.py`, not shipped; the server destroys the client's pawn to trigger `OnDestroyed` → `RixeRespawnPawn`):
   - **normal:** a new pawn is possessed at a tagged start in the same frame, tries 0;
   - **no tagged start** (tags removed from the 6 `PlayerStart`s): the new pawn appears at an untagged start (`-800,-1050,98` and `-232,-1350,298`), not at the origin;
   - **no start at all** (all `PlayerStart`s destroyed): no pawn is spawned; `RixeRespawnTries` goes 1 → 5 → back to 0 after the 10 retries (about 5 s); no runtime error;
   - **after victory** (a real victory, caught by a tick callback when `WinningTeam` becomes 1): the client's pawn is destroyed and no pawn is respawned (`pawn=None`, tries 0, logged in the same frame);
   - **client disconnects while alive:** first run, without the logout check: the server kept the leaving client's controller and gave it a new pawn (orphan). This was a regression of the first version of this change, since the old spawn code did not show it in the M9 run. With the `IsActorBeingDestroyed` check and `EventOnLogout`: only the host's pawn remains, no orphan, the leaving controller is gone.
   - No `Blueprint Runtime Error` or `Accessed None` in the editor log between 14:28 and 14:38.
3. **Packaged Development Win64 build of `d3c5f54`:** `RunUAT BuildCookRun`, same parameters as section 8; cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB, output `D:\RIXE_Builds\dev-d3c5f54`, log `D:\RIXE_Builds\build-dev-d3c5f54.log`.
4. **Smoke run of that build** (25 Nov 2026 14:40–14:43 UTC, single local player plus bots, log `D:\RIXE_Builds\evidence-d3c5f54\smoke-d3c5f54-fps.log`): 2 victories (blue, red), each followed by `ProcessServerTravel`; 0 `Blueprint Runtime Error`, `Accessed None` or `RIXE S1 dropped` lines; quit through `QUITTER`, log ends with `LogExit: Exiting.`; the same 24 pre-existing D3D12 PSO errors.

### Not verified / limits

- `WinningTeam` cannot be written from editor Python, so the victory case used a real victory; only one victory was observed with the final version.
- The bot director's own respawn path (`BP_RixeBotDirector`) is not changed by this item.
- Single machine; disconnects were driven by the `disconnect` console command in the PIE client world.

**Next verifiable action:** audit section 6 item 13 (S3: killer attribution and the suicide / team-kill scoring rules of `DECISIONS_GAMEPLAY_2026-11-25.md`).

## 22. Phase 2 — audit fix S3: death credit after recent enemy damage (25 November 2026)

Scope: audit section 6 item 13, with the scoring rule of `DECISIONS_GAMEPLAY_2026-11-25.md` section 2 (owner direction: follow XDefiant, Call of Duty and Apex Legends). Branch `phase2/s3-kill-credit`, based on `main` @ `ca41be9`. Phase 2 stays **Non vérifiée**.

### Change (code commit `a301c34`; only `BP_ShooterCharacter` and `BP_ShooterNPC`)

- New `RixeNoteDamage(Causer)`, called first in `AnyDamage` on both Blueprints. If the causer is a `BP_ShooterProjectileBase` whose cached instigator team (`RixeInstTeam` with `RixeInstTeamKnown`, from the M4 fix) differs from the victim's `Team Byte`, the current game time is stored in the new `RixeLastEnemyTime`.
- New `RixeScoreDeath` replaces the direct `IncrementTeamScore` call in `Die`. The point goes to the enemy team only if enemy damage was noted in the last 5 s. A suicide (own grenade), environment death or any death without recent enemy damage scores nothing.
- The team that receives the point is unchanged: `IncrementTeamScore(victim team)`, where the GameMode adds the point to the other team.
- **Not in this change, and recorded as limits:**
  - per-player kill credit and K/D (no per-player stats exist yet; persistent stats are Phase 5);
  - team-kill penalties (friendly fire is off in standard modes, specification 34.2);
  - "quit with recent enemy damage" credit (needs a logout-time scoring hook);
  - suicide respawn penalty (+1 s), which belongs to the respawn-delay item.

### Tests

1. Both Blueprints compile with warnings as errors; the two functions and the modified `AnyDamage` / `Die` chains were read back through the editor MCP.
2. **PIE, listen server + 1 remote client + bots** (editor, same machine, 25 Nov 2026 14:50–14:55 UTC). The helper `Saved/rixe_s3_test.py` (not shipped) reads the GameMode `TeamScores` map and the GameState red/blue scores in the same frame as each action:
   - `Python apply_damage` did not reach the pawn's `AnyDamage`, so the hooks were driven directly. `RixeNoteDamage` is called with a **real bot projectile caught in flight** by a tick callback, then `Die` is called (the server-side death that runs `RixeScoreDeath`).
   - **friendly projectile** (instigator team = victim team): not noted (`RixeLastEnemyTime` stays 0);
   - **enemy projectile then death in the same frame:** red 0 → 1 (+1 for the enemy team);
   - **suicide on a fresh pawn** (no enemy damage): red 11 / blue 10 unchanged;
   - **death about 8 s after enemy damage:** unchanged;
   - normal bot-vs-bot kills kept scoring throughout (red 11 / blue 10 after about 40 s), and matches ended in victory;
   - no `Blueprint Runtime Error` or `Accessed None` in the editor log between 14:49 and 14:59.
3. **Packaged Development Win64 build of `a301c34`:** `RunUAT BuildCookRun`, same parameters as section 8; cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB, output `D:\RIXE_Builds\dev-a301c34`, log `D:\RIXE_Builds\build-dev-a301c34.log`.
4. **Smoke run of that build** (25 Nov 2026 14:57–15:00 UTC, single local player plus bots, log `D:\RIXE_Builds\evidence-a301c34\smoke-a301c34-fps.log`): 2 victories (blue, red), each followed by `ProcessServerTravel`, so scoring still reaches the victory threshold; 0 `Blueprint Runtime Error`, `Accessed None` or `RIXE S1 dropped` lines; quit through `QUITTER`, log ends with `LogExit: Exiting.`; the same 24 pre-existing D3D12 PSO errors.

### Not verified / limits

- A real self-grenade death and a real bullet kill by a human were not performed; the hooks were exercised directly with real projectiles.
- Observation: `BP_ShooterCharacter` `Die` has no `DoOnce` guard (`BP_ShooterNPC` has one). In play, `AnyDamage` only calls `Die` while HP > 0, but a second direct call on a dying pawn scores again. Recorded for a later hardening.
- Single machine.

**Next verifiable action:** audit section 6 item 14 (L1 + M6 + M7: server-driven shot event, authority-only weapon spawning, server aim). The audit marks it as the larger refactor needing a 2-client trace test first. The decided rules for ADS time (L2), sprint (L13) and respawn delay stay queued as separate items.

## 23. Phase 2 — audit item 14 (L1 + M7, M6 projectile part): server-driven shot event and server aim (25 November 2026)

Scope: audit section 6 item 14 and findings L1, M6, M7. Branch `phase2/item14-server-shot`, based on `main` @ `52e8875`. Phase 2 stays **Non vérifiée**.

### Trace test before any change (PIE, listen server + 2 clients + bots, `main` @ `52e8875`)

Helper `Saved/rixe_i14_test.py` (not shipped; modes `census`, `aim`, `fire`, `ammo`, `watch`):

- **M6 confirmed.** Every machine spawns its own weapons. On each of the 3 worlds: 2 per player and 1 per bot, 23 in total, all with `replicates=False`. Projectile classes are not replicated either.
- **L1 confirmed.** `ServerRixeAction` 1 then 0 in the same server frame: the server weapon fired (ammo 30 → 29). The other client's copy of that weapon never fired (ammo stayed 30), so the shot was invisible there.
- **M7, spread desync confirmed.** During a 30-tick hold the server spawned 28 projectiles and the proxy client spawned 28 of its own, with its own spread (positions up to ~50 uu apart).
- **M7, "server camera lacks pitch" refuted in PIE.** At control pitch +30° and −40°, the server copy of each remote pawn had the same `FirstPersonCamera` pitch, `GetBaseAimRotation` and target point as the client. In one later run the server camera read p = −2° while the control rotation was +2°, so the camera component is not a reliable aim source.

### Change (code commit `2339dec`; only `BP_ShooterWeaponBase`, `BP_ShooterCharacter`, `BP_ShooterNPC`)

- `BP_ShooterWeaponBase.RixeFire`:
  - The pellet loop that spawns projectiles now runs only when `IsServer`. `HasAuthority` cannot be used here: weapons are local, non-replicated actors, so a client's copy of a weapon has local authority.
  - The server stores each pellet transform in the new `RixeShotXfs` array and calls the new `RixeSendShot`, which multicasts the array on the owning pawn.
  - Montage, recoil, ammo, HUD and reload are unchanged on every machine.
- `BP_ShooterCharacter` and `BP_ShooterNPC`:
  - New `RixeShotMC(Xfs)`, an **unreliable NetMulticast** event, that calls the new `RixeShowShot`.
  - On clients only, `RixeShowShot` calls the new `BP_ShooterWeaponBase.RixeCosmeticShots`, which spawns cosmetic projectiles from the pawn's local weapon copy at the server's exact transforms. Damage stays server-only through the existing `ProcessHit` `IsServer` gate.
- `BP_ShooterCharacter.Get Weapon Target Location`: the trace direction is now `GetForwardVector(GetBaseAimRotation())` instead of the `FirstPersonCamera` forward vector. The trace still starts at the camera location.
- A first version put the multicast on `BP_RixeGameState`. It delivered only 7 of 20 shots: the GameState updates at 10 Hz and shares one unreliable RPC budget across every shooter. The multicast was moved to the pawns, which update at 100 Hz, and the GameState change was reverted.
- Workflow note: the tooling cannot set RPC flags or typed parameters on custom events, so the two `RixeShotMC` nodes were pasted as editor node text with `FunctionFlags` = Public | BlueprintCallable | BlueprintEvent | Net | NetMulticast. Both read back in the Details panel as Multicast, not Reliable, Public, with `Xfs: Transform[]`.

### Tests

1. All three Blueprints compile with warnings as errors. `RixeFire`, `RixeSendShot`, `RixeCosmeticShots`, both `RixeShowShot` and `Get Weapon Target Location` were read back through the editor MCP.
2. **PIE re-run after the change** (listen server + 2 clients + bots, 25 Nov 2026 19:08–19:16 UTC):
   - **30-tick hold by remote client P257 (driven by the helper):** the server spawned 20; the owning client and the proxy each drew 19 cosmetics. Every delivered shot had the same position and rotation on all three machines. The proxy no longer spawns its own bullets. The one shot not drawn on clients was fired inside the Python call itself.
   - **Real mouse taps by the host:** 4 of 4 shots appeared on both clients with identical transforms.
   - **Real mouse taps by remote client P269:** the server spawned 9; the owning client and the proxy each drew 9, all identical.
   - **Aim:** `GetBaseAimRotation` matched the client control rotation on the server.
   - No `Blueprint Runtime Error`, `Accessed None` or `RIXE S1 dropped` lines in the editor log.
3. **Packaged Development Win64 build of `2339dec`:** `RunUAT BuildCookRun`, same parameters as section 8; cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, ~965 MB. Output `D:\RIXE_Builds\dev-2339dec`, log `D:\RIXE_Builds\build-dev-2339dec.log`.
4. **Smoke run of that build** (25 Nov 2026 19:20–19:25 UTC, single local player plus bots; log `D:\RIXE_Builds\evidence-2339dec\smoke-2339dec-fps.log`):
   - 3 victories (blue, red, red), each followed by `ProcessServerTravel`;
   - 0 `Blueprint Runtime Error`, `Accessed None` or `RIXE S1 dropped` lines;
   - quit through `QUITTER`; the log ends with `LogExit: Exiting.`;
   - the same 24 pre-existing D3D12 PSO errors and the same `LogRHI` error set as the `a301c34` smoke log.
   - During the run a second game instance was started by mistake by the desktop automation. It had no window, was ended with Stop-Process, and its log is kept as `stray-instance-2339dec-fps_2.log`. It is not part of the evidence.

### Not verified / limits

- **M6 weapon-actor part not done (audit item 14b).** Weapons are still spawned on every machine and are not replicated. The owning client's HUD ammo is still predicted locally: after one real-tap run the server had 20 and the owner showed 21.
- **The same-frame tap (L1) was not reproduced with real input.** Driven from Python, the server fired but neither client drew the cosmetic. Real taps from a remote client (9 of 9) and from the host (4 of 4) were all delivered. Python-issued RPCs outside the PIE world tick may explain this, but that is not proven.
- Owning clients now see their own tracers one round trip late, because there is no local prediction. Sending origin, direction and a seed in the fire RPC (the audit's "later" step) is not done.
- Unreliable multicast: under heavy load the budget is up to 2 RPCs per pawn net update, so some cosmetics may be dropped. Damage is not affected.
- The harness misses projectiles that hit a wall within one frame (~8 fps PIE with 3 windows), so counts were taken while aiming at the open sky.
- Single machine; no Internet or latency test; no dedicated server.
- Editor incidents:
  - At session start, 6 assets that differed from `main` after a save were backed up to `D:\RIXE_Backups\dirty-editor-assets-2026-11-25-item14` (with SHA256SUMS), restored from git and reloaded. Graph reads through the MCP mark Blueprints dirty, which is the likely cause.
  - The editor crashed once ("pure virtual function call") when a package was reloaded while its Blueprint editor was open. The crash report was not sent. No saved work was lost.

**Next verifiable action:** audit item 14b (authority-only replicated weapons), or item 15 (L14), as the owner prefers. The queued owner-decision items (L2, L13, respawn delay) are unchanged.

## 24. Phase 2 — audit item 14b (M6 weapon part): authority-only replicated weapons, single ammo source (25–26 November 2026)

Scope: audit section 6 item 14b (finding M6, weapon-actor part). Branch `phase2/item14b-replicated-weapons`, based on `main` @ `211b823`. Phase 2 stays **Non vérifiée**.

### Change (code commit `fed4266`; 14 Blueprint assets)

- **Weapon classes replicate.** `BP_ShooterWeaponBase`, the 8 `BP_Rixe_*` weapons and the 3 template weapons (`BP_ShooterWeapon_Pistol/Rifle/GrenadeLauncher`, used by bots) now have `bReplicates` and `bNetUseOwnerRelevancy`, with `bReplicateMovement` off. Each subclass stored its own `false`, so every class default was set and read back. `RixeAttachBits` and `RixeSkin` are replicated, so a client's `RixeSetupVisual` builds the same attachments and skin.
- **Only the server spawns weapons.**
  - `BP_ShooterCharacter.RixeBuildLoadout` is gated by `HasAuthority`. It is still called from BeginPlay and from `OnRep_RixeLoadout`, but it does nothing on clients.
  - `BP_ShooterNPC` BeginPlay spawns its weapon only on authority. The team tint still runs on every machine.
- **Clients follow the server's weapon state.**
  - `Owned Weapons` (player) and `Weapon` (bot) are RepNotify.
  - `OnRep_Owned Weapons` calls the new `RixeSyncOwned` on clients. It binds every weapon to its holder with the new `BP_ShooterWeaponBase.RixeBindOwner(Holder)`, which attaches the FP/TP meshes and sets the pawn owner. It then deactivates the non-current weapons and applies `RixeWeaponIdxRep`. It skips that last step on the owning client while its swap prediction is valid. When a proxy's firing flag is already set, it restarts the proxy's fire.
  - The holder is passed explicitly because a weapon's replicated `Owner` can still be unmapped when the pawn's OnRep runs. The first PIE run showed exactly this.
  - `OnRep_Weapon` (bot) does the same for the bot's single weapon.
  - `OnRep_RixeWeaponIdxRep` and `RixeWeaponReconcile` now check the index and the weapon's validity first.
- **One ammo source.**
  - `CurrentBullets` is written only on authority: the new `RixeConsumeAmmo` in `RixeFire`, the new `RixeInitAmmo` in `RixeSetupVisual`, and `RixeReloadDone`.
  - Clients keep a non-replicated `RixePredBullets`. It is used only for the local auto-reload check (`RixeCheckAutoReload`) and the `RixeReload` guard (`RixeAmmoLocal`).
  - `OnRep_CurrentBullets` resyncs that counter (refill raises it, otherwise min). It updates the HUD only when the owner is locally controlled and the weapon is its current weapon. The HUD therefore always shows the replicated server value.
- **Guards.**
  - Weapon BeginPlay binds `OnDestroyed` only on authority; the server's destroy replicates.
  - `MakeNoise` in `Fire` is authority-only.
  - `IsValid` guards sit before `StartFiring`/`StopFiring` in the character (input and `RepStartFire`/`RepStopFire` chains) and in the bot (`StartShooting`, `StopShooting`, semi-auto refire).
- **Tooling.**
  - Large graphs were edited by splicing nodes, because DSL exports of those graphs do not round-trip.
  - New logic lives in small functions written through the DSL. Every DSL-written function was read back.
  - All 14 Blueprints compile with warnings as errors.

### Tests

1. **PIE, listen server + 2 clients + bots** (editor, same machine, 25 Nov 2026 23:34–23:39 UTC). Helper `Saved/rixe_14b_test.py` (not shipped), copied to the evidence folder.
   - **First run, before the guard fixes.** The census showed the expected counts, but on clients some remote pawns' and bots' weapons were unattached with no pawn owner. 5363 `Bind Event to On Destroyed`, 13 bot `Start Firing` and 11 `MakeNoise` "Accessed None" errors were logged. This led to the `RixeBindOwner(Holder)` change, the authority gates and the `IsValid` guards above.
   - **Census after the fixes, at start and again after 3 server travels plus deaths and respawns.** Each world holds 23 weapons for 20 holders: 2 per player, 1 per bot. Nothing is ownerless.
     - Every client copy is `ROLE_SIMULATED_PROXY`; server copies are `ROLE_AUTHORITY`.
     - Every weapon is attached to its holder, with FP/TP meshes on `FirstPersonMesh/HandGrip_R` and `CharacterMesh0/HandGrip_R` and the right pawn owner.
     - The inactive weapon is hidden on all machines. `CurrentWeapon` and `RixeWeaponIdxRep` match everywhere.
   - **Remote client fire** (P605, 30 ticks): the server went 30 → 5. The owning client read 5 (predicted 5) and the other client read 5.
   - **Auto-reload trace** (P611, 120 ticks, sampled every 8 ticks): server, owner and proxy read 23 → 18 → 13 → 6 → 0 together. The server reloaded (`R`), and the refill to 30 reached both clients. There was no divergence at any sample.
   - **Host fire through the `IA_Shoot` chain** (`ServerRixeAction 1` + `Start Firing`, 24 ticks): 30 → 23 → 15 → 8 on the server and both clients.
   - **Swap** (`ServerRixeAction 2` for P608): server and both clients showed `cur=Revolver idx=0`, with the AR hidden and the Revolver visible.
   - **No `Blueprint Runtime Error`** from the start of the fixed PIE session to the end of the tests, including 3 `ProcessServerTravel`.
2. **Packaged Development Win64 build of `fed4266`:** `RunUAT BuildCookRun`, same parameters as section 8. Cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL` (349 s), ~965 MB. Output `D:\RIXE_Builds\dev-fed4266`, log `D:\RIXE_Builds\build-dev-fed4266.log`.
3. **Packaged host + client on one machine over loopback** (25 Nov 2026 23:48–23:54 UTC). The host was launched with `Lvl_ArenaShooter?listen`, the client with `127.0.0.1`. Logs and screenshots are in `D:\RIXE_Builds\evidence-fed4266`.
   - The client joined (`Welcomed by server` / `Join succeeded`). Both windows showed the same score and their own weapon in hand.
   - **A 1-s real mouse burst on the client** dropped its HUD ammo bar from full to about two thirds. That bar is driven by the replicated server value (screenshots `client-ammo-before/after.jpg`).
   - A victory was shown on both sides.
   - 0 `Blueprint Runtime Error`, `Accessed None`, `LogScript` warning or `RIXE S1 dropped` lines in either log, across both runs.
   - The same 48 `LogRHI: Error` compute-pipeline lines as the `2339dec` smoke log.
   - Run 2 ended through `QUITTER` on both sides (`LogExit: Exiting.`).

### New finding (pre-existing, not caused by this change)

- **A packaged listen host stops listening after a match restart.** In run 1 the host was started from the command line with `?listen`. Its `ProcessServerTravel` reloaded `Lvl_ArenaShooter` as `NetMode = Standalone` and closed the client connection. The client then loaded a standalone map with its own bots and scores.
  - PIE does not show this, because PIE keeps the net mode across travel.
  - Hosting through the in-game "Héberger" button was not tried.
  - This affects every packaged online match at the first victory, so it needs its own item (audit L16 area: the restart is a fire-and-forget `servertravel`).

### Not verified / limits

- **Owner HUD ammo is one round trip late.** The owning client shows the server value. Local prediction is used only to gate the auto-reload. (Fixed in section 48: the owner's HUD now shows the predicted value.)
- **Pre-existing behaviour, not changed:**
  - After a server auto-reload, holding the trigger does not resume fire until it is pressed again (`bFiringRep` is level-triggered; review finding). (Re-measured in section 49: server and client agree, no desync; resuming would be a gameplay choice. Changed by owner decision in section 51: a held trigger now resumes fire.)
  - The touch/swap toggle path does not guard a None `CurrentWeapon` during the weapon resolve window. (Fixed in section 49.)
  - The pickup path `EventAddWeaponClass` is not authority-gated. No pickup is placed in the RIXE maps, so this is not exercised. (Fixed in section 30, commit `bc74222`: the event is now gated to the server.)
- **The Action 9 loadout change was not observed:** the M1 rules defer it in the Arena map. The server-side rebuild path was exercised by every spawn, respawn and travel instead.
- **No late-join test** while a match is in progress. Clients rejoin only at server travel in PIE.
- **Single machine:** PIE and loopback only. No separate machines, no Internet latency, no dedicated server.
- Python `call_method` drives the fire, swap and loadout tests on the server copies. Real input was used only for the packaged client burst.

**Next verifiable action:** reproduce and fix the packaged listen-host travel defect documented above. Test both command-line `?listen` hosting and the in-game « Héberger » path; verify that the host remains in listen mode after `ProcessServerTravel` and that clients reconnect. Then continue with audit item 15 (L14). ADS timing, sprint rules, scoring and respawn delays are already decided in `DECISIONS_GAMEPLAY_2026-11-25.md`; implementation and validation remain queued as separate tasks.

## 25. Priority licence task — binary provenance audit (1 December 2026)

Task: `PRIORITY_LICENCE_RESOLUTION_2026-11-29.md` steps 1–5. Branch `chore/licence-provenance-audit-2026-12-01`, base `main` `6382130`. No game code or `.uasset` was changed.

### Procedure

1. `Tools/bootstrap_template_content.py --ue-root D:/UE_5.8 --assemble-reference <DIR>` copies, unmodified, the packages the UE 5.8 project wizard installs for the First Person **Blueprint** template with the Arena Shooter variant (`TP_FirstPersonBP/Content` + High `Characters`, `LevelPrototyping`, `Input` + Standard `Weapons`, `Variant_Shooter` with its external actors/objects): 456 packages. The layout comes from `Templates/TP_FirstPersonBP/Config/TemplateDefs.ini`. A first attempt against the C++ template (`TP_FirstPerson`) gave only 263 exact matches, which showed the project came from the BP template.
2. `Tools/audit_template_provenance.py --reference-content <DIR>/Content` (Git blob SHA-1 comparison of all 539 manifest entries).
3. Import-table string scan of every non-exact package for `/Game/` and `/Engine/` references.

### Results

- 333 byte-identical: 128 `Characters`, 6 `FirstPerson`, 8 `Input`, 28 `LevelPrototyping`, 31 `Variant_Shooter`, 27 `Weapons`, 64 FirstPerson and 41 Arena Shooter external actors/objects. Classified `EPIC_EXAMPLE_VERIFIED_EXACT` (Unreal EULA only).
- 123 same path, different bytes: the Blueprints RIXE edited during phase 2 (`BP_ShooterCharacter`, `BP_ShooterPlayerController`, `BP_ShooterWeaponBase`…) and 100 Arena Shooter map actors. Classified `EPIC_EXAMPLE_DERIVATIVE_MODIFIED`, still blocked.
- 83 no match: 75 `Content/Rixe` and 8 actors/objects added to `Lvl_ArenaShooter`. Still blocked.
- Import scan: no reference outside `/Engine/`, the Epic template paths and `/Game/Rixe/`.
- `Content/Rixe` Git authors: only the owner account and Claude Code sessions.
- `Tools/validate_project.py` now enforces the new classifications (exact Epic Examples must carry the EULA-only licence and evidence). It passed locally (Python 3.11 from the UE install with current numpy/scipy/Pillow, not the pinned CI versions).
- Bug fixed: the bootstrap script previously auto-detected `TP_FirstPerson`, `TP_FirstPersonBP` and `TP_UEIntro_BP` separately; `--apply` would have copied 246 C++-template files into `Content/`. It now uses the exact wizard layout.

### Not verified / limits

- Not legal advice. Redistribution of the 123 modified Examples, the 8 map packages and the 75 RIXE candidates still needs the owner/legal decision; no RIXE licence was assigned.
- The 539 binaries remain in the public repository and its history (no history rewrite without owner confirmation).
- `--apply` was not exercised on a fresh clone.

## 26. Phase 2 — audit item 15: packaged listen-host match restart (1 December 2026)

Branch `phase2/listen-host-restart-v2`, base `main` `6326206`. The fix commits were written on 26 Nov 2026 by an interrupted session on the unpushed branch `phase2/listen-host-restart` (tested then on packaged `7a8ffcc`, logs in `D:\RIXE_Builds\evidence-7a8ffcc`) and re-applied here unchanged.

### Cause

The host's `servertravel` stops it accepting connections for the travel pause (4 s) and the map load. The reconnecting client waits in the IpConnection address-resolution phase, limited by `IpNetDriver.ResolutionConnectionTimeout` (engine default 20 s). On run 1 of section 24 the packaged host load took 16.2 s, so the client gave up about 150 ms too early and loaded a standalone map. The host itself kept listening; the `World NetMode = Standalone` line is printed by World Partition before the net driver starts listening, not a loss of listen mode.

### Changes

- `720df36`: `BP_RixeMatchRules` restart appends `?listen` only on a listen server (belt and braces; offline games unchanged).
- `546e282`: `Config/DefaultEngine.ini` sets `ResolutionConnectionTimeout=60.0`, matching `InitialConnectTimeout`.
- `65fe6a1`: **packaged cook fix.** Since `945ffae` (28 Nov) made the MCP plugins `Optional`, the cook commandlet no longer loaded them nor the `GameFeatures` plugin they pulled in, so the `GameFeatureData` scan rule in `DefaultGame.ini` failed an ensure and every packaged build failed (`ExitCode=25`, first seen on `546e282`, log `D:\RIXE_Builds\build-dev-546e282.log`). `GameFeatures` is now enabled Editor-only and the validator enforces it.
- `Tools/packaged_listen_restart_test.py`: repeatable command-line host/client restart check. It launches `fps/Binaries/Win64/fps.exe` directly and kills the process tree: the root `fps.exe` is only a bootstrap, and killing it left the game running on port 7777 in the first version (found and fixed during this session; rerun: PASSED, 0 leftover processes).

### Tests (packaged Development Win64 `65fe6a1`, one PC, loopback)

1. Build: `BUILD SUCCESSFUL`, cook `Success - 0 error(s), 0 warning(s)`, 965 MB, `D:\RIXE_Builds\dev-65fe6a1`. No MCP plugin in the staging manifests.
2. Command-line host `Lvl_ArenaShooter?listen` + client `127.0.0.1` (12:50–12:54 UTC): two victories, each `ProcessServerTravel …?listen`; the host listened on 7777 again 8.6 s and 4.4 s later; the client was `Welcomed by server` and the host logged `Join succeeded` after each restart.
3. In-game **Héberger une partie** (menu M) from a standalone start, then client `127.0.0.1` (12:55–12:58 UTC): the host browsed to `?listen?Name=Joueur38`, two victories and restarts, the client rejoined both times (screenshot `menu-host-client-after-2nd-restart.jpg`).
4. All four logs: 0 `Blueprint Runtime Error`, `Accessed None`, `LogScript` warning, ensure, network or travel failure. Same 48 `LogRHI: Error` compute-pipeline lines as earlier builds.
5. Evidence: `D:\RIXE_Builds\evidence-65fe6a1` (logs, screenshot), build log `D:\RIXE_Builds\build-dev-65fe6a1.log`.

### Observations / not verified

- `LogOnlineSession: Warning: OSS: Cannot create session 'GameSession': session already exists` when hosting through the menu: the Null session created at match start already exists; harmless here, not fixed.
- The in-game menu header still shows "RIXE" while the window title is FRAYSHIFT (rename incomplete; display only).
- Loopback on one machine only: no separate machines, Internet latency, packet loss, late join or dedicated server.

## 27. Phase 2 — audit item 16 (L14): movement time discrepancy, loopback A/B with emulated network (1 December 2026)

Build: packaged Development `65fe6a1` (contains the L14 flags from PR #74). One PC, loopback; host `?listen` and client both started with `PktLag=60 PktLagVariance=20 PktLoss=2` (the log confirms `PktLag set to 60`), so about 120 ms round trip plus 2 % loss each way, and `LogNetPlayerMovement` at Verbose. The client character was moved with real keyboard input through the same 44-s sequence in both runs (walk, sprint, strafe, jumps, backwards).

| Run | Flags | Host discrepancy detections | Host `TimeStamp expired` | Host forced position updates | Client correction replays | Script errors |
|---|---|---:|---:|---:|---:|---:|
| A (13:12 UTC) | as committed (on) | 4 | 178 | 5 | 33 | 0 |
| B (13:14 UTC) | off via `-ini:Game` override (confirmed in log) | 0 | 203 | 2 | 48 | 0 |

Reading: detections were small (current discrepancy 0.25–0.28 s) and did not increase client corrections; run-to-run noise is larger than any difference. No visible rubber-banding on screenshots. Logs: `D:\RIXE_Builds\evidence-65fe6a1\l14`.

**Not verified:** the 2-machine test required by the config comment (real NIC/Wi-Fi jitter, separate clocks), speed hacks or teleports, Internet. The flags stay on; item 16 is partly verified only.

## 28. Phase 2 — late join while a match is in progress (1 December 2026)

Build: packaged Development `65fe6a1`, one PC, loopback. The host (`?listen`) played alone with bots for 45 s; the client then joined at 13:20:20 UTC with the score at 15–17.

- The client got a team (ÉQUIPE BLEUE), a weapon in hand and the same score as the host (15 | 17 on both screens).
- A 1-s real mouse burst on the client lowered its HUD ammo bar (screenshot `late-client-after-burst.jpg`); the score kept matching (16 | 18).
- The match ended at 13:20:40; after `ProcessServerTravel …?listen` the client was welcomed again at 13:20:51 (`Join succeeded` on the host).
- 0 `Blueprint Runtime Error`, `Accessed None` or `LogScript` warning in either log. Evidence: `D:\RIXE_Builds\evidence-65fe6a1\late`.

**Not verified:** late join on separate machines or over the Internet; a late joiner's view of other players' weapon attachments and skins was not checked in detail.

## 29. Editor tooling regression: `Optional` MCP plugins never loaded (1 December 2026)

`945ffae` (28 Nov) marked `ModelContextProtocol`, `MCPClientToolset` and `AllToolsets` as `"Optional": true` so that a clean install would not require them. They are Engine plugins under `D:\UE_5.8\Engine\Plugins\Experimental`, present in every UE 5.8 install, and with the flag the editor on this branch loaded none of them (no `LogModelContextProtocol` line, MCP unreachable). The same omission caused the packaged cook failure fixed in `65fe6a1` (section 26). The flag is removed; the plugins stay Editor-only (`TargetAllowList: ["Editor"]`) and the validator now forbids `Optional` on them. After the change the editor logs `LogModelContextProtocol: Tool search enabled` and MCP calls succeed. The shared default still keeps `bAutoStartServer=False`; the opt-in is per user in the ignored `Saved/Config`.

## 30. Phase 2 — pickup path gated to the server (1 December 2026)

Code commit `bc74222` (only `BP_ShooterCharacter`): `EventAddWeaponClass` (the `BPI_WeaponHolder` pickup entry point) now starts with `IsServer` → Branch; clients do nothing and receive the weapon through the replicated `Owned Weapons` (item 14b). `compile_blueprint` with warnings as errors passed. No pickup is placed in the RIXE maps, so this closes the path rather than fixing an observed bug.

### Tests

1. **PIE, listen server + 1 client** (editor on the worktree, 1 Dec 2026 13:37–13:38 UTC; play settings set in the Play menu and restored to Standalone / 1 player afterwards), helper `rixe_pickup_test.py`:
   - Client-world call of `Add Weapon Class(GrenadeLauncher)`: owned weapons unchanged (`[2, 2]`), 0 grenade launchers in both worlds.
   - Server-world call: server pawn `Owned Weapons` 2 → 3, one grenade launcher on the server; a later report shows the client copy at 3 owned and one launcher (replicated).
   - 0 `Blueprint Runtime Error` / `Accessed None` in the editor log.
2. **Packaged Development `bc74222`** (also contains the `Optional` removal of section 29): cook `Success - 0 error(s), 0 warning(s)`, no MCP plugin in the staging manifests; `Tools/packaged_listen_restart_test.py`: `travels=2 host_listens=3 client_welcomes=3 bad_lines=0 PASSED`; host + client screenshot shows armed bots, the client's weapon and the same score on both screens.
3. Evidence: `D:\RIXE_Builds\evidence-bc74222`.

**Not verified:** an actual pickup actor in a map (none placed); separate machines.

## 31. Phase 2 — audit L13: server-side sprint rules (1 December 2026)

Branch `phase2/l13-sprint-rules-v1`, base `main` `0323f8c`. Code commit `af14d22` (11 Blueprint assets: `BP_ShooterCharacter`, `BP_ShooterWeaponBase`, the 8 `BP_Rixe_*` weapons and the template `BP_ShooterWeapon_Pistol`). Rules from `DECISIONS_GAMEPLAY_2026-11-25.md` section 3. Phase 2 stays **Non vérifiée**.

### Change

- `RixeApplySpeed` grants the 900 cm/s sprint speed only when sprint is held, ADS is off and `RixeSprintDirOk` is true: horizontal velocity within 45° of the actor's facing, or below 50 cm/s (starting from a standstill). The result is kept in `RixeSprintFast`.
- `RixeSprintTick`, spliced at the start of Event Tick, runs while sprint is held on the server and on the owning client: ADS, a reload in progress or a firing weapon ends the sprint (`RixeEndSprint`, which also clears the controller's `RixeSprintSrv` on authority); otherwise it re-applies the speed so the direction rule follows the real velocity. Sprint input pressed during ADS or a reload is therefore dropped on the next tick.
- Fire: `Fire Bullet` now calls `RixeSprintGate` first. If the holder is sprinting it ends the sprint and, when the sprint speed was active, opens a sprint-out window of the current weapon's `RixeSprintOutTime` (pistol and revolver 0.15 s, SMG 0.22, shotgun 0.23, AR 0.25, DMR and LMG 0.40, sniper 0.60; template weapons 0.25, template pistol 0.15). Shots inside the window are refused on that machine; a full-auto weapon starts firing when the window closes (its refire timer keeps running), a semi-auto press is fired once at the end of the window (`RixeSprintOutShot`, with the holder's current aim). Bots have no sprint state and are unaffected.
- The server uses its own clock for its window; the owning client predicts the same rule locally. No timestamp is taken from the client.

### Tests

1. **Compile:** the 11 changed Blueprints plus `BP_ShooterPlayerController` and `BP_ShooterNPC` compile with warnings as errors.
2. **PIE, listen server + 1 client** (editor on `D:\fps 5.8`, 1 Dec 2026 14:12–14:21 UTC, `Lvl_ArenaShooter` with bots), helpers `rixe_l13_test.py` and `rixe_l13_dir.py` (not shipped):
   - Host pawn, server functions called directly: sprint on (855 = 900 × AR 0.95), ADS overrides (399), ADS ends sprint, sprint input ignored while aiming, no sprint after ADS release, fire gate refuses the shot and opens a 0.250 s window equal to the AR value, gate still closed inside the window: **8/8 PASS**.
   - Direction rule with real `AddMovementInput` on the host for 30 frames per direction (−90°…180°): `RixeSprintFast` matched the rule on every sample (8/8); steady samples: −70° and −90° at 570 cm/s gave 570, 180° gave 570, 0° and 40° gave 855.
   - Semi-auto: revolver gate while sprinting refused the press and set the pending shot; after the window its ammo went 6 → 5 (shot fired once).
   - Remote client through the real `ServerRixeAction` path on the server copy: sprint → 855; fire → sprint ended on the server, `RixeSprintSrv` false, window 0.25 s, ammo still 30 immediately, then 20 one second later and replicated to the client; reload while sprinting → the next server tick ended the sprint; sprint pressed during the reload → dropped on the next tick.
   - 0 `Blueprint Runtime Error`, `Accessed None` or `LogScript` warning in the editor log for the whole session, which included several match restarts.
   - Test-helper lesson: writing `CharacterMovement.Velocity` with Python `set_editor_property` on a PIE pawn reruns its construction and empties its weapon list; use movement input instead.
3. **Packaged Development Win64 `af14d22`:** `RunUAT BuildCookRun`, same parameters as section 8. Cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, 965 MB, `D:\RIXE_Builds\dev-af14d22`, log `D:\RIXE_Builds\build-dev-af14d22.log`. `Tools/packaged_listen_restart_test.py --travels 2`: `travels=2 host_listens=3 client_welcomes=3 bad_lines=0 PASSED`; 0 `Blueprint Runtime Error`, `Accessed None` or `LogScript` warning in either log; the same 48 `LogRHI: Error` compute-pipeline lines as earlier builds.
4. Evidence: `D:\RIXE_Builds\evidence-af14d22` (editor log extract, packaged logs, helpers).

### Not verified / limits

- The sprint input in the packaged build was not driven with a real keyboard; the rules were exercised in PIE through server functions, the real `ServerRixeAction` path and movement input. No player feel test.
- For one tick after a sprint press during ADS or a reload, the server can still apply the sprint speed before `RixeSprintTick` drops it; this is a one-frame window, not a sustained speed gain.
- Client prediction of the sprint-out window uses the client's own fire press time; under latency the server's window starts later, so the first server-side shot is up to one trip later than the client's predicted shot (cosmetic only: hits come from the server, item 14).
- Sprint speed values (600/900, ratio 1.5) were not re-measured; separate machines and Internet latency not tested.

## 32. Phase 3 — first EOS-independent slice: chat anti-spam, local text mute, EOS secret handling (1 December 2026)

Branch `phase3/chat-safety-eos-prep-v1`, base `main` `571415a`. Code commits `c7de2a4` (3 Blueprint assets) and `86f44f2` (`fps.uproject`). The owner asked on 1 Dec 2026 to continue with phase 3 although phase 2 is still **Non vérifiée**; phase 3 stays **Non vérifiée**.

### Change

- **Chat anti-spam and sanitising (phase 3 item 6, audit L12), server side.** `BP_ShooterPlayerController.RixeChatLine` runs after the existing 0.5 s cooldown in the action 3 path: newlines, carriage returns and the line marker `¦` are replaced, the text is trimmed and clipped to 100 characters, empty messages are dropped, at most 5 messages per player per 10 s, the same message (case-insensitive) is refused for 10 s, and the sender name comes from the server `PlayerState` (`:` and control characters replaced, 24 characters). Player lines are stored as `¦Name : text`.
- **Local text-chat mute (phase 3 item 6), client side.** `/mute <name>`, `/unmute <name>` and `/mutes` typed in the chat are handled by `WBP_RixeHUD.RixeChatCommand` and never sent; `RixeChatText` hides muted senders and shows a local note. The list (`BP_RixeGameInstance.RixeMutedNames`) lasts for the session and survives match restarts; it is not saved.
- **EOS plugins.** The owner enabled `OnlineSubsystemEOS`, `OnlineServicesEOS`, `OnlineServicesEOSGS` and `EOSVoiceChat` in the editor, which rewrote `fps.uproject` as UTF-16; `86f44f2` keeps the same content in UTF-8. `DefaultPlatformService` stays `Null`.
- **EOS secrets stay out of GitHub.** `Tools/eos_local_config.py` copies the credentials from a Git-ignored `secrets.eos.json` (template `Tools/eos_secrets.example.json`, `.gitignore` entry) or `RIXE_EOS_*` environment variables into Git-ignored user configs (editor `Saved/Config/WindowsEditor/Engine.ini`, or a local packaged build's `fps/Saved/Config/Windows/Engine.ini`), never prints them, refuses a non-ignored secrets file inside the repository, and `--disable` removes them. `Tools/validate_project.py` now fails on a tracked EOS secret-looking value, a tracked `secrets.eos.json`, EOS `+Artifacts=` in a tracked `.ini`, or a tracked `DefaultPlatformService` other than `Null`.
- `THIRD_PARTY_NOTICES.md` section 6 lists the EOS plugins and the EOS SDK runtime now staged in packaged builds.

### Tests

1. **Compile:** `BP_ShooterPlayerController`, `WBP_RixeHUD`, `BP_RixeGameInstance`, `WBP_RixeMenu` and `BP_ShooterGameMode` compile with warnings as errors.
2. **PIE, listen server + 2 clients** (1 Dec 2026 15:38 UTC), helper `rixe_chat_test.py` through the real `ServerRixeAction` path: a message with an embedded newline and carriage return became one line `¦Spam_Bot : hello FAKE : spoof` (the `:` in the player name `Spam:Bot` became `_`); the repeated message was refused; the 6th attempt within 10 s was refused; an empty message was refused; another player's message passed; on the client, `/mute spam_bot` returned handled, hid the 4 lines of that player and kept the host line, `/mutes` listed it, `/unmute` restored the lines, plain text was not handled locally: **15/15 PASS**. No `Blueprint Runtime Error` or `Accessed None`.
3. **Packaged Development Win64 `86f44f2`:** cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`, 992 MB (EOS SDK DLL now staged), `D:\RIXE_Builds\dev-86f44f2`, log `D:\RIXE_Builds\build-dev-86f44f2.log`. The EOS SDK initialises at startup and the game stays on the Null subsystem. `Tools/packaged_listen_restart_test.py --travels 2`: `travels=2 host_listens=3 client_welcomes=3 bad_lines=0 PASSED`.
4. **Packaged host + client with real keyboard input** (1 Dec 2026 ~16:04 UTC, one PC, loopback): messages typed in both windows reached both; `SPAM` after `spam` was refused; `/mute Joueur35` in one window hid the matching lines there only and was never shown to the other player; `/unmute` restored them (screenshot `packaged-chat-mute.jpg`). 0 `Blueprint Runtime Error`, `Accessed None` or `LogScript` warning in the 4 logs.
5. `Tools/validate_project.py` OK locally; `Tools/eos_local_config.py` tested with fake values on a scratch folder (writes one block, idempotent, `--disable` removes it, refuses incomplete credentials).
6. Evidence: `D:\RIXE_Builds\evidence-86f44f2`.

### Not verified / limits

- Mute is by display name: two players on one PC share the same saved name, so muting one hides both; a renamed player escapes the mute. A stable mute/block needs the EOS product user id.
- Voice mute, blocking, reporting and invitation anti-spam are not implemented. Privacy rules are not written yet.
- **No EOS feature works yet:** the Developer Portal product and client do not exist (the owner must sign in and accept the EOS terms); EOS login, lobbies/sessions, invitations, P2P/relay, separate machines and NAT tests remain.

## 33. Phase 3 — EOS product credentials wired locally, SDK initialises (1 December 2026)

- Developer Portal (organisation `frayshift`, product FRAYSHIFT, created by the owner): Live sandbox and deployment, one client `FRAYSHIFT-Client` with the GameClient policy (Lobbies, Sessions, Voice, Player Reports, Sanctions… allowed). No Dev sandbox yet.
- Credentials are only in the Git-ignored `secrets.eos.json` (owner pasted the ClientSecret through `Tools/eos_local_config.py --set-secret`; the client encryption key was generated locally). They were written to the Git-ignored `Config/UserEngine.ini`: `Saved/Config/WindowsEditor/Engine.ini` was tried first and is rewritten by the editor on exit, which dropped the block. `.gitignore` and `validate_project.py` now cover `Config/User*.ini`.
- **Editor test (1 Dec 2026 17:27 UTC):** `OSS: Created online subsystem instance for: EOS`; the EOS platform was created with the FRAYSHIFT product, sandbox and deployment (checked against the secrets file by a script, values not printed); `SDK Config Platform/Product Update Request Successful`; the ClientSecret does not appear in the log; 0 Blueprint runtime errors at startup.
- **Incident:** the ClientSecret was also pasted twice at a PowerShell prompt (visible in that terminal). The two lines were removed from the PSReadLine history file. Rotating the client secret in the portal is recommended before any distribution.
- **Not done:** player login. With a Blueprint-only project, `OnlineSubsystemEOS` can log a player in only through Epic Account Services (Epic account, `bUseEAS`); anonymous EOS Connect with a device id needs a small C++ module. Choosing between them is an owner decision (identity and scope). Lobbies, invitations, P2P and the packaged EOS build are not tested.

## 34. Phase 3 — anonymous EOS login through a C++ module (1 December 2026)

Owner decision (1 Dec 2026, in the session): anonymous EOS identity, accepting a C++ module. Branch `phase3/eos-anon-login`, code commit `bdcaa4f`, base `phase3/eos-userengine` (`a8fa3f5`). Phase 3 stays **Non vérifiée**.

### Change

- New C++ game module `Source/fps` with `fps.Target.cs` / `fpsEditor.Target.cs`; `fps.uproject` declares the module. Building from source now needs Visual Studio 2022 (MSVC 14.44 used here). No dedicated-server target.
- `URixeOnlineSubsystem` (GameInstance subsystem): reuses the `OnlineSubsystemEOS` platform, `EOS_Connect_CreateDeviceId` (reuses an existing id), `EOS_Connect_Login` with `EOS_ECT_DEVICEID_ACCESS_TOKEN` (null token, display name), `EOS_Connect_CreateUser` on `EOS_InvalidUser`. Blueprint API and states documented in `UNREAL.md`. Auto-login at game start (`rixe.eos.AutoLogin`, default 1). Without EOS the state is `Unavailable` and LAN/direct play continues. Product user ids are logged redacted.
- Why C++: `OnlineSubsystemEOS` is precompiled with `ADD_USER_LOGIN_INFO=0`, so its own Connect login cannot send the display name that device-id login requires, and Blueprint has no Connect device-id node.

### Tests

1. `Build.bat fpsEditor Win64 Development`: `Result: Succeeded` (first build, 0 warning in the module).
2. **PIE, listen server + 1 client** with the local EOS config (1 Dec 2026 17:37 UTC): both game instances `Anonymous login OK, product user 000...7ce`; EOS messaging connected; the client joined over the existing IP path (`Join succeeded`); 0 Blueprint runtime errors.
3. **Packaged Development `bdcaa4f`** (C++ compiled by BuildCookRun): `BUILD SUCCESSFUL`, cook `0 error(s), 1 warning(s)` (the EOS `bUseNewEcomFlow` notice), `D:\RIXE_Builds\dev-bdcaa4f`. `Tools/packaged_listen_restart_test.py --travels 2`: `PASSED`; host and client logs show `OSS ... EOS` and `Anonymous login OK`.
4. Evidence: `D:\RIXE_Builds\evidence-bdcaa4f`.

### Findings / limits

- **The local packaged build embeds the EOS credentials** (found in `fps-Windows.pak` by a byte search on 1 Dec 2026, values not printed): Unreal stages the local `Config/UserEngine.ini` layer. This is required for EOS to run, but builds in `D:\RIXE_Builds` made with EOS enabled must not be shared; the official build needs a dedicated, documented credential step and a rotated secret.
- In EOS mode the existing voice-chat session (`CreateSession` on the Null subsystem) fails with `Cannot map local player to unique net ID` (logged once per match, no Blueprint runtime error): engine voice is not registered. Voice must move to EOS (RTC lobby voice) or the session code must use the EOS identity. Text chat and gameplay are unaffected.
- Every instance on one PC and OS user gets the same EOS user (one device id). Two-player EOS tests need two machines or OS users.
- Not done: lobbies, private-party join code, invitations, P2P/relay, separate machines/NAT.

## 35. Licence resolution by owner decision and first public test build (1 December 2026)

**Licence (PR #92, merged as `27b98e4`, CI green).** The owner classified the 206 packages that were still blocked:
- the 123 modified Epic Examples and the 8 project-added map packages are redistributed as modified Examples under Unreal EULA section 5(b) only;
- the 75 `Content/Rixe` packages are original RIXE assets: 30 PolyForm Noncommercial and 45 CC BY-NC 4.0.

`Tools/validate_project.py` enforces the licence per path. No qualified legal review was obtained (EUR 0 budget); the owner accepted that risk. Commercial distribution stays blocked. This is not legal advice.

**Public test build `v0.1.0-test.1`** (spec section 24; owner decision of 1 Dec 2026 to publish a public pre-release):

1. **Source and build.** Packaged Development Win64 from a clean worktree of `main` @ `27b98e4`. The worktree has no `Config/UserEngine.ini` and no `secrets.eos.json`.
   - Command: `RunUAT BuildCookRun ... -archivedirectory=D:\RIXE_Builds\pub-27b98e4 -nocompileeditor`. The editor module DLL was copied from the main checkout, whose C++ source is identical, because Live Coding in the open editor blocks an editor-target build.
   - Result: game target compiled, cook `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL` in 10 min.
   - Log: `D:\RIXE_Builds\build-pub-27b98e4.log`.
2. **Secret check.**
   - A byte search of the staged build for the EOS ClientId, ProductId, SandboxId, DeploymentId, and the ClientSecret and encryption-key prefixes found 0 hits.
   - `UnrealPak -List` shows only the tracked `DefaultEngine.ini`, `DefaultGame.ini` and `DefaultInput.ini` as project config.
   - At runtime EOS reports "no settings found" and the game runs on the Null subsystem (LAN/direct IP), as designed.
3. **Network regression.** `Tools/packaged_listen_restart_test.py --travels 2 --tag pub27b`: `travels=2 host_listens=3 client_welcomes=3 bad_lines=0 PASSED`, with 0 Blueprint runtime errors or `Accessed None` in either log. This was one PC over loopback.
4. **Clean launch.** The release zip was extracted to a new folder and `fps.exe` was started. `Lvl_ArenaShooter` loaded, the process was still running after 45 s, and the log has no fatal or Blueprint error.
5. **Release contents.**
   - The zip `FRAYSHIFT-test-27b98e4-win64.zip` is 393 MB, SHA-256 `b1cf4fc8647120256c80cb8b0bb1fe14aa2f9531d51572a98d314ea4b985e897`.
   - It contains the staged build without `fps.pdb`, manifests or logs, plus `README_FIRST.txt` (from `Tools/release/PLAYER_NOTICE.txt`: launch steps, Unreal trademark/copyright notice, Epic terms, RIXE licences, no warranty) and `licences/` (`LICENSE`, `LICENSE-ARTWORK.md`, `THIRD_PARTY_NOTICES.md`).
   - GitHub pre-release: https://github.com/zallyx62/FRAYSHIFT/releases/tag/v0.1.0-test.1

**Status:** playable prototype / test build. It does not validate phase 2.

**Not verified:**
- separate machines and the Internet;
- a Shipping configuration (this is a Development build, so the console is available);
- signed executables.

## 36. Phase 2 — audit L2: server-side ADS time (1 December 2026)

**Rule implemented:** `DECISIONS_GAMEPLAY_2026-11-25.md` section 1.
- ADS is a progress value from 0 to 1 that starts when the server receives the request.
- Per-class times: pistol 0.18 s, SMG 0.19 s, shotgun 0.22 s, AR 0.27 s, marksman 0.35 s, LMG 0.45 s, sniper 0.45 s plus 0.10 s focus.
- Zoom-out takes 0.85 × the ADS time.
- Spread follows the progress value.

The implementation is described in `UNREAL.md` ("Server ADS time"). The client camera zoom uses the same times, at a constant rate.

**Tests**: PIE listen server plus one client, in one process, using the helper `Saved/rixe_l2_test.py`, which is not shipped. Every check passed and the log shows no `Accessed None` or Blueprint runtime error.
1. **Host pawn** (AR, through the server action path): 7/7 PASS.
   - Pressing ADS starts at alpha 0 and `RixeIsAds` is false.
   - At 0.200 s, alpha is 0.742 (expected 0.742).
   - At 0.463 s, alpha is 1.000 and `RixeIsAds` is true.
   - After release: 0.420 at 0.133 s, and 0.000 at 0.339 s (zoom-out over 0.23 s).
   - `RixeResetMoveState` sets alpha to 0 and `AdsSrv` to false.
2. **Remote client**, through the `ServerRixeAction` RPC on its server-side controller: 7/7 PASS, with the same expected values (0.633 at 0.171 s; 0.479 at 0.120 s after release).
3. **Sniper focus**, `RixeAdsAlpha(0.45, 0.10)` driven by the real timer: 3/3 PASS. Alpha is 0.668 at 0.367 s, still 0.884 at 0.486 s (after the 0.45 s ADS time), and reaches 1.000 at 0.603 s.

All three Blueprints compile with warnings treated as errors.

**Not done:**
- Movement speed still switches instantly to 420 cm/s instead of following the progress value. The server and client speeds must change together to avoid corrections, so this needs its own change.
- Flinch, the view push when an enemy hits you while aiming.
- Packaged-build and separate-machine tests.

## 37. Phase 2 — respawn delay, quit credit and single death credit (1 December 2026)

**Rules implemented:** `DECISIONS_GAMEPLAY_2026-11-25.md` section 2 (quit credit) and section 4 (respawn delay), plus the death-scoring hardening noted in section 22 (audit L17).

The suicide scoring itself (a team point only when enemy damage happened in the last 5 s) was already implemented in section 22.

**Changes** (`BP_ShooterCharacter`, `BP_ShooterNPC`, `BP_ShooterGameMode`):
- **Respawn delay.** `RixeScoreDeath` stores `RixeRespawnDelayV`: 3.0 s for a death credited to an enemy, and 4.0 s for a suicide or any death without enemy damage in the last 5 s. The `Delay` before `DestroyActor` in `Die` now reads that value. It used to be a fixed 5 s for players and 10 s for bots.
  - Player respawn still runs from the controller's `OnDestroyed` handler through the GameMode `RixeRequestRespawn`. It therefore happens 3 or 4 s after death, and stays blocked after a victory (M5).
  - Bots are refilled by the director on its 1 s tick once the corpse is gone, so a bot comes back 3–5 s after death.
- **Single death credit (L17).** `RixeScoreDeath` on players now runs once per pawn (`RixeDeathScored`), so a second `Die` call cannot score twice.
- **Quit credit.** The GameMode `OnLogout` handler calls `RixeLogoutCredit(ExitingController)` before destroying the pawn. If an enemy damaged the leaving player in the last 5 s and that death was not already scored, the enemy team gets the point.

**Tests**: PIE listen server plus one remote client plus bots, using the helper `Saved/rixe_respawn_test.py` (not shipped). Each test acts on the remote client's server-side pawn, and scores are read in the same frame as the action.

| Test | Score | Respawn or removal time | Result |
|---|---|---|---|
| Suicide (`Die`, no enemy damage) | unchanged | new pawn after 4.00 s | PASS |
| Enemy kill (real enemy projectile, `RixeNoteDamage`, then `Die` twice) | +1 once | new pawn after 3.02 s | PASS |
| Second enemy kill run | +1 | not measured: the respawn was blocked by a victory 2.6 s later, which is the intended freeze | partial |
| Quit credit (enemy damage, then `RixeLogoutCredit`, then `Die`) | +1, no second point | n/a | PASS |
| Bot death (bot's own value 4.00 s) | n/a | corpse destroyed after 4.05 s | PASS |

The earlier suicide run gave 4.03 s.

All three Blueprints compile with warnings treated as errors. There is no `Accessed None` or Blueprint runtime error in the log.

The first attempts failed because of the test helper, not the game: bots scored during the wait, a match ended mid-test, the helper picked a corpse, and a property name was wrong. The helper was fixed before the passing runs.

**Not done:**
- The 4.0 s delay for objective modes, because no objective mode exists yet.
- Choosing spawn points by distance and line of sight to enemies. The spawn point is still a random team start.
- Death cam. (22 December 2026: it exists, a view from above after a death, seen in the packaged build `7510e74a`.)
- Per-player kill credit and K/D (phase 5 statistics).
- A real disconnect over the network. `OnLogout` was exercised by calling the function directly.
- Packaged-build and separate-machine tests.

**Packaged regression (added in section 39):** a Development build of `6aeebd1` (`D:/RIXE_Builds/dev-6aeebd1`) passed `Tools/packaged_listen_restart_test.py --travels 2` on one PC: 2 match restarts, 3 host listens, 3 client welcomes, 0 error lines. This shows the change did not break hosting, joining or match restarts; the respawn timings themselves were not measured in the packaged build.

## 38. Phase 2 — movement speed follows ADS progress (1 December 2026)

**Rule implemented:** `DECISIONS_GAMEPLAY_2026-11-25.md` section 1. Movement speed, 600 to 420 cm/s, follows the ADS progress value; until now it switched instantly.

**Change** (`BP_ShooterCharacter` only):
- New `RixeMoveAdsAlpha` and `RixeMoveAdsSyncTime`. `RixeApplySpeed` now lerps from the walk or sprint speed to 420 with that alpha, times the weapon `RixeMoveMul`.
- `RixeSprintTick` (server and owning client) re-applies the speed during an ADS transition. It also tracks state changes and the 0.6 s after each change.
- Both machines run the same function. The server marks the change when it receives ADS action 7 or 8; the owning client marks it on local input.
- Accuracy timing on the server (section 36) is unchanged.

**Tests**: PIE listen server plus one client, using the helper `Saved/rixe_adsmove_test.py` (not shipped), with the AR (ADS time 0.27 s, `RixeMoveMul` 0.95, so 570 cm/s walk and 399 cm/s aim).

| Side | Samples while aiming in | End of aim-in | Samples while aiming out | End of aim-out | Result |
|---|---|---|---|---|---|
| Client local pawn (aim toggle on) | 519.9 at 0.079 s, 490.4 at 0.126 s, 455.8 at 0.180 s | 399.0 | 450.1 at 0.069 s, 500.6 at 0.136 s | 570.0 | 2/2 PASS |
| Server copy of the remote pawn (`ServerRixeAction` 7/8) | 534.8 at 0.056 s, 496.6 at 0.116 s, 451.0 at 0.188 s | 399.0 | 444.1 at 0.061 s, 484.6 at 0.115 s, 520.5 at 0.163 s | 570.0 | 2/2 PASS |

`BP_ShooterCharacter` compiles with warnings treated as errors. There is no `Accessed None` or Blueprint runtime error.

**Limits:**
- In real play the server starts the transition half a round trip after the client. During that window the client moves a little slower than the server allows, which may cause small corrections. This was not measured with latency.
- A Python call of a Server RPC from the client world runs locally in PIE, so the two sides were driven separately, not through one real RPC.
- Flinch is now implemented (section 39).
- Packaged-build and separate-machine tests were not run for this change.

## 39. Phase 2 — flinch while aiming (1 December 2026)

**Rule implemented:** `DECISIONS_GAMEPLAY_2026-11-25.md` section 1. An enemy hit while you aim pushes your view off target, and the effect builds with each hit.

**Change** (`BP_ShooterCharacter` only):
- New function `RixeFlinch`, called at the end of `OnRep_Current HP`. On the server it runs through the Blueprint RepNotify call, and on clients through replication, so it works on the machine of the player who was hit.
- It acts only when the pawn is locally controlled, `bRixeADS` is true, and health went down but is still above 0.
- New variables: `RixeLastHP`, `RixeFlinchT`, `RixeFlinchStack`.
  - The stack goes up by 1 for each hit within 1 s of the previous one, to a maximum of 4. After 1 s without a hit it starts again at 1.
  - Each hit adds pitch input of -0.3 x stack (the view kicks up by 0.75 degrees per stack level with the default input scale). It also adds a random yaw input between -0.15 x stack and +0.15 x stack.
- Provisional tuning; the decision record gives no number.

**Tests**: PIE listen server plus one client, using the helper `Saved/rixe_flinch_test.py` (not shipped). The test acts on the host's own pawn and deals three 5-HP hits through `ReceiveAnyDamage`, 0.2 s apart. The view change is measured 0.2 s after each hit.

| Mode | Pitch and yaw change per hit (degrees) | Stack | Result |
|---|---|---|---|
| Aiming | (0.75, 0.016), (1.5, 0.12), (2.25, 0.034) | 3 | PASS |
| Hip fire | (0, 0), (0, 0), (0, 0) | unchanged | PASS |

`BP_ShooterCharacter` compiles with warnings treated as errors. There is no `Accessed None` or Blueprint runtime error.

An earlier version of this change was lost when the editor crashed: the Blueprint was compiled while PIE was running. The change was rebuilt with PIE stopped and saved right after compiling.

**Limits:**
- Hits were dealt through the damage event on the host, not by a remote player's real shots. The client-side path (RepNotify on a remote client) was not run separately.
- A heal or respawn does not count as a hit. Damage from your own grenade also flinches you, as the rule does not say otherwise.
- Packaged-build and separate-machine tests were not run for this change.

## 40. Phase 2 — audit L3, L5, L7, L9, L10: server-side guards (1 December 2026)

**Items:** `AUDIT_PHASE2_COMBAT_AUTHORITY.md` section 3, low-severity findings L3, L5, L7, L9 and L10.

**Changes:**
- **L7 — damage receivers** (`BP_ShooterCharacter`, `BP_ShooterNPC`). A new function, `RixeDamageOk(Damage)`, now gates `EventAnyDamage`. Damage applies only on authority, only when the amount is above 0 (so NaN is refused too), and only while the receiver is alive. Negative damage can no longer heal.
- **L5 — hitmarkers on corpses** (`BP_ShooterProjectileBase`):
  - `RixeApplyHit` first stores the target's health before the hit (`RixeNotePreHP`: character, bot, or 1.0 for other actors).
  - The three hitmarker calls go through `RixeHitmarkerAlive`. It sends nothing when the target was already dead. The kill marker (kind 3) therefore fires only on the hit that crosses from alive to dead.
- **L3 — empty magazine** (`BP_ShooterWeaponBase`). `Fire Bullet` now calls `RixeFireGate`:
  - The existing sprint gate still applies.
  - With 0 rounds (server value, or the predicted value on the owning client), the shot is refused and `RixeCheckAutoReload` starts the reload. Ammo no longer goes below 0.
  - Not changed: the template `Fire` event still sets `TimeOfLastShot` and makes AI noise when a shot is refused. A magazine size of 0 is still not clamped. Both are configuration-level risks only.
- **L9 — score polling** (`BP_RixeMatchRules`). The `CheckScore` timer now starts only on authority.
- **L10 — client health at spawn** (`BP_ShooterCharacter`). `BeginPlay` sets `Current HP` to `MaxHP` only on authority. Other machines keep the replicated value and only refresh the health bar (`RixeHPClientInit`).

**Tests:**
- All five Blueprints compile with warnings treated as errors.
- PIE listen server + 1 client + bots, helper `Saved/rixe_lowguards_test.py` (not shipped):
  - L7 player: -50 damage leaves health unchanged (5.69 → 5.69); 10 damage still applies (→ -4.31). PASS
  - L7 bot: -50 damage leaves health unchanged (35.0 → 35.0). PASS
  - L5: a host-owned projectile hits a live bot, and `RixeHitSeq` goes from 1 to 2. After the bot is killed, a hit on the corpse leaves it at 2. PASS
  - L3: the host's AR is emptied, then `Fire Bullet` is called. Result: 0 rounds and `RixeReloading` true. PASS
  - L9: `CheckScore` timer active on the server copy `[True]`, inactive on the client copy `[False]`. PASS
- No `Accessed None` or Blueprint runtime error during the run.

**Packaged regression:** Development build of `653209f` (`D:/RIXE_Builds/dev-653209f`, cook 0 errors, 0 warnings) passed `Tools/packaged_listen_restart_test.py --travels 2` on one PC: 2 match restarts, 3 host listens, 3 client welcomes, 0 bad lines.

**S8 (recoil may be host-only) — refuted at runtime, no code change.** PIE listen server + 1 client, helper `Saved/rixe_recoil_test.py`: five shots through each player's own `Fire Bullet` path kicked the client view and the host view by the same 0.3 degrees per shot. The owning client runs `RixeFire` locally (remote copies skip it in `OnRep_bFiringRep`), so recoil is applied where the camera is.

**Not verified:**
- L10 with a real late-joining client. The change compiles and normal joins still work, but a third client joining after damage was not run.
- Packaged-build and separate-machine tests for this change.

## 41. Phase 2 — audit S5: range targets react on every machine (1 December 2026)

**Finding re-checked:** the audit said hits on `BP_RixeTarget` never register. In the current `ProcessHit`, both outputs of the `Cast To Character` node lead to the same branch, and `RixeFriendlyAuth` returns false for a non-character, so the server already called `RixeApplyHit` → `RixeTargetHit`. The remaining defect was the second half of S5: the target state was not replicated (the actor did not replicate), so only the host saw damage numbers and knock-downs.

**Change** (`BP_RixeTarget` only):
- The actor now replicates (`bReplicates` on the class default; the 9 targets placed in `Lvl_RixeRange` inherit it).
- `RixeTargetHit` first calls the new `RixeTargetRep(Damage, bHead)`. On authority, while the target is up, it stores the hit in the replicated `RixeRepDmg` and `RixeRepHead`, then increments `RixeRepSeq` (RepNotify).
- `OnRep_RixeRepSeq` replays `RixeTargetHit` with those values on clients only. Every machine therefore runs the same health, knock-down, text and 2.5 s reset logic.

**Test:** PIE on `Lvl_RixeRange`, listen server + 1 client, helper `Saved/rixe_target_test.py` (not shipped). The host's server weapon fired 3 real projectiles at the nearest target, 1000 cm away. On the client the target is a simulated proxy. 1 s later:
- server: health 34, up, 3 hits;
- client: health 34, up, 3 hits.

Result: **PASS**. `BP_RixeTarget` compiles with warnings treated as errors, and there is no Blueprint runtime error.

**Limits:**
- Two hits in the same network update reach the client as one (cosmetic only).
- A late-joining client sees targets at full health until the next hit.
- Packaged-build and separate-machine tests were not run for this change.

## 42. Phase 2 — audit L4: explosion damage per victim (1 December 2026)

**Finding:** the explosion loop calls `ProcessHit` with the blast centre as the hit location. This caused three problems:
- head multiplier on every victim when the blast was above head height;
- falloff by grenade travel distance instead of distance to the blast;
- flat damage across the radius, through walls.

**Change** (`BP_ShooterProjectileBase` only):
- `RixeApplyHit` now calls `RixeIsHeadX` and `RixeFalloffX` in place of `RixeIsHead` and `RixeFalloff`. For bullets (`Explode on Hit` false) these wrappers call the old functions unchanged.
- For explosions, the head check returns false, and the multiplier comes from the new `RixeBlastMul(victim)`:
  - a visibility line trace from the blast centre to the victim, ignoring the victim and the projectile; if it is blocked, the multiplier is 0;
  - otherwise the multiplier goes linearly from 1.0 at the centre to 0.25 at the explosion radius (`MapRangeClamped`).
- The victim reaches these functions through `RixeHitActorV`, which `RixeNotePreHP` sets at the start of each hit.
- The 0.25 edge value is provisional tuning: no approved number exists for explosions.

**Test:** PIE listen server + 1 client + bots, helper `Saved/rixe_blast_test.py` (not shipped). The host was given the template grenade launcher, and a real grenade projectile (radius 300) was moved next to full-health bots before `RixeApplyHit` was called the way the explosion loop calls it.

| Case | Distance | Damage | Expected | Result |
|---|---|---|---|---|
| Open ground | 100 cm | 37.50 | 37.50 | PASS |
| Open ground | 150 cm | 31.25 | 31.25 | PASS |
| Under the floor | 300 cm | 0.00 | 0.00 (blocked) | PASS |

No head multiplier was applied. An earlier run with a normal AR bullet gave its usual 22 damage at every offset, which shows the bullet path is unchanged.

The template grenade launcher has `RixeDamage` 0, because `RixeFire` overwrites the projectile damage with the weapon's `RixeDamage`. In the current game its grenades therefore deal no damage, and it is not part of the 8-weapon RIXE roster. For the test, its class default was set to 50 in memory only. It was reset to 0 afterwards and not saved.

`BP_ShooterProjectileBase` compiles with warnings treated as errors. There is no Blueprint runtime error.

**Not done:**
- Giving the template grenade launcher a damage value: grenades belong to the later grenade-throw work in spec section 33.
- Packaged-build and separate-machine tests.

## 43. Phase 2 — re-check of known reconnect defects; L16 and L18 decisions (1 December 2026)

No game asset changed. Editor on `main` `0b53a4c`, PIE listen server + 1 client + bots.

**Re-check of the defects listed in section 20:**
- **Reconnect UI errors** (health bar, HUD and bullet counter reading the destroyed pawn). The client world reconnected to the host with `open 127.0.0.1:17777` (helper `Saved/rixe_reconnect.py`): `Join succeeded` in under 1 s, and 0 `Blueprint Runtime Error`, `Accessed None` or "pending kill" lines afterwards.
- **Death and respawn of the client.** The client's pawn was killed on the server (helper `Saved/rixe_kill_client.py`). After the respawn delay there were still 0 such lines.
- **Late join with bots** (`BP_ShooterNPC` firing before its weapon replicated). The reconnect above joins a match with live bots; there was no `Accessed None`. The NPC `StartShooting` and `StopShooting` events now check `IsValid` on the weapon.

These defects are recorded as **not reproduced** on the current code. The earlier failures were in PIE on 25 November. The `RixeBindOwner` change, authority gates and `IsValid` guards added in section 24 cover these paths. They were not separately proven fixed on separate machines.

**L16 (restart is a fire-and-forget `servertravel` command) — kept, no change.** This exact path carries the listen-host travel fix (section 26) and has passed `packaged_listen_restart_test.py --travels 2` on every packaged build since then (sections 26, 30, 32, 34, 37, 40). Replacing it with another travel call would risk that regression for hardening only. Revisit when a dedicated server exists.

**L18 (every local player controller calls `CreateSession` for voice) — deferred to phase 3 voice.** With EOS enabled, the call logs `CreateSession - Cannot map local player to unique net ID` once per match on host and client (seen again in this run), as noted in section 34. Voice has to move to EOS lobby voice (RTC) anyway, so the session call will be replaced there rather than patched now. Text chat and gameplay are unaffected.

**Remaining before phase 2 can be proposed for validation:**
- the owner's two-machine test (LAN or Internet), including latency, disconnect and reconnect;
- S7 (movement speed outside CharacterMovement prediction): the proper fix needs C++ and the owner's approval;
- a packaged test of sections 38–42 on two machines.

## 44. Phase 2 — audit S7: movement speed predicted inside CharacterMovement (2 December 2026)

**Owner approval:** C++ for S7 approved on 1 December 2026 in the session.

**Problem:**
- Sprint and ADS speed were applied by changing `MaxWalkSpeed` from Blueprint, after a separate RPC.
- The client and the server switched speed at different moments, about half a round trip apart. This was outside the CharacterMovement saved moves, so under latency the server could correct the player.

**Change:**
- New C++ classes in `Source/fps`:
  - `URixeCharacterMovement` (a `UCharacterMovementComponent`);
  - `ARixeCharacter` (an `ACharacter` that uses it).
- `BP_FirstPersonCharacter` is reparented from `Character` to `RixeCharacter`, so both `BP_ShooterCharacter` and `BP_ShooterNPC` get the component. Existing movement settings are kept (checked: jump 420, air control 0.6, crouch 300, bots unable to crouch).
- **Saved moves.** The owning client's sprint and aim intent travel with every saved move (custom flags 0 and 1).
- **Speed blend.** The ADS speed blend advances inside the move with the move's own delta time. The aim-in time is the weapon's ADS time; aim-out takes 0.85 of it. On a correction the client replays from the blend value saved with each move.
- **Maximum speed.** `GetMaxSpeed` returns `lerp(sprint ? 900 : 600, 420, blend) × weapon movement multiplier` while walking or falling (unchanged values).
- **Server checks.** For a remote player, the server only allows sprint when its own rules allow it: sprint action received, weapon not firing or reloading, and moving within 45 degrees of facing. It uses aiming speed if either the move or the server's ADS state says the player aims. A modified client therefore cannot sprint while aiming or firing.
- **Blueprint.** `BP_ShooterCharacter.RixeApplySpeed` now starts with `RixeSyncMove`. It passes sprint, aim, weapon busy state, movement multiplier and ADS time to `RixeSetMoveInputs` on the owning client and the server. The old `MaxWalkSpeed` value is ignored once the component is in control.
- **Bots.** They never call it and keep the engine behaviour.

**Build:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`, no warning in the new files.

**Tests** (PIE listen server + 1 client + bots):
- **Speed blend:** helper `Saved/rixe_s7_speed_test.py` (the section 38 test, reading `GetMaxSpeed`), AR (ADS 0.27 s, multiplier 0.95):

| Side | Aiming in | End | Aiming out | End | Result |
|---|---|---|---|---|---|
| Client's own pawn | 533 at 0.058 s, 493 at 0.122 s, 449 at 0.191 s | 399 | 439 at 0.053 s, 484 at 0.114 s, 528 at 0.172 s | 570 | 2/2 PASS |
| Server copy of that pawn | 496 at 0.111 s, 452 at 0.155 s, 424 at 0.206 s | 399 | 466 at 0.095 s, 505 at 0.167 s | 570 | 2/2 PASS |

- **Corrections under latency:**
  - Setup: helper `Saved/rixe_netemu.py 120 1` (120 ms lag, 1 % loss, `p.NetShowCorrections 1`), then `Saved/rixe_s7_lag_test.py`. The client's own pawn ran forward for 8 s (13.2 m) while toggling aim every 0.5 s (16 toggles, speed between 399 and 570).
  - Result: no correction during the 7.5 s of toggles. The only corrections were in the first 0.35 s: the server copy was pushed sideways (X axis) at the start position before the toggles began, which is not a speed difference.
  - Positive control: moving the pawn 150 cm on the server only (`Saved/rixe_force_correction.py`) produced the expected "Server: Error" and "Client: Error" lines, so the detector works.
- 0 `Blueprint Runtime Error` or `Accessed None`; `BP_FirstPersonCharacter`, `BP_ShooterCharacter` and `BP_ShooterNPC` compile with warnings treated as errors.

**Packaged regression:** Development build of `3f3d451` (C++ compiled by BuildCookRun, cook 0 errors and 0 warnings, `D:/RIXE_Builds/dev-3f3d451`) passed `Tools/packaged_listen_restart_test.py --travels 2` on one PC:
- 2 match restarts, 3 host listens, 3 client welcomes, 0 bad lines;
- 0 movement-correction lines in the client log;
- 0 `Accessed None` or Blueprint runtime errors in either log.

**Limits:**
- Sprint was not driven by real key input under latency in PIE. Sprint uses the same saved-move path, but the server-side sprint permission still arrives by RPC. A few corrections are possible at the very start of a sprint under latency.
- The server's ADS spread timing (section 36) still uses the RPC time, separate from the movement blend.
- Packaged two-machine test still needed.

## 45. Phase 3 item 6 — block, report and privacy rules (2 December 2026)

**Scope:** spec section 12, phase 3 item 6 (minimal community safety before public tests), and section 17.2 (block, mute and report, local measures first, no automatic sanction).

**Change:**
- **`ARixePlayerState`** (C++, now the `PlayerStateClass` of `BP_ShooterGameMode`) replicates each player's EOS product user id (`RixeProductUserId`).
  - The owning client sends its id through `ServerSetProductUserId`.
  - The server accepts only 32 hexadecimal characters; it rejects any payload over 64 characters.
  - The id is never shown in the UI.
- **`URixeSafetySubsystem`** (C++ GameInstance subsystem), driven from the chat box:
  - `/block name`, `/unblock name`, `/blocks`.
    - Blocking hides the player's chat lines (it adds the name to `BP_RixeGameInstance.RixeMutedNames`) and mutes their voice locally (`GameplayMutePlayer`).
    - The list is saved on this PC only (`Saved/RixeSafety/Blocked.txt`, name and EOS id when known) and reapplied every 2 s and at the next launch. Nothing is sent.
  - `/report name category [context]`.
    - Categories: harcelement, triche, spam, inapproprie, sabotage (English names accepted). Context is limited to 200 printable characters.
    - Refused when the category is unknown, the player is not in the match, the target is the reporter (same player or same EOS id), the target was already reported in the last 10 minutes, or 5 reports were already sent in the last hour.
    - The report is sent with `EOS_Reports_SendPlayerBehaviorReport` (EOS Player Reports, free, visible in the Developer Portal) only when both players have an EOS identity. In LAN/direct mode the player is told the report was not sent. The game applies no sanction.
  - Every 2 s the subsystem also publishes the local EOS id on the player's own `ARixePlayerState`.
- **`WBP_RixeHUD.RixeChatCommand2`** now runs the safety commands first, then the existing `/mute` commands; plain text is still sent as chat.
- **`PRIVACY_RULES.md`:** draft privacy rules describing what data the game handles, where, and for how long, with the owner decisions still needed before an official release.

**Build:** `Build.bat fpsEditor`: Succeeded. The self-report fix was applied with Live Coding (`Live coding succeeded`).

**Tests:** PIE listen server + 1 client, EOS enabled locally (anonymous login), helper `Saved/rixe_safety_test.py` (not shipped), commands run through the client HUD:
- Both player states are `RixePlayerState`, and both carry a replicated 32-character EOS id.
- `/blocks`: "Aucun joueur bloque". PASS
- `/block` adds the name to the chat mute list and writes the file with the EOS id. PASS
- `/unblock` removes both. PASS
- Refusals all PASS: unknown category, unknown player, the reporter's own name, a target with the same EOS id. Plain text is not handled as a command.
- First run, before the self-check by EOS id: a report reached EOS and returned `EOS_InvalidRequest`, because on one PC both instances share one EOS user. This shows the call path works. The second run refuses it as a self-report.
- 0 Blueprint runtime errors.

**Not verified:**
- A successful EOS report between two different EOS users: it needs two PCs or two OS users. Planned for the owner's two-PC test.
- Voice mute, because no voice chat was active in PIE.
- The result of a report is only written to the log; the player sees "envoye" when the request is sent, not when EOS accepts it.
- Blocking works by display name plus EOS id, but chat hiding still matches by name (players blocked by EOS id are now added by their current name, see the review fixes below).

**Packaged regression of `f12b106`:** `RunUAT BuildCookRun` Development Win64 to `D:\RIXE_Builds\dev-f12b106\Windows` (`BUILD SUCCESSFUL`, cook 0 errors). `Tools/packaged_listen_restart_test.py --travels 2 --tag p3b`: listen host + client, 2 host restarts with client reconnect: PASS (client welcomed again after each travel; logs `fps/Saved/Logs/p3b_host.log` and `p3b_client.log` in the build folder, not committed). A first run (`p3`) stopped because the host window was closed from outside (`ViewportClosed`), not because of a game defect.

**Review fixes (after an independent code review of `f12b106`):**
- EOS identity is now proven, not just claimed: the client sends its EOS Connect ID token (`EOS_Connect_CopyIdToken`) with `ServerSetProductUserId`; the server checks it with `EOS_Connect_VerifyIdToken` and stores the id only if the token's product user id matches and no other player already holds it. Token limited to 8192 characters, at most 5 verification requests per player state, one at a time; the client resends at most 3 times per id.
- Every EOS Connect callback now ignores non-final results (`EOS_EResult_IsOperationComplete`).
- Ambiguous names (several players match) are refused for `/block` and `/report`; the local player is never a match.
- Blocking by EOS id now also hides chat: the current names of players blocked by id are added to the chat mute list and removed on `/unblock`.
- Voice muting uses `ClientMutePlayer` / `ClientUnmutePlayer` with the player's unique net id and is undone on unblock.
- S7 prediction: `FSavedMove_Rixe::CombineWith` keeps the start ADS alpha of the older move, and `ClientUpdatePositionAfterServerUpdate` restores the sprint/ADS wish flags after replay.
- `fps.Build.cs`: `CoreOnline` dependency (needed for `FUniqueNetIdWrapper`).

**Build:** `Build.bat fpsEditor`: the first link failed (LNK2019 `FUniqueNetIdWrapper::ToString`); fixed with `CoreOnline`, then Succeeded.

**Tests of the fixes (PIE listen server + 1 client, one PC):**
- EOS on: 8/10 checks. `identity_unique` PASS: the host's token was verified by EOS, and the client's claim of the same id (same EOS user on one PC) was rejected (`rejected an EOS product user id claim`). The 2 failures (`block`, first report) are the expected self-identity refusals caused by the shared EOS user on one PC.
- EOS off (`rixe.eos.AutoLogin 0`): 10/10 (block, unblock, LAN report refusal, refusals).
- S7 with 120 ms lag and 1 % loss, 16 sprint/ADS toggles while moving 856 cm: speeds 399-570, 0 `ClientAdjustPosition` / `Error` correction lines. Positive control (`Saved/rixe_force_correction.py`, forced server-side teleport): 10 correction lines logged, so the check does detect corrections.

**Still not verified:** EOS identity verification and reports between two different EOS users (two PCs); voice mute with live voice. (These fixes are packaged and regression-tested with the private-code change, see section 46.)

## 46. Phase 3 — shareable private-match code (spec section 79) (2 December 2026)

**Scope:** spec section 79 (shareable match code, approved 28 November 2026): short temporary code, no personal data in the code, revocation, attempt limit, "join with a code" field in the main menu, compatible with the LAN/direct path.

**Change:**
- **`URixePrivateCodeSubsystem`** (C++ GameInstance subsystem, `Source/fps`).
  - Host: `/code [minutes]` (default 60, 1-240) creates an 8-character code from a 32-symbol alphabet without I, O, 0, 1 (40 random bits from the OS GUID generator). `/code off` revokes it.
  - The code is never published. The host creates an EOS lobby whose id is `rixe1-` + SHA-1 of a salted code (`EOS_Lobby_CreateLobby` with `bEnableJoinById`, permission `JOINVIAPRESENCE`, presence and invitations off, so it is not listed in searches). The lobby holds the expiry time, build version and host address as lobby attributes; the lobby size limits the number of uses (8 guests by default).
  - Player: `/join CODE` (spaces and dashes allowed), or the main-menu join field: `WBP_RixeMenu` BtnJoin now sends text that `LooksLikeCode` (8 code symbols, no dot or colon) to `JoinWithCode`; anything else keeps the existing direct-address path.
  - Join: `EOS_Lobby_JoinLobbyById` on the hashed id, then the client checks expiry, version and address before `ClientTravel`. Clear refusals: invalid code, unknown or revoked code, full, expired, version mismatch, own code, EOS not available (LAN mode), operation already in progress.
  - At most 5 join attempts per minute per player. The host revokes the code at expiry, when it stops hosting (5 s watchdog) and on shutdown; a lobby created after a revoke or after the subsystem is gone is destroyed in the callback.
  - Results are shown in the chat box (`WBP_RixeHUD.RixeLocalNote`) and logged (`LogRixeCode`). The chat commands reach the subsystem through `URixeSafetySubsystem::HandleChatCommand`, which the HUD already calls.
- `fps.Build.cs`: `Sockets` and `EngineSettings` dependencies.

**Build:** `Build.bat fpsEditor`: first attempt failed (`LowLevelGetNetworkNumber` is not const), fixed, then Succeeded. The chat routing and the chat-box display were added with Live Coding (`Live coding succeeded`, twice). `WBP_RixeMenu` compiles with warnings as errors.

**Tests (PIE listen server + 1 client on one PC, EOS anonymous login on, helper `Saved/rixe_code_test.py`, not shipped), commands run through the HUD chat:**
- `/code 30` on the host: code published in EOS (`Create code: published`), e.g. `Code de partie : HXLD5T99 (valable 30 min, 8 joueurs)`. PASS
- `/code` on the client: refused (host only). PASS
- `LooksLikeCode`: true for the code, false for `127.0.0.1:7777`. PASS
- Host joining its own code: refused. PASS
- Invalid symbols (`ABC0OI1Z`) and too short (`ABCD`): refused. PASS
- Unknown code (`ZZZZ-ZZZZ`): EOS join fails, "Code inconnu ou revoque" shown in the client chat box. PASS
- 6th attempt within a minute: "Trop d'essais de code". PASS
- Real code, typed with a space (`HXLD 5T99`): lobby joined, attributes read, client travelled to `192.168.1.166:17777` and was welcomed by the host (`Join succeeded`). PASS (see limitation below).
- `/code off`: lobby destroyed (`EOS_Success`); joining the revoked code: "Code inconnu ou revoque". PASS
- `/code 1`: after about 60 s the host watchdog revoked the code (`Private code revoked (expired)`) and destroyed the lobby (`EOS_Success`). PASS
- 0 Blueprint runtime errors.

**Not verified / limitations:**
- On one PC both instances share one EOS user, which already owns the lobby, so the real join above does not prove that a second EOS user can join a `JOINVIAPRESENCE` lobby by id. Needs the owner's two-PC test, together with "lobby full" (needs more players than seats).
- The host address in the lobby is the host's local address and port: it works on the same LAN or with a forwarded port. Internet play without port forwarding needs EOS P2P/relay, a later step.
- Expiry is enforced by the host watchdog and checked by the joining client; it is not enforced by EOS itself.
- Block lists are not yet checked when a player joins by code (spec 79.2; done in section 47); the menu join shows the result in the chat box only when an in-game HUD exists.
- The code is not shown in a dedicated UI yet (only the chat box and log). (Grouped display, `/code show` and `/code copy` added in section 52.)

**Packaged regression of `2199370` (main `02f1cef`, includes the section 45 review fixes):** `RunUAT BuildCookRun` Development Win64 to `D:\RIXE_Builds\dev-2199370\Windows`: `BUILD SUCCESSFUL` (compile 10 actions, cook `0 error(s), 1 warning(s)`). The first compile attempt stalled while the editor was open (memory 17.5/21.2 GB committed); it completed once the editor was closed. `Tools/packaged_listen_restart_test.py --travels 2 --tag p46`: `travels=2 host_listens=3 client_welcomes=3 bad_lines=0`, PASSED (logs `fps/Saved/Logs/p46_host.log` and `p46_client.log` in the build folder, not committed). No fatal error, ensure or Blueprint runtime error in either log. This test does not exercise `/code` or `/join` (no EOS step in the packaged script), so the private code itself is verified only in PIE.

## 47. Phase 3 — block lists respected when joining by code (spec 79.2) (2 December 2026)

**Scope:** spec 79.2, "respect the block lists" for the shareable private-match code (section 46 limitation).

**Change (`URixePrivateCodeSubsystem`, `URixeSafetySubsystem`):**
- Player side: after joining the code's lobby, the client reads the lobby owner's EOS product user id (`EOS_LobbyDetails_GetLobbyOwner`). If that id is on the player's local block list, the join is refused ("Tu as bloque l'hote de cette partie") and the lobby is left before any travel.
- Host side: while a code is live, the host watches lobby members (`EOS_Lobby_AddNotifyLobbyMemberStatusReceived`). A member whose EOS id is on the host's block list is removed from the lobby (`EOS_Lobby_KickMember`). The block list itself is never published or sent.
- The client now waits 2 s after joining, checks that it is still a lobby member, then travels; a removed player gets "Acces refuse par l'hote" (the reason is not revealed).
- `URixeSafetySubsystem::IsProductUserIdBlocked` (matching by EOS id only; name-only entries do not apply to codes).
- **Fix of a section 46 defect found by this test:** the 5 s watchdog could revoke a new code between lobby creation and attribute publication (expiry still 0 then), so `/code` sometimes ended in "Code revoque". The watchdog now skips while a creation is in progress.

**Build:** `Build.bat fpsEditor` Succeeded; the watchdog fix with Live Coding (`Live coding succeeded`).

**Tests (PIE listen server + 1 client, one PC, EOS anonymous login, helper `Saved/rixe_code_test.py`, not shipped):**
- First run: `/code 30` ended in "Code revoque" right after creation (`Private code revoked (expired)`), which exposed the watchdog defect above. After the fix: code published. PASS
- Host EOS id written to the local block list (`Saved/RixeSafety/Blocked.txt`), PIE restarted, client `/join CODE`: "Tu as bloque l'hote de cette partie", lobby left (`EOS_Success`), no travel. PASS
- Block list cleared, PIE restarted, client `/join CODE`: still a member after 2 s, travelled to the host, `Welcomed by server` / `Join succeeded`. PASS
- 0 Blueprint runtime errors.

**Not verified / limitations:**
- Host-side removal of a blocked member is not tested: on one PC both instances share one EOS user, which already owns the lobby. Needs the owner's two-PC test.
- A player removed from the lobby has already been able to read the lobby attributes (including the host address) for a moment, and a modified client could ignore the removal and travel directly. A real guarantee needs the game server to refuse blocked players (or EOS P2P/relay instead of a published address); not done.
- Players blocked by name only (no EOS id known) are not matched for codes.
- Cross-play preferences (also in spec 79.2) are not implemented: there is only one platform (Windows) today.
- The packaged test below does not exercise `/code`, `/join` or block lists (no EOS step in the packaged script): the change itself is verified only in PIE.

**Packaged regression of `e82b3b4` (main, merge of PR #111):** `RunUAT BuildCookRun` Development Win64 to `D:\RIXE_Builds\dev-e82b3b4\Windows` (editor closed): `BUILD SUCCESSFUL` in 13 min 16 s. `Tools/packaged_listen_restart_test.py --travels 2 --tag p47`: `travels=2 host_listens=3 client_welcomes=3 bad_lines=0`, PASSED (logs `fps/Saved/Logs/p47_host.log` and `p47_client.log` in the build folder, not committed). No fatal error, ensure or Blueprint runtime error in either log.

## 48. Phase 2 — owner HUD ammo shows the predicted value (2 December 2026)

**Scope:** the section 24 limitation "Owner HUD ammo is one round trip late". The server stays the only authority on ammo (`CurrentBullets` is still written only on authority); only what the owning client displays changes.

**Change (`BP_ShooterWeaponBase`):**
- `RixeFire`: after `RixeConsumeAmmo`, the HUD now receives `RixeAmmoLocal` (server value on authority, `RixePredBullets` on clients) instead of the replicated `CurrentBullets`.
- `OnRep_Current Bullets`: the owner's HUD receives `RixePredBullets` after the existing resync (refill raises it, otherwise min), so a late server value no longer pushes the display back up during a burst.
- `RixeReloadDone`: the HUD receives the magazine size, which both branches have just set, instead of the possibly stale replicated value.
- New `RixePredArm` / `RixePredResync`: each client-side shot (re)starts a 0.6 s timer. When it fires and no reload is running, `RixePredBullets` is reset to the server value and the owner's HUD is refreshed. This bounds the error when the server refused shots the client predicted (dead pawn, server gates); without it the HUD stayed too low until the next reload (seen in the first test run below).

**Build:** `BP_ShooterWeaponBase` compiles with warnings treated as errors; only this asset changed.

**Tests (PIE listen server + 1 client + bots, one PC, `NetEmulation.PktLag 150`, helper `Saved/rixe_hud_test.py`, not shipped; the HUD value is read from the client's `Bullet Counter UI` widget):**
- First run, before the resync timer: client-only shots (server did not fire) left the HUD at 9 and 18 while the server had 30. This exposed the drift handled by `RixePredResync`.
- Client burst, 24 ticks (server fire started through `ServerRixeAction 1` on the server copy, as the 14b helper does): at every sample the HUD equalled `RixePredBullets` and the server value and was one shot ahead of the replicated value (e.g. HUD 28, replicated 29). End 18/18/18. PASS
- Client shots refused by the server (16 ticks, no server fire): HUD 16 → 10, then back to the server value 18 about 0.6 s after release. PASS
- Host burst, 16 ticks: HUD, server and replicated values equal at every sample (30 → 22). PASS
- Client burst until empty, 60 ticks: HUD equalled the server value at every sample and led the replicated value by two shots (one round trip); at 0 the auto-reload started and the HUD refilled to 30 with the server. PASS
- 0 Blueprint runtime errors.

**Not verified / limitations:**
- One PC with emulated lag only; not tested between two machines or over the Internet.
- The helper starts server fire directly on the server copy, so the server does not start a round trip late as with a real client RPC; in real play the HUD leads the replicated value by more, and the 0.6 s resync assumes a round trip shorter than that (a longer one only causes a short visual correction, then the min rule applies).
- During the 0.6 s window after a refused shot the HUD may still show too few rounds; the auto-reload gate uses the same predicted value, as before.
- Packaged build: see section 50 (startup, listen and travel regression only; the HUD values were not sampled in the packaged build).

## 49. Phase 2 — local weapon swap guarded against a missing current weapon (2 December 2026)

**Scope:** the section 24 limitation "the touch/swap toggle path does not guard a None `CurrentWeapon` during the weapon resolve window". Server authority over the weapon index (section 24) is unchanged.

**Change (`BP_ShooterCharacter`, code commit `e1fecd1`):**
- The owner's local swap chain is shared by `EventTouchSwitchWeapon`, `IA_SwapWeapon` and `IA_Weapon1` / `IA_Weapon2`. After the existing "more than one owned weapon" branch it called `DeactivateWeapon` on `CurrentWeapon` with no validity check.
- An `IsValid(CurrentWeapon)` macro now sits between that branch and `DeactivateWeapon`. When the current weapon is not yet resolved, the local swap is skipped; `ServerRixeAction 2` has already been sent and `RixeWeaponReconcile` applies the server index afterwards, as for any refused local swap.

**Build:** `BP_ShooterCharacter` compiles with warnings treated as errors; only this asset changed.

**Tests (PIE listen server + 1 client + bots, one PC, helper `Saved/rixe_hud_test.py` mode `nullswap`, not shipped):**
- Normal swap through the guarded chain (client's own pawn, `Touch Switch Weapon` event): AR → Revolver. PASS
- `CurrentWeapon` forced to None on the client's own pawn, then `Touch Switch Weapon`: the swap is skipped, `CurrentWeapon` stays None, and no `Accessed None` or Blueprint runtime error is logged. PASS
  - To force the value from Python, `Current Weapon` was made instance-editable for a test-only compile; the flag was reverted and the Blueprint recompiled before the asset was saved.
- Held trigger through a server auto-reload (`fire 160`, 150 ms emulated lag, re-measuring the section 24 note): server, client prediction and HUD go 30 → 0, reload, refill to 30, then stop firing while the trigger is still held, on both sides (`hud!=pred` 0 of 62 samples). Behaviour is consistent; whether a held trigger should resume after a reload is a gameplay choice not covered by the spec or `DECISIONS_GAMEPLAY_2026-11-25.md`, so it is left unchanged. (The owner then chose to resume fire; see section 51.)

**Not verified / limitations:**
- No negative control: the old graph was not re-run with a None weapon to show the original error.
- The real resolve window (spawn, respawn, travel) was not reproduced; the None state was forced.
- One PC only. Packaged build: see section 50 (no swap was pressed in the packaged run).

## 50. Phase 2 — packaged regression of sections 48 and 49 (2 December 2026)

**Code commit:** `5df9d3e` (`main` after PR #114; includes sections 48 and 49).

**Build:** `RunUAT BuildCookRun` Development Win64 (build, cook, stage, pak, archive) into `D:\RIXE_Builds\dev-5df9d3e` (local, not distributed). `BUILD SUCCESSFUL`, exit code 0.

**Test:** `Tools/packaged_listen_restart_test.py --build D:/RIXE_Builds/dev-5df9d3e/Windows --travels 2 --tag p49` on one PC (loopback): packaged listen host + packaged client, two server travels.
- Result: `travels=2 host_listens=3 client_welcomes=3 bad_lines=0` — PASSED. The scan for `NetworkFailure`, `TravelFailure`, `Connection TIMED OUT`, `Blueprint Runtime Error` and `Accessed None` found nothing in either log, across the pawn spawns and the two travels (the real weapon resolve windows of section 49).
- Logs (local): `p49_host.log`, `p49_client.log` under `D:\RIXE_Builds\dev-5df9d3e\Windowsps\Saved\Logs`.

**Not verified / limitations:**
- No input was driven in the packaged run: no shot, swap or reload, so the predicted HUD value (section 48) and the guarded swap (section 49) are not exercised in the packaged build, only shown not to break startup, listen, join and travel.
- One PC, loopback only; not tested between two machines or over the Internet.

## 51. Phase 2 — held trigger resumes automatic fire after a reload (2 December 2026)

**Decision:** owner's answer on 2 December 2026, "Oui, reprendre" (yes, resume). Recorded in `DECISIONS_GAMEPLAY_2026-11-25.md` ("Owner decision, 2 December 2026: held trigger after a reload").

**Change (code commit `f101b01`):**
- `BP_ShooterWeaponBase`:
  - `RixeReload` stores, in the new `RixeResumeFire` flag, whether the trigger was held on an automatic weapon when the reload started.
  - `StopFiring` (trigger release, swap, death) clears the flag.
  - At the end of `RixeReloadDone`, the new `RixeResumeAfterReload` restarts fire:
    - on the owning client, the listen host and bots, from the flag;
    - on the server for a remote client's pawn, from the controller's `RixeTriggerHeld`. The weapon flag cannot be used there, because the client's reload action (action 6) sets `bFiringRep` false, which stops the server copy and clears it. The resume goes through `ServerRixeAction 1`, so the usual server gates and `bFiringRep` replication apply.
- `BP_ShooterPlayerController`:
  - new `RixeTriggerHeld`, set by the new `RixeNoteTrigger` at the top of `ServerRixeAction`: action 1 sets it true, action 0 sets it false, and other actions leave it unchanged.
- A semi-automatic weapon never resumes.

**Build:** `BP_ShooterWeaponBase` and `BP_ShooterPlayerController` compile with warnings treated as errors; only these two assets changed.

**Tests (PIE listen server + 1 client + bots, one PC, 150 ms emulated lag, helper `Saved/rixe_hud_test.py`, not shipped):**
- Client, trigger held for 160 ticks (`fire 160`):
  - Server, client prediction and HUD go 30 → 0, reload, then resume together on both sides (server 28 and client 29 at the first sample after the reload).
  - They empty the second magazine, and the trigger is released during the second reload.
  - After that reload, both sides refill to 30 and do not fire again. PASS
  - Over 62 samples, the HUD equals the prediction in all 62 and equals the server value in 59; in the other 3 the HUD shows one more round than the server.
- Host's own pawn, same procedure (`hostfire 160`): resume after the first reload; no resume after a release during the second reload. PASS
- 0 `Accessed None` or Blueprint runtime errors in the editor log.
- First attempt (not kept): with only the weapon flag, the client resumed but the server did not, because action 6 clears the server copy. The client then showed 0 rounds while the server still had 30. This led to the controller-side trigger state above.

**Not verified / limitations:**
- One PC with emulated lag only; not tested between two machines or over the Internet.
- Packaged build: see below (startup, listen and travel regression only; no input was driven, so the held-trigger resume itself was not exercised in the packaged build).
- The helper drives the server action directly instead of real mouse input. Real input follows the same path (`IA_Shoot` → `ServerRixeAction 1/0` and local `StartFiring` / `StopFiring`).
- If a release (action 0) is refused by the server gate, for example when the action rate limit is reached, the server can resume while the client does not. The next release or press corrects it.
- Swap, death and respawn during a reload were not re-tested with this change; those paths call `RixeCancelReload` / `StopFiring`, which clear the weapon flag. (Tested afterwards: see "Swap and death during a reload" below.)
- The editor crashed once while making this change: a Blueprint was compiled while PIE was running. The weapon asset had already been saved; the controller edits were redone after a restart.

**Packaged regression of `2e269c6` (main, merge of PR #116):** `RunUAT BuildCookRun` Development Win64 to `D:\RIXE_Builds\dev-2e269c6\Windows` (editor closed): `BUILD SUCCESSFUL`, exit code 0. `Tools/packaged_listen_restart_test.py --travels 2 --tag p51` on one PC (loopback): `travels=2 host_listens=3 client_welcomes=3 bad_lines=0`, PASSED (logs `fps/Saved/Logs/p51_host.log` and `p51_client.log` in the build folder, not committed). No fatal error, ensure, `Accessed None` or Blueprint runtime error in either log.

**Swap and death during a reload (PIE, 2 Dec 2026, code `8a9843f` = `main`, same content as `f101b01`):** listen server + 1 client + bots, one PC, 150 ms emulated lag. New helper mode `interrupt <swap|die> [host]` in `Saved/rixe_hud_test.py` (not shipped): it holds the trigger on the rifle; as soon as the server copy of the weapon starts its automatic reload, it sends `ServerRixeAction 2` (swap) or applies 1000 damage to the pawn on the server, keeps the trigger held for 150 more ticks, then releases. Every weapon's ammo, `bFiringRep` and the controller's `RixeTriggerHeld` are traced on both sides.
- Client, swap: the reload is cancelled on both sides (rifle stays at 0, not refilled); the pistol becomes current and fires no round while the trigger stays held (15 → 15); `bFiringRep` false on both sides. PASS
- Client, death: the server reload is cancelled at death; the dead client copy stops reloading without refilling; after the respawn the new rifle has 30 rounds on both sides and does not fire while the trigger stays held. PASS
- Host's own pawn, swap: reload cancelled, the pistol does not fire (15 → 15). PASS. Observation: on the host, `bFiringRep` stays true while the trigger is held (the host does not send the reload action 6), so the client's copy of the host pawn also shows `bFiringRep` true on the pistol, with no round fired (15 → 15). (Fixed afterwards: see "Swap clears the fire flag" below.)
- Host's own pawn, death: reload cancelled; respawn with 30 rounds, no fire while held. PASS
- 0 `Accessed None`, Blueprint runtime or Python errors in the editor log during the runs.
- Environment note: this worktree's editor module (`UnrealEditor-fps.dll`) was older than the section 47 C++ change, so `WBP_RixeMenu` failed to compile on load ("Could not find a function named JoinWithCode"). Rebuilding `fpsEditor` with `Build.bat` fixed it; no asset or source change was needed.
- Limits: the helper drives the server actions directly, not real mouse input; the client-side local swap prediction was not driven (the client applied the swap from the replicated index); one PC only.

**Project hygiene (2 Dec 2026, branch `fix/uproject-eosshared`):**
- `fps.uproject` now lists `EOSShared` (enabled). The `fps` module already depended on it (`Source/fps/fps.Build.cs`), and UBT warned: "fps.uproject does not list plugin 'EOSShared' as a dependency". The plugin was already loaded through `OnlineSubsystemEOS`, so there is no runtime change. After the change, `Build.bat fps Win64 Development` no longer prints that warning.
- `Tools/bootstrap_template_content.py --apply` now warns about every copied Epic file that is neither tracked nor Git-ignored, so it is not committed by mistake. Checked with an untracked probe file in `Content/`: only that file was reported.

**Swap clears the fire flag (2 Dec 2026, branch `phase2/host-swap-firing`):**
- Change: `BP_ShooterCharacter.RixeServerSwap` now sets `bFiringRep = false` (with notify) when it accepts a swap, before it increments `RixeWeaponIdxRep`. A swap already stops the old weapon (`DeactivateWeapon` → `StopFiring`), and the new weapon does not fire until the trigger is pressed again. Before this change, the host's flag stayed true after a swap with the trigger held, because the host does not send reload action 6. Remote clients therefore saw the host as firing on the pistol. The client path already ended with the flag false, so both paths now behave the same. No gameplay rule changes.
- Test (PIE, listen server + 1 client + bots, one PC, 150 ms emulated lag, helper `interrupt swap [host]`):
  - Host swap during an automatic reload: the server and the client's copy of the host pawn show `bFiringRep` false right after the swap; the pistol fires no round while the trigger stays held (15 → 15). PASS
  - Client swap during a reload: same result on both sides (15 → 15). PASS
  - 0 `Accessed None` or Blueprint runtime errors.
- Environment note: after several automatic match restarts (victory, then travel), the editor copy of `Lvl_ArenaShooter` was left almost empty, and PIE spawned no pawn ("NO PLAYERSTART"). Reloading the map from disk fixed it; nothing was saved.
- Limits: one PC; driven by the helper, not real mouse input.

## 52. Phase 3 — private code easier to read, show again and copy (spec 79.1) (2 December 2026)

**Scope:** spec 79.1, "the host generates a short code, easy to read and to copy". This addresses the section 46 limitation "the code is not shown in a dedicated UI yet". It does not add a new UI widget: the code is still shown in the chat box.

**Change (`URixePrivateCodeSubsystem`, branch `phase3/code-show-copy`):**
- The code is shown in two groups of four (`DZV3-TQT7`). The grouped form can be typed or pasted back into `/join` or the menu field, because the dash was already accepted.
- `/code show` (host): shows the current code and the minutes left again. Without a live code: "Aucun code actif".
- `/code copy` (host): copies the grouped code to this machine's clipboard. The code is still never sent to other players.
- `fps.Build.cs`: `ApplicationCore` dependency (clipboard).

**Build:** `Build.bat fpsEditor` Succeeded (editor closed). A first attempt with Live Coding failed to link, because Live Coding cannot add a module dependency. A second Live Coding patch linked, but the editor then crashed at PIE start (`Assertion failed: Ret->IsA(T::StaticClass())`) because a header had been changed. Nothing was saved; the full build replaced both attempts.

**Tests (PIE listen server + 1 client, one PC, EOS anonymous login, helper `Saved/rixe_code_test.py`, not shipped):**
- `/code 30`: published. The chat note reads `Code de partie : DZV3-TQT7 (valable 30 min, 8 joueurs). /code copy pour le copier.` PASS
- `/code show` on the host: `DZV3-TQT7 (encore 30 min)`. On the client: "Aucun code actif". PASS
- `/code copy` on the host: Windows clipboard = `DZV3-TQT7` (read with PowerShell `Get-Clipboard`). On the client: "Aucun code actif". PASS
- Client `/join DZV3-TQT7` (grouped form): code accepted, `Welcomed by server`, `Join succeeded`. PASS
- `/code off`, then client `/join DZV3-TQT7`: "Code inconnu ou revoque". Then `/code show`: "Aucun code actif". PASS
- 0 `Accessed None` or Blueprint runtime errors.
- Note: in a first run, the helper sent the join in the same frame as `/code off`. The client then got `EOS_Lobby_LobbyAlreadyExists`, because on one PC both instances share the EOS user that still owned the lobby. That is a test-timing artifact; the run above waited for the lobby to be destroyed.
- Environment note: this worktree had no local `Config/UserEngine.ini` / `secrets.eos.json`, so EOS was not the active subsystem ("mode LAN sans code"). The Git-ignored local files were copied from the main checkout; nothing secret is committed.

**Not verified / limitations:**
- No dedicated widget yet: the code is shown in the chat box only. A button in the menu would need an owner-approved UI change.
- One PC only; a second EOS user joining by code still needs the owner's two-PC test (section 46).
- The packaged build was not rebuilt for this change.

**Fresh-clone check (step 5 of `PRIORITY_LICENCE_RESOLUTION_2026-11-29.md`):** clone of `main` `557f4b7` in `D:\RIXE_Builds\clone-557f4b7`, after `Tools/bootstrap_template_content.py --apply`. `Build.bat fpsEditor` Succeeded. `UnrealEditor-Cmd -run=CompileAllBlueprints -NullRHI` loaded and compiled 366 Blueprints (72 under `/Game`) with 0 errors, 0 warnings and 0 load failures. `git status` in the clone stayed clean. Log: `D:\RIXE_Builds\clone-557f4b7-compileall.log` (not committed).

## 53. Phase 2 item 6 — first performance baseline and provisional budgets (2 December 2026)

**Scope:** spec section 12, phase 2 item 6 (a performance baseline and provisional CPU/GPU, memory, frame-time and network budgets), spec section 8 (measure at 2, 10 and up to 20 players/bots, and not in PIE only) and spec section 30 (average FPS, 1 % low, frame time and spikes, with the scene, resolution and limits stated). Advanced presets and final optimisation stay out of scope. Phase 2 stays **Non vérifiée**.

**Tool:** `Tools/perf_baseline.py` (new). It launches the packaged game as a listen host on `Lvl_ArenaShooter` with the Unreal CSV profiler (`-csvCaptureFrames`). The frame rate is uncapped (`t.MaxFPS 0`, `r.VSync 0`). The pawn count comes from `set BP_RixeBotDirector_C TeamSize N` (development console command): the director fills or trims each team to N, so N = 1, 5 and 10 give 2, 10 and 20 pawns, the local player included. The tool discards the first 45 s of each capture (loading and bot spawning) and then summarises the CSV. `--client` adds a loopback client; `--exec "stat net"` makes the host write its network rates. The tool does not change any game file or setting.

**Environment:**
- Packaged Development build of `main` `f2a57c5`, built by `RunUAT BuildCookRun` in `D:\RIXE_Builds\dev-f2a57c5` (BUILD SUCCESSFUL; not committed, not distributed).
- PC: Intel Core i5-4670K (4 cores, 4 threads), NVIDIA GeForce GTX 1070 (driver 32.0.15.8228), 16 GB RAM, Windows 10, 1920×1080 display.
- Game: D3D12 (SM6), 1920×1080 window, default scalability (`sg.*` = 3, Epic); the game's startup turns off Lumen GI and reflections and selects TSR (`r.AntiAliasingMethod 4`). No upscaler or frame generation, so every frame counted is rendered. Sound is off (`-nosound`).
- Scene: the local player stands idle at spawn and the bots fight each other. Matches end and restart (server travel about every 70 s with 20 pawns), so the windows include match restarts.

**Results (about 128 s measured per run, after the 45 s warm-up; CSV files in `D:\RIXE_Builds\dev-f2a57c5\Windows\fps\Saved\Profiling\CSV`, not committed):**

| Pawns (live, median) | Avg FPS | 1 % low FPS | Frame time p50 / p95 / p99 (ms) | Frames > 50 ms | Game thread avg / p95 (ms) | Render thread avg (ms) | GPU avg / p95 (ms) | Physical / virtual memory max (MB) |
|---|---|---|---|---|---|---|---|---|
| 2 | 61.0 | 44.3 | 16.4 / 17.6 / 18.4 | 2 | 3.2 / 4.2 | 16.4 | 15.7 / 16.6 | 1294 / 3747 |
| 10 | 56.1 | 42.3 | 17.8 / 19.2 / 19.8 | 1 | 8.9 / 13.5 | 17.8 | 17.1 / 18.3 | 1361 / 3850 |
| 20 | 53.8 | 34.2 | 18.4 / 20.2 / 21.1 | 2 | 11.9 / 15.6 | 18.5 | 17.8 / 19.2 | 1374 / 3912 |

- **Limiting factor:** the GPU (GPU time ≈ frame time in every run). The game thread is the next limit: it grows from 3.2 ms (2 pawns) to 11.9 ms (20 pawns).
- **Network (20 pawns, host + 1 loopback client, `stat net`, 68 s):**
  - Host upload averages 3.7 KB/s, peaking at 9.7 KB/s; download averages 2.4 KB/s. `ServerReplicateActors` averages 0.5 ms, peaking at 14.5 ms.
  - Both games render on the same GPU and CPU in this run, so its FPS (21–24) is **not** a performance result.
  - The rates come from one loopback client. They are not Internet measurements and not per-player figures for a full lobby.
- **Finding — actors accumulate during a match:**
  - In the 20-pawn run, within one match, the counts grow steadily (CSV `ActorCount/*`):
    - `RixeCharacter` actors: 22 → 55.
    - `AIController` actors: 21 → 54.
    - generic `Actor`s: about 300 → 1100.
  - Only 20 characters move at any time, so dead bots' characters and controllers (and other short-lived actors) are not destroyed before the match ends.
  - The counts fall back at each server travel. Longer matches will therefore cost more game-thread time and memory.
  - Not fixed here; recorded as a follow-up.
  - **Corrected in section 54:** only the AI controllers really leaked. The CSV actor counts drop only at garbage collection, so the character and generic-actor growth was destroyed actors waiting for GC.

**Provisional budgets** (reference PC above, 1920×1080, default preset, 20 pawns; to be revised when graphics presets (spec 30) and the dedicated/host model are settled):

| Budget | Provisional target | Measured at 20 pawns | Status |
|---|---|---|---|
| Frame time | p95 ≤ 16.7 ms (60 FPS), 1 % low ≥ 45 FPS | 20.2 ms, 34.2 FPS | Over |
| Spikes | ≤ 1 frame > 50 ms per minute outside loading and match restarts | ≈ 1 per minute, restarts included | Within (to re-check without restarts) |
| Game thread (CPU) | avg ≤ 8 ms, p95 ≤ 10 ms | 11.9 / 15.6 ms | Over |
| GPU | avg ≤ 14 ms on the default preset | 17.8 ms | Over |
| Memory (process) | physical ≤ 2 GB, virtual ≤ 5 GB; no growth within a match | 1.37 / 3.91 GB; actors grow | Size within, growth over |
| Network (host, per client) | upload ≤ 32 KB/s average, `ServerReplicateActors` ≤ 2 ms average | 3.7 KB/s, 0.5 ms (one loopback client) | Within (not representative) |

These targets are engineering starting points, not owner-approved product rules. Spec 30 sets no universal FPS quota per preset.

**Not verified / limitations:**
- Shipping build: not measured. The CSV profiler and the console commands this tool uses are not available in Shipping.
- One PC, one map and one scene (idle player, bots only). There is no human combat, no measurement on other GPUs or CPUs, no dedicated server and no Internet or multi-PC network test.
- 1 % low is computed from the worst 1 % of frame times in the window and includes match-restart hitches.
- `RenderThreadTime` follows the frame time closely, probably because the render thread waits on the GPU. It is reported as measured.

## 54. Phase 2 item 6 follow-up — dead bots' AI controllers destroyed (2 December 2026)

**Scope:** the actor-growth finding of section 53 (spec section 30: no growth within a match). Phase 2 stays **Non vérifiée**.

**Root cause:**
- `BP_ShooterAIController.OnDeath` (template code) ran `UnPossess` and then `DestroyActor` on itself.
- In Unreal, `AController::K2_DestroyActor` is deliberately empty: the engine comment reads "disallow destroying controller from Blueprints". The call did nothing.
- Every dead bot therefore left a ticking controller with no pawn until the next server travel.
- The character and generic-actor growth in section 53 was not a leak. The CSV `ActorCount/*` stats are decremented in `AActor::BeginDestroy`, which runs at garbage collection. Destroyed actors keep counting until the next GC.
- In the `f2a57c5` 20-pawn capture, right after the GC that precedes the second match's restart:
  - characters: 17;
  - generic actors: 40;
  - AI controllers: still 57.

**Change (code commit `0e8dc77`):** `OnDeath` now calls `SetLifeSpan(0.1)` after `UnPossess`, in place of the no-op `DestroyActor`. Lifespan expiry destroys the controller in C++. No other asset changed.

**PIE (editor on `459fcb5` + the change, standalone, `TeamSize 10` = 20 pawns, helper `Saved/rixe_census.py`, counts of live actors in the server world every 10 s):**

| | t ≈ 18–59 s, AI controllers | bots (live + dead) |
|---|---|---|
| Before | 25 → 35 → 41 → 48 → 56 (about +0.7 per second) | 18–19 |
| After (two matches) | 16–19 at every sample | 18–19 |

- **Before the change:** after 1 minute, 40 controllers had no pawn. Helper `Saved/rixe_kill_bot.py` (`Die` on one bot) showed the pawn and weapon destroyed after the 3 s delay, but the controller still alive with no pawn. A direct `K2_DestroyActor` on a controller from Python also did nothing.
- **After the change:** the same helper showed the controller destroyed within 1 s, and the pawn and weapon destroyed by 6 s.
- No `Blueprint Runtime Error` or `Accessed None` lines in either run.

**Checks:**
- `compile_blueprint` with warnings as errors: OK.
- `UnrealEditor-Cmd -run=CompileAllBlueprints -NullRHI` (editor closed): 0 errors, 0 warnings, 0 load failures.
- `RunUAT BuildCookRun` Development Win64 to `D:\RIXE_Builds\dev-0e8dc77\Windows` (local, not distributed): `BUILD SUCCESSFUL`, exit code 0.
- `Tools/packaged_listen_restart_test.py --travels 2 --tag p54` (one PC, loopback): `travels=2 host_listens=3 client_welcomes=3 bad_lines=0`, PASSED.

**Packaged measurement (`Tools/perf_baseline.py --teams 1 5 10 --seconds 128`, same PC and settings as section 53):**

| Pawns | Avg FPS | 1 % low | Frame p95 (ms) | Game thread avg (ms) | GPU avg (ms) | Physical max (MB) | AI controllers after the pre-restart GC |
|---|---|---|---|---|---|---|---|
| 2 | 61.8 | 45.7 | 17.7 | 3.2 | 15.5 | 1279 | – |
| 10 | 53.1 | 26.1 | 21.4 | 10.1 | 17.9 | 1416 | – |
| 20 | 53.6 | 33.5 | 20.5 | 11.8 | 17.9 | 1390 | 7, 12, 10 (three matches) |

- **Leak:** in the `f2a57c5` capture, 57 and 50 AI controllers were still counted just before the restarts. In this capture, 7–12 remain, fewer than the bots alive.
- **Frame rate:** within run-to-run noise of section 53 (20 pawns: 53.8 → 53.6 FPS, game thread 11.9 → 11.8 ms). This fix removes the controllers' growth within a match; it brings no measurable frame-rate gain at current match lengths (about 70 s). The frame-time, game-thread and GPU budgets of section 53 stay over target.
- **Cold run:** a first 20-pawn run, straight after the build, gave 48.3 FPS, a 1 % low of 12.0 and 67 frames over 50 ms. This is attributed to first-run shader/PSO compilation on a fresh build, not measured separately; the warm runs above have 0–5 such frames.

**Not verified / limitations:**
- One PC, loopback only, bots only.
- No Shipping build, dedicated server, two-machine or Internet test.
- `RemoveOneBot` (bot director) also calls `DestroyActor` on a controller. That call is a no-op too. The controller is still destroyed, because the engine destroys a possessed pawn's controller when the pawn goes (`PawnPendingDestroy`, no player state). Not changed; noted in `UNREAL.md`.

## 55. Phase 2 item 3 — slide (spec 43.3) (2 December 2026)

**Goal:** crouch pressed while sprinting on the ground starts a short slide that is natural and controllable, with no invulnerability, no special hitbox and no network advantage (spec 43.3), under server authority.

**Implementation (`URixeCharacterMovement`, C++ only, no Blueprint change):**
- Start: crouch input (C toggle or Left Ctrl held, existing `bWantsToCrouch`) while on the ground, not already crouched, sprint active by the S7 rules (`RixeSprintActive`, so the server only allows it when its own copy allows sprint), horizontal speed ≥ `RixeSlideMinStartSpeed` and slide cooldown elapsed.
- Entry speed = speed × `RixeSlideBoost`, capped by `RixeSlideMaxSpeed`. Then constant deceleration; input steers the direction at most `RixeSlideSteerRate` deg/s and never adds speed.
- End: crouch released, leaving the ground, speed < `RixeSlideEndSpeed` or `RixeSlideMaxTime` reached; then `RixeSlideCooldown`.
- Capsule: the normal crouch capsule; no damage or hit change. `RixeIsSliding()` is BlueprintPure for future animation/audio.
- Prediction: runs inside `UpdateCharacterStateBeforeMovement`/`CalcVelocity` on the owning client and the server; saved moves carry the slide start state so replays after a correction restart from the same state; moves that start mid-slide are not combined.
- **Provisional values (Claude defaults, no owner decision record yet):** min start 700 cm/s, boost 1.15, max 1050, decel 900 cm/s², steer 60°/s, end 350 cm/s, max 0.9 s, cooldown 0.8 s.

**Environment:** branch `claude/phase2-slide` (base `459fcb5`), UE 5.8 editor, Windows 10, one PC, `Lvl_ArenaShooter`, PIE listen server + 1 client. Sprint/crouch driven by `Saved/rixe_slide_test.py` (ignored helper) through the same server action/RPC paths as the input bindings.

**Results:**
- Build `fpsEditor Win64 Development`: Succeeded. `compile_blueprint` with warnings as errors: OK for `BP_FirstPersonCharacter`, `BP_ShooterCharacter`, `BP_ShooterNPC`. CompileAllBlueprints (`-NullRHI -unattended`): 0 errors, 0 warnings, 0 failed to load.
- Sprint + crouch, no lag: client sprint 855 → slide peak 948, decelerates (701, 434), ends after 0.67 s, then crouch walk 300. Server copy: same peak 948, ~50 ms later.
- Walk + crouch: no slide (client and server). ADS + crouch: no slide.
- Second crouch 2.8 s later at 556 cm/s: no slide (below the start speed; cooldown not isolated by this test).
- 120 ms lag, 1 % loss (`p.NetShowCorrections 1`): two slides, client/server peaks 936/936 and 946/946, **0 corrections**; walk + crouch under lag: 0 corrections. Positive control (forced correction) produced the expected "Server: Error"/"Client: Error" lines.
- 0 Accessed None, 0 Blueprint runtime errors.

**Not verified / limitations:**
- Real keyboard input not tested (driven through Python on the same code paths); slide feel not judged by a human.
- No packaged build, no dedicated server, no two-machine or Internet test.
- No slope/gravity handling during the slide (flat deceleration only); jump during a slide not tested (crouched characters cannot jump by default).
- Server corrections do not carry the slide state; the client replays from its saved start state.
- No slide animation, camera tilt or sound yet.

## 56. Phase 2 item 3 — obstacle mantle (spec 43.3) (2 December 2026)

**Goal:** jump into a ledge climbs onto it ("franchissement d'obstacles", spec 43.3), fast and predictable, under server authority, with no invulnerability and no special hitbox.

**Implementation (`URixeCharacterMovement`, C++ only, no Blueprint or asset change):**
- Trigger: a jump press arms the check for `RixeMantleWindow` (the jump flag already travels in every saved move). While armed, standing (not crouched, not sliding), walking or falling, with input within 45° of facing: a capsule sweep finds a near-vertical wall within `RixeMantleReach`; a down trace just behind the face finds a walkable top `RixeMantleMinHeight`–`RixeMantleMaxHeight` above the current feet; capsule sweeps check that the path up, then forward, is clear and that the capsule fits on the ledge.
- Movement: custom movement mode `RixeCustomModeMantle` (`PhysCustom`): straight up to the ledge height at `RixeMantleUpSpeed`, then forward at `RixeMantleForwardSpeed`, with sweeps; if something blocks the path the mantle stops and the character falls (never passes through). Ends in walking at `RixeMantleExitSpeed`. `RixeIsMantling()` is BlueprintPure for future animation/audio.
- Prediction: runs on the owning client and the server from the same move inputs; saved moves carry the mantle start state (window, elapsed time, path points) so replays after a correction restart from the same state; moves that are mantling or armed are not combined. Leaving the mode by any other path clears the mantle. Bots (no `RixeSetMoveInputs`) never mantle.
- **Provisional values (Claude defaults, no owner decision record yet):** min height 50 cm, max 140 cm above the current feet, reach 45 cm, window 0.35 s, up 450 cm/s, forward 500 cm/s, exit 300 cm/s. Measured effect: ledges up to 200 cm are reachable with a jump; 260 cm is not.

**Environment:** branch `claude/phase2-mantle` (base `112400e`), UE 5.8 editor, Windows 10, one PC, `Lvl_ArenaShooter`, PIE listen server + 1 client. Test box (Engine cube, 300 × 100 cm, height varied) placed in the unsaved editor level at x = -534, face at y = 1156; the client pawn is teleported 450 cm before it facing it, walks forward and presses jump through `ACharacter::Jump` (same path as the input binding). Helpers `Saved/rixe_mantle_setup.py`, `Saved/rixe_mantle_test.py`, `Saved/rixe_bridge.py` (ignored, not shipped).

**Results:**
- Build `fpsEditor Win64 Development`: Succeeded, 0 warnings. CompileAllBlueprints (`-NullRHI -unattended`): 0 errors, 0 warnings, 0 failed to load.
- 100 cm, jump at the wall: mantle on client and server (6–7 frames, ≈0.28 s), feet end at 102 cm (box top + 2 cm) on both.
- 100 cm, jump 146 cm before the wall: no mantle; the jump alone clears the box (correct).
- 130 cm, jump at the wall and jump 148 cm before it: mantle on client and server (8 frames, ≈0.4 s).
- 200 cm, jump at the wall: mantle on client and server once the jump has raised the feet (10 frames).
- 260 cm: no mantle (out of reach). No jump (100, 130, 200 cm): no mantle, pawn blocked by the wall.
- 120 ms lag, 1 % loss (`p.NetShowCorrections 1`): three mantles (130 cm, near and early), client and server both mantle, server ≈0.2 s later (lag); **0 corrections during the mantles**. The only corrections are from the test's own teleport at setup; positive control (`rixe_force_correction.py`) produced the expected "Server: Error"/"Client: Error" lines.
- 0 Accessed None, 0 Blueprint runtime errors, no ensure. Three `servertravel` restarts (normal end of match) interrupted some runs; those runs were repeated.

**Not verified / limitations:**
- Real keyboard input not tested; mantle feel not judged by a human; no slope/ledge edge cases beyond flat boxes; no moving obstacles or other players in the path tested (the abort path is untested).
- No packaged build, no dedicated server, no two-machine or Internet test.
- Shooting and weapon handling during the mantle are unchanged (allowed); no mantle animation, camera motion or sound yet; first-person and third-person animation Blueprints see a custom movement mode they do not handle specifically.
- Bots do not mantle.

## 57. Phase 2 item 3 — interactive doors, C++ part (spec 43.3) (2 December 2026)

**Goal:** doors that are fast, predictable and natural to use, never slow movement down artificially and never block anyone unfairly (spec 43.3), under server authority over competitive interactions (spec 43.3, spec 12 phase 2 items 2–3).

**Implementation (C++ only, no Blueprint, asset or level change):**
- `ARixeDoor` (new, `Source/fps/Public|Private/RixeDoor.*`): Root → Hinge (yaw) → Leaf (default Engine cube 100 × 10 × 210 cm) + `AIOpenTrigger` box. Replicated `FRixeDoorState` (open, swing side, server time of the change) with RepNotify; the rotation is not replicated. Each machine moves the hinge at `OpenAngle / SwingDuration` from its current angle towards the target, and catches up the time already elapsed since the server change (latency, late join: a late joiner snaps). Actor tick only while swinging.
- Swing side: the server picks it from the user's side of the door plane, so the leaf always swings away from the user (never into them).
- No unfair blocking: the leaf's Pawn response is Overlap only while it swings (no shove, no trap, no damage; it still blocks bullets, visibility and the world). At the end of every swing Block is restored on every machine. Before that, the server checks for pawns inside the leaf (box overlap query). If a closing door finished on a pawn, it reopens on the same side, so a closed door is never passable. If an opening door finished in a pawn, the server moves that pawn out to the side of the leaf its centre is on (`TeleportTo` with spot check, then normal movement replication).
- Interaction: `ARixeCharacter::RixeInteract()` (BlueprintCallable, owning client) does a sphere sweep (radius 12 cm) on Visibility along the camera view for `RixeInteractReach`, then calls `ServerRixeInteract(ARixeDoor*)` (Reliable, WithValidation; validation never kicks). The client never sends a state. The server rejects the request without a controller, within `RixeInteractMinInterval` of the player's last accepted use, beyond reach + tolerance from its own eye point (`GetPawnViewLocation`) to the leaf collision, or without line of sight (Visibility, other pawns skipped, at most 4 re-traces). The door then rejects it if `bLocked` or within its own `MinToggleInterval`. The client has a matching local limit so a repeated key does not flood the RPC.
- Bots: with `bOpenForAI` (default on), an AI-controlled pawn entering `AIOpenTrigger` opens a closed door on the server. A 0.25 s server timer also covers bots already standing in it when a player closes the door. Doors stay open after a bot passes (no auto-close). The leaf and trigger do not affect navigation, so the navmesh stays continuous through the doorway. `bStartOpen` lets the level leave doors open.
- Blueprint helpers: `RixeIsOpen`, `RixeIsMoving`, `RixeGetOpenAlpha`, `RixeGetDoorState` (Pure), `RixeSetOpen(bOpen, AwayFrom)` (authority only), event `OnRixeDoorStateChanged` (all machines, for sound), `ARixeCharacter::RixeFindInteractDoor` (Pure, for a HUD prompt).
- **Provisional values (Claude defaults, no owner decision record yet):** swing 0.25 s, open angle 100°, per-door interval 0.3 s, per-player interval 0.2 s, reach 200 cm, server tolerance +50 cm, sweep radius 12 cm, AI trigger ±150 cm each side of the leaf, AI check every 0.25 s.

**Environment:** branch `claude/phase2-doors` (base `27165a9`), UE 5.8 (`D:/UE_5.8`), Windows 10, one PC, headless build in a worktree without `Content/FabPrivate/`.

**Results:**
- Build `fpsEditor Win64 Development`: Succeeded, 0 warnings, 0 errors (first attempt failed in UHT on a Blueprint-exposed `int8`; fixed).
- CompileAllBlueprints (`-unattended -nullrhi -nop4`): 0 errors, 0 warnings, 0 blueprints failed to load.

**Not verified / limitations:**
- **Not run:** PIE, multi-client, latency/loss tests, bots with doors, packaged build, dedicated server, two machines. No door is placed in any level yet and no input is bound, so no door behaviour has been observed.
- Remaining editor steps (director): create an `IA_Interact` input action and map a key in `IMC_Default`; on its Started event in the player character Blueprint call `RixeInteract`; place `ARixeDoor` instances (or a Blueprint child with a real mesh, materials and sound on `OnRixeDoorStateChanged`) in `Lvl_ArenaShooter`, with the hinge at the actor origin and the leaf along +X; rebuild the navmesh; optionally show a prompt from `RixeFindInteractDoor`.
- To test then: 2+ clients opening from both sides, simultaneous use, spam, use through a wall or from beyond reach, a player standing in the leaf when it closes or opens, bots through closed doors, late join, latency 120 ms / 1 % loss.
- A client may briefly depenetrate locally from a finished leaf before the server's push-out arrives (small correction possible). Reliable RPC: a client bypassing its local limit is refused by the server; flooding is bounded by the reliable buffer.
- No door animation curve, sound, mesh or prompt widget yet.

### 57.1 Editor wiring and PIE tests (2 December 2026)

**Changes (Content only, no C++ change since `42aa655`):**
- Input: new `IA_Interact` (Boolean, `Content/Rixe/Input`), mapped to **E** in `IMC_Rixe` (E was free; player-mappable name `Interact`, label "Interagir", category Commandes). `BP_ShooterCharacter` (child of `BP_FirstPersonCharacter` → `ARixeCharacter`) calls `RixeInteract` on the action's **Started** event, so a held key is one use. `WBP_RixeMenu`: new function `RixeAddInteractRow` called at the end of `PopulateKeys`, so the key can be rebound in the Keys tab. No gamepad binding (gap).
- Level `Lvl_ArenaShooter`: its only doorway was the Epic template `BP_DoorFrame` at (-950, 0, 0), an automatic sliding double door driven by a local overlap timeline (not replicated). **It is removed** and replaced by its own frame meshes as five static `StaticMeshActor`s (`RixeDoorFrame_0..4`, same meshes, transforms and `MI_FirstPersonColorway`, outliner folder `RixeDoors`) plus two `ARixeDoor` forming a double door: `RixeDoor_Arena_A` (hinge -1150, 0, 0, yaw 0) and `RixeDoor_Arena_B` (hinge -750, 0, 0, yaw 180); per instance leaf relative (100, 0, 120), scale (2, 0.1, 2.4) = 200 x 10 x 240 cm, `M_FlatCol`; `AIOpenTrigger` relative (100, 0, 120), extent (110, 150, 120). Owner-visible level design change: an automatic door became a manual (and bot-opened) one.
- **`OpenAngle` 85 on both instances** (class default stays 100). The frame is a 300 cm deep tunnel (posts 50 cm thick, ±150 cm in Y): at 100° the open leaf ends inside the posts and every trace to it hits the post, so it could not be closed again (observed in run 1). At 85° it stands 0–17 cm off the post face, can be aimed at, and leaves ~350 cm of passage.
- Navmesh rebuilt (static generation). Probe path (-950, ∓300, 50) ↔ (-950, ±300, 50): valid, not partial, 2 points, length 600 (straight through).

**Build and compile:** code commit tested `89ba315` (= `42aa655` merged with `main` `7aa7f0a`). `Build.bat fpsEditor Win64 Development`: Succeeded, 0 warnings, 0 errors (980 s). CompileAllBlueprints after all saves (editor closed, `-unattended -nullrhi -nop4`): **0 errors, 0 warnings, 0 blueprints failed to load**.

**Environment:** UE 5.8, Windows 10, one PC, PIE floating windows, listen server + 2 clients in one process, `Lvl_ArenaShooter` with its bots. Editor at ~13 fps with three PIE worlds.

**Procedure:** an editor Python helper (`Saved/rixe_door_test.py`, not shipped, git-ignored) teleports players on the server, aims their client camera at a leaf, and presses the key by injecting `IA_Interact` into the client's `EnhancedInputLocalPlayerSubsystem` (the real path: Enhanced Input → `BP_ShooterCharacter` → `RixeInteract` → `ServerRixeInteract`). It then logs, for every world, each door's open state, hinge yaw, alpha, moving flag and leaf Pawn response, plus client and server positions. Test-only adjustments during the runs: `BP_RixeMatchRules.ScoreLimit` raised on the server instance (bots reach 20 in ~90 s and the match `servertravel`s), `bOpenForAI` off except in the bot test.

**Results (run 2 = after the 85° fix; run 1 values in brackets where relevant):**
- Open from both sides, two clients at once (A from +Y, B from -Y and the reverse): each door opens on server and both clients, **the leaf always swings away from the user** (A: user at +Y → yaw -85, user at -Y → yaw +85; B mirrored). Close from the other side: OK. Final leaf Pawn response `ECR_BLOCK` on every world.
- Refusals: at 260 cm from the leaf the client finds no door and nothing is sent; a key pressed while aiming elsewhere does nothing. **Server-side** reach and line-of-sight refusals were **not exercised** (they need a modified client; the reach property is EditDefaultsOnly and the Python direct call does not send the RPC, see limits).
- Spam (press/release every other tick for ~9 s): 18–20 accepted toggles, **minimum server interval 0.301–0.306 s** (≥ `MinToggleInterval` 0.3), also under 120 ms. Holding the key gives a single use.
- Door closing on a player standing in the doorway: closes, then reopens on the same side within the next swing; the player is not moved, client = server afterwards.
- Door opening into a player standing where the leaf ends: the server moves the player out (-1112 → -1100 cm in X), client = server after 3 s, **3 server corrections over ~0.13 s and then none** (no loop, no stuck state). Same at 120 ms / 1 %.
- Bots (`bOpenForAI` on, both doors closed, 40 s): door A opened once by a bot, **10 different NPCs crossed** the doorway. At PIE start bots had opened both doors within 6–8 s.
- Late join: client 2 reconnected (`open 127.0.0.1:17777`, fresh client world) while A was open and B closed: it showed A open at 85° (snapped, not swinging) and B closed, same `ChangeServerTime` as the server; census: no mismatch on any world.
- Latency 120 ms / 1 % loss (`NetEmulation.PktLag 120`, `PktLoss 1`, confirmed by `LogNet: PktLag set to 120`): 0.15 s after a press the server leaf was at 48° and the clients still closed; 1 s later all worlds agreed. Open/close both sides, refusal at 260 cm, spam, push-out and late join all as above.
- Logs: **0 "Accessed None"** over both runs; no `RixeDoor`/`RixeCharacter` warning or error; no "stuck" message involving door actors (existing ones concern a `BP_WobbleTarget` and a template mesh).
- Anti-cheat notes: a finished leaf blocks pawns on every world (checked each time). Toggle spam cannot make a *closed* door passable: the leaf only lets pawns through while swinging, and a closing swing that ends on a pawn reopens; crossing a leaf mid-swing is equivalent to using an open door. Mantling over a leaf (static analysis only): the leaf is 240 cm tall, `RixeMantleMaxHeight` is 140 cm and the frame header leaves 10 cm above the leaf; a swinging leaf is Overlap for the Pawn channel, so the mantle sweeps ignore it rather than climb it. Not tested in PIE.

**Incidents:** run 1 ended in an editor crash caused by the test harness (`unreal.SystemLibrary.execute_console_command(None, ...)` from Python while three PIE worlds ran: assertion in `UnrealEngine.cpp`, call stack Python → Engine, not door code); no unsaved work was lost. Calling `RixeInteract` directly from editor Python on a client pawn does not send the Server RPC (RPC never appears with `net.RPC.Debug 1`); the key injection path does.

**Not verified / limitations:**
- **Not run:** packaged build, dedicated server, two machines or real Internet, gamepad, real keyboard in the PIE window (input injected instead), server-side reach/LOS refusal against a modified client, mantling in play.
- Clients may show a swing up to ~0.1 s ahead of or behind the server (catch-up from the estimated server time); a client can therefore see Block a moment before the server and get one small correction.
- The arena lost its automatic door (owner may prefer a different doorway or keeping one automatic door); provisional tuning unchanged (swing 0.25 s, 85° here, 0.3 s / 0.2 s limits, reach 200 + 50 cm); no sound, mesh, animation curve or HUD prompt yet; no gamepad binding for Interact.

## 58. Phase 3 item 2 — EOS P2P/relay transport for private-code matches, evaluation and opt-in prototype (2 December 2026)

**Scope:** spec 012 Phase 3 item 2 ("evaluate P2P/relay without assuming universal NAT traversal or a guaranteed zero cost") and item 4 (keep the LAN/direct path, rollback). Addresses the section 46 limitation "the host address in the lobby is the host's local address and port". Branch `claude/phase3-eos-p2p`, code commit `2d2cfdf`, base `main` `91895c6`. Phase 3 stays **Non vérifiée**.

**Evaluation (UE 5.8 installed build `D:/UE_5.8`):**
- **Path:** the engine ships the `SocketSubsystemEOS` plugin (already a dependency of `OnlineSubsystemEOS`): `UNetDriverEOS` plus `FSocketSubsystemEOS` over the EOS SDK P2P interface. Connect addresses are `EOS:<product user id>`; the P2P channel comes from the net driver name, so no port is involved. `UNetDriverEOS` falls back to `IpNetDriver` for every address that does not start with `EOS:` (client side) and for a listen URL with `?bIsLanMatch` / `?bUseIPSockets`.
- **Cost / licence:** engine code under the existing Unreal EULA, nothing to add to the repository; EOS P2P and Epic's relays are part of EOS Game Services, used by the existing FRAYSHIFT product with the anonymous Connect identity. No paid service, no new account. Epic's pricing page could not be read in this session (the docs site renders client-side, the services page redirects to a login), so "free" rests on the EOS terms already relied on in sections 33-34, not on a fresh check today.
- **NAT (from the SDK header `eos_p2p_types.h`):** EOS first tries a direct connection with NAT traversal, then Epic relays (`EOS_RC_AllowRelays`, SDK default). `NoRelays`: "clients with restrictive NATs may not be able to connect"; `ForceRelays`: relays only, more latency, hides IP addresses from peers. The engine reads `[SocketSubsystemEOS] RelayControl=` from `Engine.ini`. Limits: 1170-byte P2P packets, 32 connections per local user. Traversal is **not** universal: a network that blocks outbound UDP to Epic's relays will still fail; with direct connections peers learn each other's IP address.
- **Blocker found and worked around:** the engine's EOS socket subsystem gets its local user from `OnlineSubsystemEOS`'s own login, but RIXE logs in through its C++ device-id Connect login (section 34), which `OnlineSubsystemEOS` cannot do (`ADD_USER_LOGIN_INFO=0`). Using `NetDriverEOS` as is would fail to bind ("No local user set in LocalBindAddr"). The prototype installs its own `FSocketSubsystemEOS` (exported constructor) whose utils return the RIXE product user id, after shutting down the engine instance for the same online-subsystem instance.
- **Join flow change:** host listens through EOS P2P and publishes `[EOS:<host product user id>]` (bracketed so `FURL` keeps it whole) in `RIXEADDR`; the client checks it equals the lobby owner's id, then `ClientTravel`s to it. Everything else in sections 46, 47 and 52 (code, hash, expiry, version, block lists, attempt limit) is unchanged.
- **Risk to the existing path:** with the switch at 0 nothing is touched (IpNetDriver, direct address). With the switch at 1, a host that listens after login is P2P only: friends must also run with the switch at 1, and direct IP/LAN joins to that host no longer work (rollback: switch back to 0 and restart). The workaround depends on engine internals (`FSocketSubsystemEOS` registration and per-world lookup) and must be rechecked on each engine upgrade.
- **Conclusion:** free, within the approved scope and small enough as an **opt-in** prototype; not enabled by default until the two-PC test passes.

**Change:**
- `URixeOnlineSubsystem`: CVar `rixe.net.EOSP2P` (default 0, read when the login completes). At 1, after `Anonymous login OK`: installs the RIXE EOS socket subsystem and points the `GameNetDriver` definition at `/Script/SocketSubsystemEOS.NetDriverEOS` (fallback `IpNetDriver`). Logs `EOS P2P transport on` with the relay mode, or why it was not enabled (multi-client PIE on one PC, missing platform). `IsP2PActive()` (Blueprint pure). On game-instance shutdown the driver definition is restored and the socket subsystem released one frame later (PIE tears the game instance down before the world net driver).
- `URixePrivateCodeSubsystem`: publishes `[EOS:<id>]` when the host's net driver listens through EOS; logs `Create code: host transport EOS P2P|direct IP`. The client refuses an EOS address that is not the lobby owner's ("Adresse de l'hote invalide.") or when its own P2P transport is off ("L'hote utilise EOS P2P : mets rixe.net.EOSP2P=1 et relance le jeu pour le rejoindre.").
- `fps.Build.cs`: `SocketSubsystemEOS` dependency; `fps.uproject` enables the `SocketSubsystemEOS` plugin explicitly (it was already loaded through `OnlineSubsystemEOS`).
- To try it: add `[ConsoleVariables]` `rixe.net.EOSP2P=1` to the local `Config/UserEngine.ini` (or the build's `Engine.ini`) on **both** PCs, optionally `[SocketSubsystemEOS]` `RelayControl=ForceRelays` to hide IP addresses.

**Build and checks (this PC, worktree, editor of another session running on a different project folder):**
- `Build.bat fpsEditor Win64 Development` (`-NoHotReloadFromIDE`: UBT's Live Coding guard keys on the shared `UnrealEditor.exe` and was triggered by the other session's editor; this worktree's DLL is not loaded by it): `Result: Succeeded`, 0 warning.
- `UnrealEditor-Cmd -run=CompileAllBlueprints -unattended -nullrhi -nop4`: 366 Blueprints, `Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load`.
- Direct path regression, `UnrealEditor -game -nullrhi` host `Lvl_ArenaShooter?listen -port=17777` + client `127.0.0.1:17777`, one PC: with `rixe.net.EOSP2P=0` and with `=1` (no EOS credentials in this worktree, so `Anonymous login skipped` and the P2P code is not reached): `IpNetDriver listening on port 17777`, `Join request`, `Welcomed by server` in both runs; 0 Blueprint runtime error, fatal, ensure or `LogSocketSubsystemEOS` warning. PASS (the switch at 1 without EOS leaves the direct path intact).

**Not verified / limits (owner's two-PC test):**
- **Not run:** anything with EOS active. The local EOS credentials (`Config/UserEngine.ini`) are not readable from this session, so the P2P listen (`Initialized as an EOSP2P listen server` with `-LogCmds="LogSocketSubsystemEOS Verbose"`), the published `[EOS:...]` address, the P2P connect and the relays are **not verified**. On one PC both instances share one EOS user, and EOS P2P cannot connect a user to itself, so a real P2P join needs two PCs (ideally on different networks, one behind a strict NAT, then with `RelayControl=ForceRelays`).
- Owner test procedure: both PCs with EOS config and `rixe.net.EOSP2P=1`; host starts a match **after** the `EOS P2P transport on` log line, `/code 30`, check `Create code: host transport EOS P2P`; friend `/join CODE`; check `Welcomed by server`, play, match restart (server travel), host leaving, reconnect. Then the same with the switch at 0 on both to confirm the direct path.
- Not verified: packaged build, multi-client PIE (only the first game instance gets P2P; the others stay direct and log why), the EOS client policy allowing P2P (portal), latency through relays, the anti-cheat / block-list effect (EOS P2P authenticates the peer's product user id, which could later let the server refuse blocked players, section 47; not done).
- With the switch at 1 the host refuses direct IP joins; voice still runs on the Null session (section 34 limitation unchanged).

## 59. Phase 2 item 5 — packaged late-join and reconnect test (2 December 2026)

**Scope:** spec 012 Phase 2 item 5 (test with several clients, measure disconnects and reconnects) and the open project action 4 above (late join and reconnection). Late join had only been tested in PIE (sections 28, 43) and doors in PIE (section 57). Tooling only: no `Source/`, `Content/` or `Config/` change. Phase 2 stays **Non vérifiée**.

**Change:** new `Tools/packaged_late_join_test.py`. On a packaged Development build it starts a command-line listen host, lets bots play `--warmup` s, starts client A (late join), kills A without a clean disconnect after `--play` s, starts a fresh client B after `--gap` s and lets B play `--play-after` s, across at least one match restart. It checks that the host is still running and listening, that both joins are accepted and welcomed, that no machine logs a Blueprint runtime error or Accessed None, and that only a time-out of A's dropped connection is allowed as a network error on the host. It reports, for each accepted join, the seconds since the current match started, so a join just after a restart is not mistaken for a late join.

**Runs** (packaged build `D:\RIXE_Builds\dev-0e8dc77\Windows`, built from `main` `0e8dc77` in section 54; one PC, loopback, OnlineSubsystem Null, UE bundled Python 3):
- Run 1 (`--warmup 60`, tag `latejoin`): PASS. `host_alive=True host_listens=4 host_joins=4 welcomes_A=1 welcomes_B=3`, 0 script errors, 0 network errors. Joins at 9.1 s, 63.1 s, 4.1 s and 1.9 s into their match: the bots-only first match ended about 70 s after start, so A arrived 9 s into the second match; B arrived 63 s into a match (real late join), then followed two match restarts. The host closed A's connection 28 s after A joined, i.e. when A was killed: on Windows loopback the dead port is reported unreachable, so no time-out was needed.
- Run 2 (final script, `--warmup 30`, tag `latejoin2`): PASS. `host_alive=True host_listens=3 host_travels=2 host_joins=4 welcomes_A=2 welcomes_B=2`, 0 script errors, 0 network errors. A joined 39.3 s into a running match and B 25.5 s into one; each then followed a match restart (rejoined 1.5 s and 1.2 s after the new listen).
- Logs stay in `D:\RIXE_Builds\dev-0e8dc77\Windows\fps\Saved\Logs\latejoin*_*.log` (not committed).

**Not verified / limits:**
- One PC, loopback only: no separate machines, Internet, latency, packet loss or NAT; no EOS (direct IP join only).
- The build is `0e8dc77`, older than current `main` (`fe720cb`): doors (section 57) and the EOS P2P switch (section 58, off by default) are not in it. A fresh packaged build of `main` was not made in this session (the editor and two other sessions were using the PC).
- The check is log-based: it does not verify what a late joiner sees (scores, other players' weapons, door and range-target state; the section 41 limit on range targets still stands) nor input or gameplay of the clients, which stay idle.
- A real time-out of a dropped client (cable pulled on another machine) was not produced; on loopback the host closes the connection at once.

**Next verifiable action:** run the script on a packaged build of current `main`, then the owner's two-machine test.

## 60. Spec 21 — customisable crosshair, C++ part (2 December 2026)

**Scope:** spec section 21 (crosshair fully customisable): round and cross shapes, size, thickness, gap, arm length, circle diameter, colour, opacity, centre dot, outline, contrast halo, static or dynamic behaviour, reset, presets and profile slots, saved locally. Purely visual (section 21 "Équité"): it reads only the local pawn's own velocity, falling state and `RixeAdsAlpha`. Branch `claude/new-interfaces`, code commit `e35cd40`. Implementation notes: `UNREAL.md`, "Customisable crosshair".

**Build and compile (this worktree, editor closed):**
- `Build.bat fpsEditor Win64 Development -NoHotReloadFromIDE`: `Result: Succeeded`, 0 warnings, 0 errors (338 s).
- `UnrealEditor-Cmd -run=CompileAllBlueprints -unattended -nullrhi -nop4`: `Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load.`

**Not verified / limits:**
- **Not run in game:** the crosshair drawing, the dynamic spread, the ADS fade, the `/xhair` command, saving and the return after `servertravel` were not checked on screen (the windowed game run was stopped before the map loaded). No packaged build.
- Settings are changed only with the `/xhair` chat command; the settings-menu tab with a live preview (spec 21) needs editor work in `WBP_RixeMenu` and is not done. The range test only means using the crosshair on the range map.
- No reaction to firing, no per-weapon settings, no cross-platform sync (no account system), no gamepad/touch UI.

**Next verifiable action:** in game (PIE or packaged), check the default crosshair, `/xhair forme rond`, `/xhair couleur jaune`, `/xhair preset precis`, `/xhair profil save 1` then reload, ADS fade and a match restart; then add the menu tab with a live preview.

## 61. Phase 2 item 5 — packaged regression of `main` `d8fc02b` (2 December 2026)

**Scope:** "Next verifiable action" of section 59: run the late-join test, and the listen/travel regression, on a packaged build of current `main`. No code change. Phase 2 stays **Non vérifiée**.

**Build:** `RunUAT BuildCookRun` Development Win64 from a clean worktree at `main` `d8fc02b` (includes interactive doors, section 57, and the EOS P2P switch, section 58, off by default) to `D:\RIXE_Builds\dev-d8fc02b\Windows` (local, not distributed): `BUILD SUCCESSFUL` in 17 min 53 s, cook 752 packages, 0 errors, 0 warnings. The worktree has no `Content/FabPrivate`; no committed asset references it. Two first attempts stopped at once with UBT `ConflictingInstance` (another session was compiling) and were retried, not a project error.

**Runs** (one PC, loopback, OnlineSubsystem Null, UE bundled Python 3):
- `Tools/packaged_listen_restart_test.py --travels 2 --tag p59`: `travels=2 host_listens=3 client_welcomes=3 bad_lines=0`, PASSED.
- `Tools/packaged_late_join_test.py --tag latejoin3`: `host_alive=True host_listens=3 host_travels=2 host_joins=3 welcomes_A=1 welcomes_B=2`, 0 script errors, 0 network errors, PASSED. Client A joined 41.7 s into a running match and was killed; client B joined 16.0 s into a running match, then followed a match restart (rejoined 1.6 s after the new listen).
- Logs in `D:\RIXE_Builds\dev-d8fc02b\Windows\fps\Saved\Logs` (`p59_*`, `latejoin3_*`), not committed.

**Not verified / limits:** same as section 59 (one PC, loopback, no EOS, idle clients, log-based checks). The build predates the crosshair change of section 60 (`main` `1a71d8a`). Doors are in the build but were not used by these idle clients.

**Next verifiable action:** the owner's two-machine test (LAN, then Internet), with both scripts' scenarios played by hand.

## 62. Phase 2 item 5 — network measurement, emulated bad network, hard drop, reconnect, host leaving (3 December 2026)

**Scope:** spec 012 Phase 2 item 5 ("mesurer latence, gigue, pertes, déconnexions et reconnexions") and spec 15 ("Départ/reconnexion testés"). Branch `claude/phase-2-network-testing-41ad98`, code commit `1e1ebc1` (base `main` `c57b139`). Phase 2 stays **Non vérifiée**.

**Change:**
- New `URixeNetStatsSubsystem` (game instance subsystem): CVar `rixe.net.LogStats` (default 0 = off; N = every N s) logs one `LogRixeNet: NetStats` line per connection with the engine's own measurements (`UNetConnection` RTT `AvgLag`, average jitter, in/out loss, lost and total packets, bytes/s). Read-only, no address logged.
- New `Tools/net_conditions_test.py` (packaged Development build, headless `-nullrhi -nosound`): client A with engine packet simulation (`-PktEmulationProfile=Bad`, +100..200 ms and 5 % loss each way), client B without; A is then frozen (process suspended: no packet and no socket close, like a pulled cable) right after a match start; the host must time it out; A is resumed and must report the loss without crashing; a fresh client A2 (same PC, same emulation) reconnects; then the host is killed and both clients must report it and stay alive. Host local, or remote (`--host-addr`, `--host-log`).
- New `Tools/net_vm_start.ps1` / `Tools/net_vm_host.ps1`: headless listen host inside a Windows Sandbox VM (Hyper-V, this PC's own Windows image, no ISO), stopped by a flag file. **Not run yet** (see below).
- Windows Sandbox (`Containers-DisposableClientVM`) enabled on this PC with the owner's admin consent (UAC accepted, 3 Dec 2026 00:17); `RestartNeeded=True`.

**Build and checks (this worktree, no editor open):**
- `Build.bat fpsEditor Win64 Development -NoHotReloadFromIDE`: `Result: Succeeded`, 0 warnings.
- `UnrealEditor-Cmd -run=CompileAllBlueprints -unattended -nullrhi -nop4`: `Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load.`
- `RunUAT BuildCookRun` Development Win64 to `D:\RIXE_Builds\dev-netstats` (local, not distributed): `BUILD SUCCESSFUL`.

**Runs (one PC, loopback, OnlineSubsystem Null, UE bundled Python 3; logs `D:\RIXE_Builds\dev-netstats\Windows\fps\Saved\Logs\netcond*`, not committed):**
- Run 1 (`netcond1`): FAILED on the time-out check, and the run showed why: matches against bots last about 60 s and the match restart closed the frozen client's connection (`ControlChannelClose`) before the engine's 60 s `ConnectionTimeout` could fire. So on a listen host a dropped player is currently removed at the next match restart or after 60 s, whichever comes first. The script was changed to freeze A right after a match start and to give the test host a 30 s time-out (`-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:ConnectionTimeout=30`, test only, game config unchanged).
- Run 2 (`netcond2`): PASSED.

| Client | Emulation | RTT median (min–max) ms | Jitter median ms | Loss in / out % |
|---|---|---|---|---|
| A | Bad | 363 (336–442) | 17.7 | 2.94 / 5.44 |
| B | none | 25 (0–34) | 3.4 | 0 / 0 |
| A2 (reconnect) | Bad | 370 (348–403) | 16.6 | 4.42 / 4.94 |

- Frozen A: host logged `Connection TIMED OUT` after 30.0 s (`Elapsed: 30.00`) and kept running; A, once resumed, logged `ConnectionLost` ("Your connection to the host has been lost.") and stayed alive. A2 was welcomed (reconnect) and followed a match restart under emulation.
- Host killed: B and A2 reported `ConnectionTimeout` after 60.0 s and stayed alive; 0 Blueprint runtime error, Accessed None, fatal error or crash on the 4 logs.

**Not verified / limits:**
- One PC, loopback: engine packet simulation is not a real network path; no NAT, firewall, Wi-Fi, separate machine or Internet; no EOS. The VM run (separate machine with its own network stack) is the next step, after the reboot the Sandbox feature needs.
- When the host disappears, players wait **60 s** before being told (no clean shutdown message on a crash or pulled cable). Spec 61 asks for clear messages; whether to shorten this is an owner decision (not changed).
- Clients were idle (no input, no gameplay under lag), checks are log based; what a client shows after the loss (menu, message) was not checked on screen.
- The build includes the crosshair change of section 60 (base `c57b139`).

**Next verifiable action:** reboot, then `Tools/net_vm_start.ps1` + `net_conditions_test.py --host-addr <VM IP>` with the host in the VM.

## 63. Phase 2 item 5 — network conditions test with the host in a separate VM (3 December 2026)

**Scope:** spec 012 Phase 2 item 5 and spec 15, follow-up of section 62. Branch `claude/phase2-vm-network-test` from `main` `6ad311f`. Game code unchanged: the build tested is the section 62 packaged Development build `D:\RIXE_Builds\dev-netstats` (code `1e1ebc1`, local, not distributed). Phase 2 stays **Non vérifiée**.

**Environment:** this PC (Windows 10 Enterprise 19045) after the reboot; Windows Sandbox (`WindowsSandbox.exe` present) running the listen host headless (`-nullrhi -nosound`, 4 GB, no vGPU, Hyper-V NAT `172.30.x.x`, own network stack and firewall). Clients A, B, A2 on the PC. OnlineSubsystem Null, no EOS. UE bundled Python 3.

**Tooling fixes (Tools only):**
- `net_vm_start.ps1`: new `-HostArgs` (extra host arguments, passed through `Saved\Logs\vm_host_args.txt` because `powershell -File` reads a value starting with `-` as a parameter name: first attempt failed with `Missing an argument for parameter 'ExtraArgs'`); the logon command now traces into `Saved\Logs\vm_logon.txt` (the sandbox window is not visible to scripts).
- `net_vm_host.ps1`: reads `vm_host_args.txt`; logs the extra arguments.
- `net_conditions_test.py`: waits 90 s (was 60 s) for a resumed client to report the loss (clients keep the engine's 60 s time-out; only the host gets 30 s); relaunches client B once if the host's match restart dropped it while it was still loading (see run 1).

**Runs** (host time-out 30 s via `-HostArgs "-ini:Engine:[/Script/OnlineSubsystemUtils.IpNetDriver]:ConnectionTimeout=30"`; logs in `D:\RIXE_Builds\dev-netstats\Windows\fps\Saved\Logs\vm1_run1` and `vm1_run2`, not committed):
- Run 1 (VM `172.30.67.143`): FAILED, two causes. (a) The first handshake reached the VM host only ~49 s after the clients started (host listening at 00:10:12, first `NotifyAcceptingConnection` at 00:11:11; cause not identified). (b) Client B was still loading when the host restarted the match (`ProcessServerTravel` 00:11:13): the host closed its pending connection, B logged `Host closed the connection.` and went to `?closed` (standalone), with no rejoin. **Observed game behaviour:** a player who joins during a match restart is dropped and is not brought back. Also the resumed client A reported its loss after its own 60 s time-out, just past the script's 60 s window.
- Run 2 (fresh VM `172.30.75.80`): **PASSED**. Clients welcomed ~8–9 s after start; B was not dropped (`B_relaunched=0`).

| Client | Emulation | RTT median (min–max) ms | Jitter median ms | Loss in / out % |
|---|---|---|---|---|
| A | Bad | 392 (361–3158) | 19.0 | 3.7 / 0.0 |
| B | none | 33 (0–4991) | 8.0 | 0 / 0 |
| A2 (reconnect) | Bad | 378 (360–414) | 17.9 | 4.37 / 5.35 |

- Frozen A: VM host logged `Connection TIMED OUT` after 30.0 s and kept running; A, resumed, logged `ConnectionTimeout` after its own 60 s and stayed alive. A2 reconnected (welcomed twice, across a match restart).
- Host stopped inside the VM: B reported `ConnectionTimeout` after 64 s and A2 after ~60 s; both stayed alive. 0 Blueprint runtime error / Accessed None / fatal error on the 4 logs.
- RTT maxima of 3–5 s are single samples taken during match-restart map loads.

**Not run / not verified:**
- Reverse run (host on the PC, clients in the VM): not run; it needs an inbound UDP 7777 firewall rule on the PC (system security setting) and a client-side VM script. Not done in this automated session.
- Same physical PC (Hyper-V virtual switch): not a real LAN, Wi-Fi, NAT traversal or Internet path; no EOS. Clients idle, checks log based.
- The 49 s first-handshake delay of run 1 was not reproduced in run 2 and is not explained.

**Next verifiable action:** decide (owner) whether a player dropped by a match restart should rejoin automatically; reverse run and a real second PC / EOS P2P test (spec Phase 3).

## 64. Phase 2 item 6 — performance re-measure at 2, 10 and 20 pawns on the current build (3 December 2026)

**Scope:** spec section 8 (measure at 2, 10 and 20 players/bots, not in PIE only) and spec 30; owner priority 3. Same tool, PC and settings as sections 53–54 (`Tools/perf_baseline.py --teams 1 5 10 --seconds 128`, i5-4670K, GTX 1070, 16 GB, 1920×1080, default preset, idle local player, bots only, listen host, no client). Build: packaged Development `D:\RIXE_Builds\dev-netstats` (code `1e1ebc1`, base `c57b139`, includes sections 55–62; local, not distributed). Not a Shipping, dedicated-server or Internet measurement. Phase 2 stays **Non vérifiée**.

| Pawns (moving, median) | Avg FPS | 1 % low | Frame p50 / p95 / p99 (ms) | Frames > 50 ms | Game thread avg / p95 (ms) | GPU avg / p95 (ms) | Physical / virtual max (MB) |
|---|---|---|---|---|---|---|---|
| 2 | 63.1 | 55.1 | 15.8 / 17.2 / 17.6 | 0 | 3.5 / 4.4 | 15.2 / 16.5 | 1287 / 3798 |
| 10 | 54.7 | 39.0 | 18.2 / 19.3 / 20.0 | 2 | 9.3 / 14.0 | 17.6 / 18.3 | 1358 / 3896 |
| 20 | 53.7 | 33.8 | 18.6 / 20.0 / 20.9 | 3 | 12.0 / 15.3 | 17.9 / 19.1 | 1363 / 3868 |

- About 165 s captured per run after the 45 s warm-up, match restarts included; CSV files `Profile(20261203_012546|012929|013312).csv` in the build's `Saved\Profiling\CSV` (not committed).
- Within run-to-run noise of sections 53–54 (20 pawns: 53.8 / 53.6 → 53.7 FPS, game thread 11.9 / 11.8 → 12.0 ms). The later features (slide, mantle, dash, doors code, crosshair, net stats off by default) show no measurable cost here. The provisional frame-time, game-thread and GPU budgets of section 53 stay **over** at 20 pawns; GPU is still the limit.
- Not verified: other hardware, Shipping, players instead of bots, a remote client, doors placed in the level (none yet in `Lvl_ArenaShooter` in this build).

## 65. Phase 3 — test-only commands to run the EOS P2P private-code join headless (3 December 2026)

**Scope:** owner priority 4 (EOS P2P test with the VM, `rixe.net.EOSP2P=1`, then `RelayControl=ForceRelays`); owner approval in chat (3 Dec 2026) to add console commands so the test runs without anyone typing `/code` / `/join`. Branch `claude/phase3-eos-console-cmds` from `main` `8c1adca`, code commit `dc2e115`. Test tooling only; the private-code flow of sections 46, 47, 52 and 58 is unchanged.

**Change:**
- New `Source/fps/Private/RixeTestCommands.cpp`, compiled out of Shipping (`#if !UE_BUILD_SHIPPING`): `rixe.test.host [minutes]` waits for the EOS login to finish, reopens the current map with `?listen` (so the host listens through EOS P2P when the switch is on), creates a code with `URixePrivateCodeSubsystem::CreateCode` and writes it to `Saved/Logs/rixe_code.txt` (the code is not logged); `rixe.test.join CODE|file` waits for the login and calls `JoinWithCode`. Both give up after 180 s.
- `Tools/net_vm_start.ps1` `-HostCmdLine` / `net_vm_host.ps1`: replace the VM host's whole command line (the EOS host must not listen before the login).
- New `Tools/net_eos_p2p_test.py`: waits for the VM host's code, starts a PC client with `rixe.test.join file` (the build folder is shared with the VM), checks P2P on both sides, `Create code: host transport EOS P2P`, `Welcomed by server`, then stops the host and checks the client survives.

**Build and checks (this PC, editor closed):**
- `Build.bat fpsEditor Win64 Development -NoHotReloadFromIDE`: `Result: Succeeded`.
- `UnrealEditor-Cmd -run=CompileAllBlueprints -unattended -nullrhi -nop4`: `Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load.`
- `RunUAT BuildCookRun` Development Win64 to `D:\RIXE_Builds\dev-dc2e115` (local, not distributed): `Success - 0 error(s), 0 warning(s)`, `BUILD SUCCESSFUL`.
- Dry run without EOS settings (packaged, one PC): `rixe.test.host 30` logged `Anonymous login skipped`, then `rixe.test.host: login failed, P2P off, opening ...?listen` and stopped as designed (no listen, no code). 0 fatal error.
- Direct path regression, `Tools/net_conditions_test.py --tag reg` on `dev-dc2e115` (one PC, loopback): **PASSED** (A Bad 363 ms / 4.4 % loss, host timed out frozen A at 30.8 s, A2 reconnected, B noticed host stop at 60.8 s, 0 script errors).

**Not run / blocked:** the EOS P2P join itself. This session may not read `Config/UserEngine.ini` (EOS settings), so the owner must append them, plus `[ConsoleVariables] rixe.net.EOSP2P=1`, to `D:\RIXE_Builds\dev-dc2e115\Windows\fps\Saved\Config\Windows\Engine.ini` (outside the repository). Whether the VM gets its own EOS device id (it should: fresh Windows user) is not verified.

**Next verifiable action (after the owner's config step):**
- `powershell -Command "& '.\Tools\net_vm_start.ps1' -Build D:\RIXE_Builds\dev-dc2e115\Windows -HostCmdLine '<python Tools/net_eos_p2p_test.py --print-host-cmd>'"`, then `python Tools/net_eos_p2p_test.py --build D:\RIXE_Builds\dev-dc2e115\Windows --tag eos1`; repeat with `[SocketSubsystemEOS] RelayControl=ForceRelays`.

## 66. Phase 3 — first EOS P2P VM attempt: EOS settings not loaded (3 December 2026)

**Executed:** owner asked (chat, 3 Dec 2026) that the session copy the EOS settings itself. `Config/UserEngine.ini` was appended once to `D:\RIXE_Builds\dev-dc2e115\Windows\fps\Saved\Config\Windows\Engine.ini` (backup `Engine.ini.bak`), plus `[ConsoleVariables] rixe.net.EOSP2P=1`. VM host started with `net_vm_start.ps1 -HostCmdLine` (`rixe.test.host 30`), then `net_eos_p2p_test.py --tag eos1`.

**Result: FAILED before any P2P step.** VM host log: `UEOSSettings::GetSelectedArtifactSettings ArtifactName=[RixeDev] ... no settings found`, `EOS API failed to initialize`, fallback to OnlineSubsystem NULL; `rixe.test.host: login failed, P2P off` and no code (the command behaved as designed). Afterwards the build's `Engine.ini` held only the game's own 111-byte diff (`CachedClientID`): the game rewrote the file and the appended sections were gone (cause not established: the session could not inspect `UserEngine.ini`'s encoding; a UTF-16 file appended as bytes would explain both). No credential is left in the build folder. VM closed.

**Blocked:** further access to `Config/UserEngine.ini` is refused by this session's permissions; not bypassed.

**Next verifiable action (owner, one command, then rerun):**
`Get-Content 'D:\fps 5.8\Config\UserEngine.ini' | Add-Content -Encoding UTF8 'D:\RIXE_Builds\dev-dc2e115\Windows\fps\Saved\Config\Windows\Engine.ini'`
(`Get-Content` decodes UTF-16 and UTF-8; the file must contain `[ConsoleVariables] rixe.net.EOSP2P=1`), then section 65's VM command and `net_eos_p2p_test.py --tag eos1`.

## 67. Phase 3 — EOS P2P private-code join between two EOS identities (VM host + PC client): PASSED (3 December 2026)

**Scope:** owner priority 4 (EOS P2P with the VM, then `RelayControl=ForceRelays`), owner authorisation in chat (3 Dec 2026) to do it end to end. Build `D:\RIXE_Builds\dev-dc2e115` (code `dc2e115`, section 65; local, not distributed). Phase 3 stays **Non vérifiée**.

**Fixes found on the way (tooling only):**
1. `Tools/eos_local_config.py --build` wrote the EOS block to `<build>/fps/Saved/Config/Windows/Engine.ini`, which the packaged game rewrites at start-up (`CachedClientID`) without the sections it did not load: VM host log `GetSelectedArtifactSettings ArtifactName=[RixeDev] ... no settings found`, OnlineSubsystem NULL (attempts eos1, eos2; section 66). It now writes the loose `<build>/fps/Config/UserEngine.ini` (GameDirUser layer, User*.ini are never staged): read, never rewritten. A build with that file holds EOS client credentials and must never be distributed.
2. In a fresh Windows Sandbox the EOS SDK web sockets failed TLS (`LogWebSockets: SSL error: unable to get local issuer certificate`; `Connect Messaging: Failed to connect to Stomp`; lobby socket `ConnectionFailure`; `Create code: ... EOS_UnexpectedError`, attempt eos3) because the root store is almost empty. `net_vm_start.ps1` now exports this PC's trusted root certificates (public certificates) to `Saved/Logs/vm_roots.sst` and `net_vm_host.ps1` imports them in the disposable VM (`roots imported=56`).

**Runs** (`net_vm_start.ps1 -HostCmdLine` with `rixe.test.host 30`, then `net_eos_p2p_test.py`; same physical PC, VM behind Hyper-V NAT; logs in the build's `Saved/Logs`, `eos_run4/` and `eos5_*`, not committed):

| Run | Relay control | Host / client product user | Result | EOS P2P link |
|---|---|---|---|---|
| eos4 | SDK default (AllowRelays) | `000...6fe` (VM) / `000...7ce` (PC) | **PASSED** | `EOS_NCT_DirectConnection` |
| eos5 | `ForceRelays` | `000...644` (VM, new sandbox) / `000...7ce` (PC) | **PASSED** | `EOS_NCT_RelayedConnection` |

- Both runs: host `Anonymous login OK`, `EOS P2P transport on`, `Initialized as an EOSP2P listen server`, `Create code: host transport EOS P2P`, `published`; client `Join with code: Code accepte`, `LogEOSP2P: Connection established`, `Welcomed by server`; host stopped after 45 s, client reported the loss (eos5: `ConnectionLost` 22 s after the stop) and stayed alive; 0 Blueprint runtime error / Accessed None / fatal error.
- The VM gets its own EOS device id and product user id (a new one per sandbox), so it is a valid second EOS identity.

**Not verified / limits:**
- One physical PC and one Internet connection: the "direct" link went through Hyper-V NAT on the same host, not two home routers; strict NAT, Wi-Fi, mobile and a real second PC are not tested. Relays were exercised (`ForceRelays`), not measured (no RTT/loss logging in this test).
- Clients idle, log-based checks; match restart (server travel) over EOS P2P, reconnect and several clients are not covered by this script (eos4 shows a `Connection closed ... ClosedLocally` then `TimedOut` sequence around the host stop, not analysed).
- Voice and EOS anti-cheat untouched.

**Next verifiable action:** a real second PC on another network (section 58 procedure, now scriptable with `rixe.test.host` / `rixe.test.join`); add P2P server-travel and reconnect steps to `net_eos_p2p_test.py`.

## 68. Phase 3 — EOS P2P: rejoin after a match restart and reconnect of the same player (3 December 2026)

**Scope:** follow-up of section 67 (owner priority 4; owner authorisation in chat, 3 Dec 2026, to work end to end autonomously). Branch `claude/phase3-eos-p2p-restart-reconnect`; code commits `52bf443`, `a396d87`, `6c45652`, `bd403be`, final `3147a42`. Only active with `rixe.net.EOSP2P=1` (default 0). Phase 3 stays **Non vérifiée**.

**Findings** (VM host + PC client, `net_eos_p2p_test.py` extended with a match-restart rejoin and a reconnect of a new client process with the same code):
1. **Every match restart dropped every EOS P2P client** (eos6, before any fix): on the server travel the client reconnects to `EOS:<host>` at once; during its map load the host closes its old P2P socket "with all peers", which kills the fresh connection (client: `Unable to send data to closed connection`, then `ConnectionLost` ~6 s later, offline map). Matches against bots restart about every 60–70 s. The IP path is not affected (its handshake retries until the new listener is up).
2. **A player who rejoins at once after his game process ended was not let back in** (eos8): same EOS product user, so the same net address `EOS:<puid>`; the host's old game connection swallowed the new handshake (`LogHandshake: Rejecting handshake packet with invalid session id (0 vs 1)`) until the next match restart or the 60 s time-out, and the failed first join was not retried.
3. EOS does not always report a reconnection of that peer (eos9): it may time the old P2P link out after ~30 s while the host's stale game connection keeps failing to send.

**Change (`URixeOnlineSubsystem`, EOS P2P only):**
- Client: a failed *pending* connection to an EOS host is retried, 3 tries 3 s apart, when it reconnects to the host already played with (match restart) or when the host side closed the EOS link while connecting (`ConnectionLost`). Refusals, time-outs and drops during play are not retried. At most 3 retries until the next successful connection (a review of `bd403be` found the counter reset after 30 s, which would have retried forever against a dead host; fixed in `3147a42`). The retry URL brackets the host (`[EOS:<id>]`): `FURL::ToString` writes `EOS:<id>/Map`, which parses back as a protocol (`Invalid URL`, eos7).
- Host: listens for EOS P2P link events. Link closed by EOS (not by the host itself) → that peer's game connection is closed if already silent for 2 s. Peer reconnected (`EOS_CET_Reconnection`) → closed only if silent since 15 s before the event and still 8 s after it (EOS also reports a direct/relay switch as a reconnection, e.g. while a fresh client loads the map; `3147a42`). A live client keeps sending and is never touched; the engine time-out is unchanged.
- `fps.Build.cs`: `NetCore` dependency (`UNetConnection::Close`).

**Build and checks (this PC, editor closed):**
- Each code commit: `Build.bat fpsEditor Win64 Development` `Result: Succeeded`; `CompileAllBlueprints` `0 errors and 0 warnings and 0 blueprints that failed to load`.
- `RunUAT BuildCookRun` Development: `dev-52bf443` (full cook) and `dev-a396d87`, `dev-6c45652`, `dev-bd403be`, `dev-3147a42` (`-skipcook`, content unchanged): `BUILD SUCCESSFUL` (local, not distributed).
- Direct IP regression (`net_conditions_test.py`, no EOS settings): PASSED on `52bf443`, `a396d87`, `6c45652`, `bd403be` (`reg2`) and `3147a42`. One `bd403be` run (`reg`) FAILED: client A2 was welcomed at the instant the host started a match restart and was dropped (`Host closed the connection`), the known IP behaviour of section 63, with EOS not active; the rerun passed.

| Run | Code | Result | What it showed |
|---|---|---|---|
| eos6 | `dc2e115` (no fix), ForceRelays | FAILED | not re-welcomed after the match restart |
| eos7 | `52bf443` | FAILED | retry fired, URL invalid |
| eos8 | `a396d87` | FAILED (reconnect) | rejoin after restart OK (retry 1/3, welcomed 4 s after the failure); same-player reconnect blocked by the stale connection |
| eos9 | `6c45652` | PASSED | reconnect only after the next match restart wiped the stale connection (timing) |
| eos10 | `bd403be` | **PASSED** | rejoin after restart OK; host closed the stale connection (`EOS closed the P2P link`); reconnect in 76 s |
| eos11 | `bd403be` | **PASSED** | same; reconnect in 75.6 s |
| eos12 | `3147a42` | **PASSED** | rejoin after restart OK; stale connection closed; reconnect in 76.0 s (3 client retries) |
| eos13 | `3147a42` | **PASSED** | same; reconnect in 61.1 s (2 client retries) |

All EOS runs: 0 Blueprint runtime error / Accessed None / fatal error; client alive after the host stopped (from eos8 on).

**Limits / not verified:**
- Over EOS P2P, each match restart still costs the client ~10–15 s on the offline map (host map load, ~6 s until its socket gives up, 3 s retry), against ~2–5 s on IP. Seamless travel would remove the reconnect (gameplay change, not done; owner decision).
- Same EOS user reconnecting after a crash: automatic but ~60–76 s, mostly EOS P2P session time-outs (old link ~30 s on the host, the new process's first request ~45 s). Before: never automatic.
- One physical PC (Hyper-V NAT), idle clients, log-based checks; what players see during the retries is not checked on screen.
- The IP-path drop of a player joining during a match restart (section 63) is unchanged (owner decision pending).

**Next verifiable action:** owner decisions (seamless travel, IP auto-rejoin); real second PC on another network.

## 69. Phase 3 — 6v6 standard size for the current mode: 12 human seats (3 December 2026)

**Scope:** owner decision of 3 Dec 2026 (`DECISIONS_ONLINE_MODES_2026-12-03.md` section 2: standard mode sizes, 6v6 for the core modes, after research on Call of Duty, XDefiant and Apex). Applies to the current arena mode only. Score limit (20, owner decision of 24 Nov) and the bots' fill rule are unchanged. Phase 3 stays **Non vérifiée**.

**Change:**
- `Config/DefaultGame.ini` `[/Script/Engine.GameSession] MaxPlayers=12` (engine default 16): the engine refuses a 13th human with "Server full" (`AGameSession::ApproveLogin`). Bots do not log in and use no seat.
- Private codes: `URixePrivateCodeSubsystem::DefaultGuestSeats = 11` (host + 11 guests) replaces the former 8 for `/code` and `rixe.test.host`; the C++ default of `CreateCode` is 11. No Blueprint calls `CreateCode` (searched in `Content/`).
- New `Tools/net_capacity_test.py`: lowers the cap on the host only (`-ini:Game:[/Script/Engine.GameSession]:MaxPlayers=2`), checks the extra client is refused with "Server full" while the others stay, then runs 3 clients with the shipped config.

**Evidence (code `3514917`, rebased on `f65883a` as `3788ef0` with the same source and config):**
- `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`. Packaged `D:\RIXE_Builds\dev-3514917` (`-skipcook`, content unchanged): `BUILD SUCCESSFUL` (local, not distributed).
- `CompileAllBlueprints` (editor build of this code): `Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load`.
- `UnrealPak -Extract` of the packaged pak: `fps/Config/DefaultGame.ini` contains `MaxPlayers=12`.
- `net_capacity_test.py`: `[cap_low] cap=2 clients=2 welcomed=1 host_refusals=1`; client log `NMT_Failure Server full.`, host log `PreLogin failure: Server full.`; `[cap_cfg] cap=config clients=3 welcomed=3 host_refusals=0`; **PASSED**.

**Limits / not verified:**
- The refusal at exactly 13 players is not run (13 game processes on one PC); the mechanism is shown with a lowered cap and the shipped value is read from the pak.
- The refused player sees the engine's generic connection error, not a dedicated French message.
- Domination, search and destroy and the other modes of the table do not exist yet; their sizes apply when they are built.

## 70. Phase 3 item 1 — optional Epic account: sign-in, account link, presence, friends (3 December 2026)

**Scope:** owner decision of 3 Dec 2026 (`DECISIONS_ONLINE_MODES_2026-12-03.md` section 1: play with or without an Epic account, the player chooses; the choice covers the whole game). Spec 4, 12 (phase 3 item 1: identity, presence, friends). Phase 3 stays **Non vérifiée**.

**Change (code `93d0f28`, merged as PR #151; start-up fix `595f86a`):**
- New `URixeEpicAccountSubsystem` (C++ GameInstance subsystem). `/epic`: `EOS_Auth_Login` with the stored Epic token, then the Epic account portal (scopes basic profile, friends list, presence). The Epic ID token is then linked to the player's current EOS product user (`EOS_Connect_Login` with `EOS_ECT_EPIC_ID_TOKEN`, then `EOS_Connect_LinkAccount` on "user not found"), so the RIXE identity stays the same. `/epic off`: Epic logout, stored token deleted, anonymous from then on.
- Friends: `/amis` (Epic friends, online state, RIXE status, "/rejoindre" when joinable). Presence: "RIXE : au menu / en partie"; a host's private code is put in the Epic join info for Epic friends only when `/presence on` (default; `/presence off` stops it). `/rejoindre NAME` and the Epic overlay "join" use that code through the normal code path (expiry, version, seats and block checks unchanged).
- Start-up: when the player chose Epic earlier, silent sign-in with the stored token, then EOS Connect login with the Epic ID token; anonymous on any failure or after 20 s. The choice lives in `Saved/RixeEpic.txt` (`595f86a`: a `[RIXE.Epic]` section in `GameUserSettings.ini` was written but **not read back** at the next start of the packaged game; found by test epic4 below).
- Test-only console command `rixe.test.chat [delay] /cmd` (not in Shipping).
- **Epic Developer Portal (done by Claude in the owner's signed-in session, free):** an Epic Account Services application "FRAYSHIFT" with permissions Basic Profile, Online Presence and Friends, linked client `FRAYSHIFT-Client`. Brand settings are not configured (they need a verified web domain); the application stays in draft/sandbox mode, which is enough for organisation accounts and tests, and players see an "unverified brand" banner. An older empty application of 1 Dec 2026 also exists; not deleted.

**Evidence (packaged Development builds on this PC, local EOS settings via `Tools/eos_local_config.py`, not distributed):**
- Build: `Build.bat fpsEditor` `Result: Succeeded` (`93d0f28`, `595f86a`); packaged `dev-93d0f28`, `dev-595f86a`, `dev-1aad348` (main with PRs #151/#152): `BUILD SUCCESSFUL`.
- `CompileAllBlueprints` (editor build of `595f86a`): `Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load`.
- epic1/epic2 (`93d0f28`, before the portal setup): `/epic` opened the Epic device-code page in the browser; the game kept polling (`authorization_pending`) and stayed anonymous; the owner saw "client non valide" (no EAS application). `/amis` without Epic: clear message.
- epic3 (after the portal setup, the owner signed in on the Epic page): `Epic sign-in OK`, `Epic account link to the product user: EOS_Success`, presence `RIXE : au menu`, `Epic friends: 0`, message `Compte Epic connecte et lie a ton profil RIXE.`
- epic4 (`93d0f28`, restart): start-up stayed anonymous (the bug above); `/epic` then signed in silently with the stored token and reported `deja lie a ton profil RIXE`; product user unchanged (`000...7ce`).
- epic5/epic6 (`595f86a`): `/epic` wrote `use_epic_account=1`; at the next start `Start-up identity: Epic account chosen, signing in silently`, `EOS login with the Epic account`, `Anonymous login OK, product user 000...7ce (Epic account)` (same product user as anonymous); `/amis`: `Aucun ami Epic pour l'instant.`
- IP regression on main `1aad348` (`net_conditions_test.py`, no EOS settings): **PASSED**.

**Limits / not verified:**
- One Epic account only (the owner's), with 0 Epic friends: friends list content, a friend's presence, `/rejoindre` and the overlay join are **not tested**.
- The account portal falls back to the browser (no EOS overlay: the game is not started through the EOS bootstrapper).
- `/epic off` and the 20 s start-up fallback are not run yet.
- The EOS P2P path with an Epic identity is not run (anonymous P2P: SUIVI 67–68).

## 71. Phase 3 item 1 — invitations to a private match (EOS Custom Invites): VM host invites PC player, PASSED (3 December 2026)

**Scope:** spec 12 phase 3 item 1 (invitations), spec 4 and 27 (invitations, join a friend), spec 17 and 41 (anti-spam, no repeated invitations after a refusal, blocks respected). Builds on section 70. Phase 3 stays **Non vérifiée**.

**Change (code `3ce1935`):**
- New `URixeInviteSubsystem` (C++ GameInstance subsystem, EOS Custom Invites on the EOS product user, so the receiver needs no Epic account). Host: `/inviter NAME` (Epic friend, mapped to their RIXE product user with `EOS_Connect_QueryExternalAccountMappings`) sends the current private code. Player: the invitation appears in the chat box; `/accepter` joins through the normal code path; `/refuser` drops it and ignores that sender for 10 min. Invitations expire after 2 min. Blocked senders (`/block`) are dropped silently. Limits: one invitation per target per 60 s, 10 per minute. The payload from the other player is validated (well-formed code, name reduced to 24 safe characters).
- `URixePrivateCodeSubsystem::ShowLocalNote` (public): asynchronous results (invitations, the end of `/epic`) are shown in the chat box. Chat routing: `/inviter`, `/accepter`, `/refuser` before the Epic commands.
- Test-only commands `rixe.test.writepuid`, `rixe.test.invite`, `rixe.test.accept`; new `Tools/net_eos_invite_test.py`.
- `Tools/net_vm_host.ps1`: the disposable VM's firewall is switched off (`vm firewall=off` in the trace). With only the port rule, direct IP joins from the PC to the VM timed out on 3 Dec (a direct client without invitation failed too; ping worked); the PC's firewall is not touched.

**Evidence:**
- `Build.bat fpsEditor` `Result: Succeeded`; `CompileAllBlueprints` `0 errors and 0 warnings and 0 blueprints that failed to load`; packaged `dev-3ce1935` `BUILD SUCCESSFUL` (local, EOS settings via `eos_local_config.py`, not distributed).
- inv1 (VM firewall on): invitation sent (`EOS_Success`), received and accepted; the join then timed out on the direct IP path (the VM firewall issue above). FAILED, not caused by the invitation.
- inv2 (VM firewall off): `host_code=True host_invite_sent=True host_eos_send_ok=True client_listening=True client_received=True client_accepted=True client_welcomed=True no_script_errors=True` **PASSED**: sent 12:35:54, received 12:35:55, accepted, welcomed 12:35:58 (UTC).
- The client policy `FRAYSHIFT-GameClient` (GameClient preset) does not list Custom Invites, but EOS accepted the send; the policy was left unchanged.

**Limits / not verified:**
- `/inviter NAME` with a real Epic friend is not run (the owner's Epic account has no friends); the test used the product user id directly (`rixe.test.invite`).
- `/refuser`, the 10 min mute, block filtering, expiry and the rate limits are implemented but not run.
- One physical PC plus a Windows Sandbox VM (Hyper-V NAT), IP transport (EOS P2P off).

## 72. Phase 3 item 3 — private group: create, invite, follow the leader into a match, follow again after leaving: PASSED (3 December 2026)

**Scope:** spec 12 phase 3 item 3 (private path end to end: group creation, invitation, join, launching a match, return, group continuity). Builds on sections 70–71. Phase 3 stays **Non vérifiée**.

**Change (code `66c9c84`):**
- New `URixePartySubsystem` (C++ GameInstance subsystem) on an EOS lobby separate from the match (`rixe-party:1` bucket, join by id only, never listed, 6 players max = standard team size, host migration on). `/groupe` creates the group or shows it (members, leader, match in progress); `/groupe quitter` leaves it.
- In a group, `/inviter NAME` invites into the group (payload `rixe1p:<group id>:<name>`, validated on receipt); `/accepter` joins it; a group led by a blocked player is left at once.
- The leader's private code (while hosting) is published to the group (`RIXEMATCH` attribute, members only); members not in a match follow through the normal code path (expiry, version, seats, block checks unchanged). Members already in a match are not pulled out; a given code is followed once. The group lives with the game instance: it survives match restarts and returning to the menu.
- Test-only commands `rixe.test.invite party`, `rixe.test.rehost S [G]`; new `Tools/net_eos_party_test.py`.

**Evidence:**
- `Build.bat fpsEditor` `Result: Succeeded`; `CompileAllBlueprints` `0 errors and 0 warnings and 0 blueprints that failed to load`; packaged `dev-66c9c84` `BUILD SUCCESSFUL` (local EOS settings, not distributed).
- party1 (leader in a Windows Sandbox VM, player on the PC, both anonymous EOS identities, IP transport): **PASSED** — `leader_group_created leader_invite_sent leader_code_published_twice leader_rehosted client_group_joined client_followed_match1 client_followed_match2 client_alive no_script_errors` all True; `follows=2 welcomes=4`.
  Timeline (UTC): group created 13:22:13; invitation received 13:22:14 and accepted; group joined and match followed 13:22:15; welcomed 13:22:18; welcomed again after two match restarts (13:23:20, 13:24:24); the leader left at 13:24:40 (player dropped, "Host closed the connection"); the leader hosted again with a new code at 13:24:57; the player followed and was welcomed at 13:25:01 without a new invitation.

- party2 (same build and code, `rixe.net.EOSP2P=1` on both machines, `Create code: host transport EOS P2P`): **PASSED**, all checks True, `follows=2 welcomes=3`. The player joined over EOS P2P, rejoined after a match restart with the client retry of SUIVI 68 (`retry 1/3`), and followed the leader into the second match after the leader left and hosted again.

**Limits / not verified:**
- No group UI: chat commands and chat-box notes only. Member names are not listed (count only).
- Leader migration (the leader quits the game), the group full (7th player), a blocked leader and `/groupe quitter` are implemented but not run.
- One PC plus a VM on the same host (Hyper-V NAT); the player returns to the offline map when the leader stops hosting (there is no separate group lobby screen).

## 73. Phase 3 — clear connection error messages for players (3 December 2026)

**Scope:** spec 12 phase 3 pass criterion ("les erreurs sont comprehensibles"). Before, a refused or dropped player only had the engine's English technical error in the log and was put back on the offline map without explanation. Phase 3 stays **Non vérifiée**.

**Change (code `0ac7f5c`):** `URixePrivateCodeSubsystem` listens to `GEngine->OnNetworkFailure` for its own game instance's client drivers and, once the player is back on the offline map, shows one French note in the chat box: match full (12 players, 6v6), different game version, host not answering (connecting), connection impossible, host left ("Host closed the connection"), connection lost. Nothing is shown if the player is back in a match or connecting again (match restart, EOS P2P retry of SUIVI 68: 4 s delay, pending connection check), or after 2 min. `Tools/net_capacity_test.py` now also requires the "Partie complete" note on the refused client.

**Evidence:**
- `Build.bat fpsEditor` `Result: Succeeded`; `CompileAllBlueprints` `0 errors and 0 warnings and 0 blueprints that failed to load`; packaged `dev-0ac7f5c` `BUILD SUCCESSFUL`.
- `net_capacity_test.py --tag cap2`: **PASSED**; refused client log `Network error shown to the player: Partie complete : 12 joueurs maximum (6 contre 6).`
- IP regression `net_conditions_test.py --tag reg3`: **PASSED**; 2 match restarts on the host and no note during them; after the host was stopped, clients A2 and B logged `Network error shown to the player: Connexion a l'hote perdue.` (time-out, the host process was killed).

**Limits / not verified:** the notes are log-checked, not looked at on screen; the version-mismatch and "host left cleanly" texts are not run; the main menu (when no HUD exists) shows nothing.

## 74. Phase 4 item 1 — internal prototype: public lobby with automatic launch (/jouer): PASSED on PC + VM (3 December 2026)

**Scope:** owner go-ahead of 3 Dec 2026 to start phase 4 as an internal prototype (spec 12 phase 4 item 1; spec 26 "lobby public a lancement automatique"; spec 27: internal matchmaking prototypes may advance on the pilot map before phase 3 is validated). **Not** public matchmaking: no public activation, no region/latency rules, no backfill, no lobby screen. Phase 3 and phase 4 stay **Non vérifiées**.

**Change (code `f4a820e`):** new `URixeMatchmakingSubsystem` (C++ GameInstance subsystem).
- `/jouer` searches listed EOS lobbies of bucket `rixe-public:1:tdm6v6:<project version>` (playlist and build version: different versions never meet) in state `waiting` with free seats (blocked owners skipped), or creates one (12 seats = 6v6, host migration on). `/jouer` again shows players and the countdown; `/jouer quitter` leaves.
- Owner: countdown `rixe.mm.Countdown` (default 30 s) once `rixe.mm.MinPlayers` (default 2) humans are in; it stops if the lobby falls below the minimum; immediate launch at 12. Launch: state `launched` (no longer listed), the owner hosts the pilot map, creates a private code (host + 11 seats) and publishes it to the members only; members follow through the normal code path, then leave the lobby once in the match. The owner closes the lobby 90 s after the launch. Bots fill the free seats as in any match.
- Two lone lobbies created at the same time merge: every 6 s a lone owner searches again and moves to a waiting lobby with a smaller id.
- EOS P2P only (`rixe.net.EOSP2P=1`): otherwise `/jouer` is refused, so a stranger never receives the host's IP address.
- New `Tools/net_eos_public_lobby_test.py` (`--simultaneous` for the merge case).

**Evidence:** `Build.bat fpsEditor` `Result: Succeeded`; `CompileAllBlueprints` `0 errors and 0 warnings and 0 blueprints that failed to load`; packaged `dev-f4a820e` `BUILD SUCCESSFUL` (local EOS settings + `rixe.net.EOSP2P=1`, not distributed). Windows Sandbox VM + this PC, both anonymous EOS identities:
- mm1 (VM first): **PASSED** — VM `none found, creating one` 14:51:03, PC `joined (2/12)` 14:51:13, VM `countdown 15 s (2 players)`, `launching` 14:51:28, `Create code: host transport EOS P2P`, code published 14:51:33, PC follows and is `Welcomed by server` 14:51:37, PC leaves the lobby.
- mm2 (PC created first because the VM booted late; default 30 s countdown on the PC): **PASSED** in the other direction — the PC hosted over EOS P2P and the VM joined it and was welcomed. The merge case was not exercised in this run.
- mm3 (`--simultaneous`): **PASSED** — both created a lobby (14:55:15 and 14:55:19); 6 s later the PC logged `another lone lobby exists, moving to it`, joined the VM's lobby (2/12) and closed its own; launch, code, PC welcomed.
- P2P off: `/jouer` answered `Le matchmaking public (prototype) demande le transport EOS P2P (rixe.net.EOSP2P=1).`
- IP regression on the same `dev-f4a820e` build with the local EOS settings switched off (`net_conditions_test.py --tag reg4`, two local processes, direct IP): **PASSED**; the settings file was put back afterwards.

**Limits / not verified:** only 2 players (one PC + one VM on the same host), no 3+ player lobby, no 12-player immediate launch, no owner leaving before the launch (host migration), no region/latency/NAT-type rules, no backfill of a launched match, no lobby UI (members do not see the countdown, only the owner's chat notes); the prototype must not be exposed publicly before the security, licence, stability and capacity checks of spec 27.

## 75. Team deathmatch standard: first team to 100, or the higher score after 10 minutes, draw on a tie (3 December 2026)

**Scope:** owner decision of 3 Dec 2026 (afternoon): score limit 100 instead of 20 ("plus 20 mais 100"), and "fais ce qui est pour toi le mieux" for the rest. Recorded in `DECISIONS_ONLINE_MODES_2026-12-03.md` section 3: 10-minute time limit (Call of Duty / Apex standard), higher score wins when the time runs out, equal scores are an official draw (spec 70 allows a declared draw, never a random winner; no overtime for now). Applies to the current arena mode only. Phase 3 stays **Non vérifiée**.

**Change:**
- `BP_RixeMatchRules.ScoreLimit` class default 20 → **100** (the placed arena instance has no override since `aeaf808` and logs 100 at run time).
- New C++ `ARixeGameState` (`Source/fps/Public/RixeMatchClock.h`), now the parent of `BP_RixeGameState` (its Blueprint variables are unchanged). On the server, 1 s after `BeginPlay`, it finds the map's rules actor (int `ScoreLimit` + function `RestartMatch`), applies the test overrides, publishes the replicated `MatchScoreLimit` and `MatchEndTime` (`MatchTimeLimit` 600 s) and logs `Match rules: first team to 100, time limit 600 s.`. A one-shot timer at the end time sets `WinningTeam` (1 red, 2 blue, **3 draw**), the rules' `bMatchOver`, logs `Match time up: red R, blue B, <result>.` and calls the rules' `RestartMatch` 6 s later. A score-limit victory before the end is unchanged (the timer then does nothing). All existing gates on `WinningTeam != 0` (scoring, respawn, actions, bot director) treat the draw as a finished match.
- `WBP_RixeHUD.RefreshHUD`: end banner from `URixeMatchLibrary::EndBannerText` (`VICTOIRE DE L'ÉQUIPE ROUGE/BLEUE`, new `ÉGALITÉ`) instead of a two-way select.
- New C++ overlay `URixeMatchClockWidget` (local player subsystem, same pattern as the crosshair): time left (orange in the last minute) and `OBJECTIF 100` at the top centre, under the score box; hidden once the match is over.
- Test-only CVars `rixe.match.ScoreLimit` / `rixe.match.TimeLimit` (compiled out of Shipping; not `ECVF_Cheat`, which the engine refuses from Engine.ini). The restart-based tools (`packaged_listen_restart_test.py`, `packaged_late_join_test.py`, `net_conditions_test.py`, `net_eos_p2p_test.py`) start their host with `-ini:Engine:[ConsoleVariables]:rixe.match.ScoreLimit=20` and now fail if the host does not log `first team to 20` (and, for late join, if no match restart happened). New `Tools/match_rules_test.py` (`--case standard`, `--case time --time-limit N`).
- Independent adversarial review (3 reviewers + verifiers): confirmed and fixed the `ECVF_Cheat` override defect (seen in the first packaged run: the override was refused with an ensure), the end-of-time poll (up to 0.25 s late, so a kill just after the end could count; now a one-shot timer), and the missing override checks in two tools; one claimed test race was refuted with measured timings.

**Evidence (this PC, code `f42e3bd`, packaged Development build `dev-f42e3bd`, no EOS settings, direct IP on loopback, bots on):**
- `Build.bat fpsEditor` `Result: Succeeded`; `CompileAllBlueprints` `Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load` (after the Blueprint edits and again after the fixes); packaged `dev-f42e3bd` `BUILD SUCCESSFUL` (iterative cook, 752 packages).
- `match_rules_test.py --case standard`: **PASSED**, host `Match rules: first team to 100, time limit 600 s.`, client welcomed.
- `--case time --time-limit 2`: **PASSED**, `Match time up: red 0, blue 0, draw.` 2.016 s after the clock started, `ProcessServerTravel` 6.0 s later, new clock, client welcomed again.
- `--time-limit 60`: **PASSED**, `red 16, blue 16, draw.` (a real tie with eliminations); `--time-limit 45`: **PASSED**, `red 13, blue 14, blue wins.` 45.02 s after the start; `--time-limit 75`: **PASSED**, `red 22, blue 26, blue wins.`; each followed by the restart and the client's re-welcome.
- Restart-based regressions with the short-match override (host logs `first team to 20`): `packaged_listen_restart_test.py --tag restart5` **PASSED** (travels 2, host listens 3, client welcomes 3, 0 bad line); `net_conditions_test.py --tag reg5` **PASSED**; `packaged_late_join_test.py --tag latejoin5` **PASSED** (3 host travels, 4 joins, 0 script/network error).
- Visual check (windowed client, 960×540): the clock `0:20` in orange and `OBJECTIF 1000` (test override) under the score box and team label; after a win on time the banner `VICTOIRE DE L'ÉQUIPE BLEUE` (12–14) with the clock hidden; after a 0–0 time-up the banner `ÉGALITÉ`.
- Full standard match, no override (`dev-f42e3bd`, standalone, bots only, `std_full.log`): `Match rules: first team to 100, time limit 600 s.` at 17:43:49.6; `VICTOIRE DE L'EQUIPE BLEUE` (score limit) at 17:48:04.7, so **4 min 15 s** to reach 100 with bots only; restart 6.0 s later and a new clock; the pending time-up timer did nothing (no `Match time up` line).
- First packaged run (`dev-89690bf`, before the fixes): the standard case passed, the overrides were refused by the engine (`ECVF_Cheat`), which led to the fix above.

**Limits / not verified:** one PC only (loopback, direct IP, bots); not run on two machines, on the Internet or through EOS P2P with the new clock (the two-PC test folder only checked `Anonymous login OK`, `EOS P2P transport on` and `Match rules: first team to 100, time limit 600 s.`); no real players; HUD layout checked at 960×540 and 1280×720 only; frame precision at the end of the time (a kill handled earlier in the same frame as the time-up still counts); no overtime (spec 70: draw only, overtime left for later); the 10-minute limit and the draw are RIXE choices under the owner's "fais ce qui est pour toi le mieux" and can be changed. Phase 3 stays **Non vérifiée**.

**Next verifiable action:** the owner's two-PC test with the prepared folder `D:\RIXE_Builds\RIXE_test_2PC_f42e3bd` (it holds the local EOS settings and `rixe.net.EOSP2P=1`: the owner's own PCs only, never distributed; `LISEZMOI_TEST_2PC.txt`: `/jouer` on both PCs, then a private code, then the second PC on a phone connection); then seamless travel for match restarts (owner left the choice to Claude, next session).

## 76. Match restart without disconnection (seamless travel) (3 December 2026)

**Scope:** follow-up announced in sections 68 and 75 (over EOS P2P each match restart cost the client ~10–15 s on the offline map; the owner left the choice to Claude and asked on 3 Dec 2026 to continue the project autonomously). Code commits `78fc3c1`, `d2528f9`; merged by the owner as pull request #161 (merge commit `eb624d4`, same tree as `d2528f9`; static CI green; `main` = `jeu-unreal` = `eb624d4`) before this record was written. Phase 2 and phase 3 stay **Non vérifiées**.

**Change:**
- `ARixeGameState` sets the game mode's `bUseSeamlessTravel` from `rixe.match.SeamlessRestart` (default 1, 0 = previous behaviour) when a match starts, and logs `Match restart: players stay connected (seamless travel).` No Blueprint or map change.
- `BP_ShooterGameMode` derives from `AGameModeBase`: every player still gets a new controller, player state and pawn. `ARixePlayerState::CopyProperties` keeps the verified EOS product user id and clears `bTeamAssigned` on the replaced controller.
- Test-only command `rixe.test.report [S]` (map, local pawn, team, widgets on screen; on the host every player's pawn and team). Restart-based tools now require clients to stay connected; `packaged_listen_restart_test.py --reconnect` checks the old behaviour.

**Defect found and fixed:** an independent adversarial review of `78fc3c1` claimed that the engine keeps a remote player's replaced controller alive while the new controller's team is chosen, so a player is balanced against their own past self. Reproduced on packaged `dev-78fc3c1` (`seam1`: after restart 1 host and client both `team0`), fixed in `d2528f9`. The review also found weak checks in the test tools (relaunch hiding a drop, teams checked after the last restart only, EOS and late-join runs passing without a live client), all strengthened.

**Evidence (this PC, UE 5.8, packaged Development `dev-d2528f9`, direct IP on loopback, bots on):**
- `Build.bat fpsEditor` `Result: Succeeded`; `CompileAllBlueprints` `Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load`; `RunUAT BuildCookRun` `BUILD SUCCESSFUL` (`-skipcook`, content unchanged since `f42e3bd`; local, not distributed).
- `packaged_listen_restart_test.py --tag seam2 --travels 3`: **PASSED**. 3 restarts, the host listened once, the client was welcomed once; seamless travel finished 3 times on both (client 4.42 s, 0.34 s, 0.38 s); same widgets before and after (HUD, bullet counter, crosshair, match clock, one each); host and client in different teams after every restart; 0 bad line.
- `--reconnect --travels 2` (`recon1`): **PASSED** (3 listens, 3 welcomes).
- `packaged_late_join_test.py --tag latejoin6`: **PASSED**; client A joined mid-match and was killed, client B joined and followed a restart with a single welcome; 0 script or network error.
- `net_conditions_test.py --tag reg6 --host-timeout 20 --freeze 45`: **PASSED**; clients A (engine profile `Bad`, median RTT 366 ms, ~5 % loss) and B followed a match restart without reconnecting; frozen A timed out after 20.8 s, reconnected, both reported the host leaving and stayed alive.
- `match_rules_test.py`: `--case standard` **PASSED** (100 / 600 s); `--case time --time-limit 45` **PASSED** (`red 15, blue 17, blue wins`, restart followed without reconnecting).
- EOS P2P, host in a Windows Sandbox VM, player on this PC, both anonymous EOS identities (local EOS settings added to the build for the run and removed afterwards): `net_eos_p2p_test.py --tag eos14` **PASSED** (`restart_followed`, `restart_without_reconnect`). The host restarted the match 3 times with the private code still valid; the client followed the first restart in 0.32 s on the same connection with a pawn and its HUD (before: ~10–15 s on the offline map, section 68). A new client process with the same code was welcomed after 61.8 s (unchanged EOS session time-out of section 68).

**Limits / not verified:** one physical PC (loopback and a VM on the same host); not run on two PCs, on the Internet or with real players; PIE does not use seamless travel (engine default) and was not run; a player joining during the transition itself was not tested; standalone (offline bots) restarts and the in-game **Héberger** button were not re-run on this build; with more than two humans, team balance after a restart was not measured; the end-of-restart screen of the client was checked from the widget report, not looked at.

**Next verifiable action:** server-side player names (audit L12 remainder); then the owner's two-PC test.

## 77. Player names decided by the host (audit L12 remainder) (3 December 2026)

**Scope:** remainder of audit L12 (section 32: the client `setname` itself was not validated). Owner request of 3 Dec 2026 to continue the project autonomously. Code commits `bf6bfe9`, `10fabfb`. Phase 2 and phase 3 stay **Non vérifiées**.

**Change:** `ARixePlayerState::SetPlayerName` (server only, so login names and `setname` both pass through it) keeps at most 20 characters, replaces spaces, non-printable characters, `:`, its full-width twin and the chat line marker with `_`, drops invisible and direction-changing characters, keeps surrogate pairs whole, makes names unique among the human players (`_2` suffix), and allows 5 changes per 60 s after the first name (refusals logged first and every 100th). Test-only command `rixe.test.rename N NAME`; new `Tools/net_name_test.py`.

**Evidence (this PC, UE 5.8, packaged Development `dev-10fabfb`, direct IP on loopback):**
- `RunUAT BuildCookRun` `BUILD SUCCESSFUL` (`-skipcook`, content unchanged since `f42e3bd`; local, not distributed). A first package of `bf6bfe9` failed to compile (a helper nested in another), fixed in `10fabfb`.
- `CompileAllBlueprints` `Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load`.
- `net_name_test.py --tag names2` (listen host, 3 clients): **PASSED**. Two clients asking for the same hostile name appear as `Ev_il_Long_name_abcd` and `Ev_il_Long_name_ab_2`; a client asking for 12 names kept `Rn4` and the host logged the refusal; 4 players, names always unique; no script error.
- `packaged_listen_restart_test.py --tag names_restart --travels 2`: **PASSED** (clients stay connected, teams balanced after each restart).

**Limits / not verified:** look-alike letters from other alphabets are not detected; the new name rules were not exercised over EOS P2P or on two PCs; non-BMP characters were not part of the packaged test; PIE was not run.

**Next verifiable action:** never leave a `/jouer` player stuck (failed join, launch or follow); then the owner's two-PC test.

## 78. Owner-approved local-first, service-free architecture and profile code status (6 December 2026)

**Scope:** owner approval in chat on 6 December 2026. The authoritative decision is `DECISIONS_ZERO_DATA_2026-12-06.md`. It supersedes the former EOS/Epic-account and central matchmaking direction for future builds. Phases 3–5 in spec section 12 are now local-first and player/community-hosted. This entry records only the code state visible in GitHub; it does not claim that the approved architecture is implemented.

**Code integrated on main:** commit `b5afb1d54a876936a38acea769e4bd38f58bba1f`, merged by PR #182 as `c78a35d0e8f7733fdfaa3c73a75b54872cc06ddf`.
- Added `Source/fps/Public/RixeLocalProfileSubsystem.h` and `Source/fps/Private/RixeLocalProfileSubsystem.cpp`.
- The subsystem generates a local GUID and saves it to `Saved/RixeLocal/Profile.txt`.
- It stores friend display names and IDs in `Saved/RixeLocal/Friends.txt`, supports local add/remove and friend-code parsing, exposes a text export/import code for the profile ID and friends, and has a reset method limited to the subsystem directory.
- It provides a helper for a temporary match alias.
- The merge commit's GitHub Actions run #606 (`Validate RIXE repository`) completed successfully. This is repository/static validation only.

**Not verified / not implemented:**
- No Unreal Engine 5.8 build, Blueprint compilation, packaged build or multi-PC/network test is recorded for PR #182.
- The complete player-facing UI and end-to-end friend workflow are not verified.
- The current export is plain text, not encrypted, and contains only the local ID and friend list.
- Persistent progression, full profile/progression export, restore conflict handling and a complete all-data reset are not implemented by this subsystem.
- The main source tree still contains legacy EOS authentication, friends, presence, P2P, reports and public-lobby code. These are no longer the approved target and must be removed/disabled through tested changes before a future public build.
- No dedicated-server package or community-server operator workflow is verified.

**Next verifiable actions:** complete and test the local friend UI/code flow; add persistent local progression and a versioned full-save format; implement encrypted export/import and an exhaustive reset; then test direct connections across separate PCs and networks and produce a dedicated-server target. Remove EOS only after replacement paths and network regressions are tested.

## 79. Local profile chat commands `/profil` (9 December 2026)

**Scope:** first player-facing entry point to `URixeLocalProfileSubsystem` (section 78; `DECISIONS_ZERO_DATA_2026-12-06.md`, next action "complete and test the local profile/friend-code workflow"). Chat commands only, no new widget. Phases 3–5 stay **Non vérifiées**.

**Change:** `URixeLocalProfileSubsystem::HandleChatCommand`, routed from `URixePrivateCodeSubsystem::HandleChatCommand` before the legacy EOS commands (`/amis` is still the Epic command, so the new namespace is `/profil`): `code` (own friend code, copied to this PC's clipboard only), `ajouter NOM~CODE`, `retirer NOM`, `liste`, `exporter` (plain-text code to the clipboard), `importer CODE`, `effacer confirmer` (reset needs the explicit word).

**Evidence:** `Build.bat fpsEditor Win64 Development` on this worktree: `Result: Succeeded`, no warning, the two changed `.cpp` files recompiled. `python Tools/split_spec.py check`: OK. `UnrealEditor-Cmd -run=CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load.

**Not run / not verified:** no PIE or in-game test of the commands; `Tools/validate_project.py` not run locally (Pillow missing in the engine Python), left to CI; the export is still plain text and has no progression; no two-PC or network test.

## 80. Automated test of the `/profil` commands (9 December 2026)

**Scope:** evidence for section 79 (local profile chat commands). Phases 3–5 stay **Non vérifiées**.

**Change:** `Source/fps/Private/RixeLocalProfileTests.cpp`, automation test `RIXE.LocalProfile.ChatCommands` (no network, no EOS, no rendering): unknown command not handled, help, add / duplicate id updates the name / name with a space / invalid code / own code refused, list, export then confirmed reset then import restores the id and friends, reset without `confirmer` changes nothing, invalid import changes nothing, remove by name, remove unknown.

**Evidence:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`. `UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.LocalProfile; Quit" -nullrhi -unattended`: `Test Completed. Result={Success}` (1 test). First attempt failed on a test mistake (subsystem created without a `UGameInstance` outer), fixed in the test, not in the product code.

**Not run / not verified:** `/profil code` and `/profil exporter` (they write to the real clipboard) are not exercised; no PIE or typed-in-chat test (the chat entry point itself is unchanged and only reached through `URixePrivateCodeSubsystem::HandleChatCommand`); persistence across restarts (`Load`) is not tested; no `CompileAllBlueprints` re-run (no Blueprint touched since section 79); no two-PC or network test. The test deletes `Saved/RixeLocal` of the checkout it runs in.

## 81. Passphrase-encrypted profile export/import (9 December 2026)

**Scope:** `DECISIONS_ZERO_DATA_2026-12-06.md` sections 2.7 and 7.4 (optional encrypted export/import, no cloud provider). Done **before** step 7.3 (versioned local progression save) because it does not depend on it: no progression system exists in the game yet, so the encrypted export carries only what `ExportCode()` carries today (own id and friends). Phases 3–5 stay **Non vérifiées**.

**Change:** `RixeSecureExport` (new): envelope `RIXE2:<base64>` = magic, format version 1, PBKDF2-HMAC-SHA256 iteration count (200000 by default, 1000–2000000 accepted), 16-byte salt, 16-byte CTR start block, AES-256-CTR ciphertext, HMAC-SHA256 tag (encrypt-then-MAC, constant-time compare). SHA-256, HMAC, PBKDF2 and the CTR loop are written here on top of the engine's AES block cipher; salt and CTR block come from `FGuid::NewGuid()` (operating-system random). `URixeLocalProfileSubsystem::ExportEncryptedCode` / `ImportEncryptedCode`; chat commands `/profil exporter-chiffre MOTDEPASSE` (copies the code to the clipboard) and `/profil importer-chiffre MOTDEPASSE CODE`. Passphrase of at least 8 characters, no space; no recovery if lost (the message says so).

**Evidence:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`, no warning. `UnrealEditor-Cmd ... -ExecCmds="Automation RunTests RIXE.LocalProfile; Quit" -nullrhi`: `RIXE.LocalProfile.ChatCommands` and `RIXE.LocalProfile.SecureExport` both `Result={Success}`. `SecureExport` checks the published vectors for SHA-256 (empty, "abc", 56-byte message), HMAC-SHA256 (RFC 4231 case 2), PBKDF2-HMAC-SHA256 (1, 2 and 4096 iterations) and AES-256-CTR (NIST SP 800-38A F.5.5), then round trip, wrong passphrase, modified code, truncated code, plain `RIXE1` text, garbage, too-short passphrase, and a profile export/wipe/import.

**Not run / not verified:** the clipboard commands themselves; the chat box typing path; no independent cryptographic review (home-made composition of standard primitives, vectors only: a review is advised before recommending third-party synced folders); the passphrase is typed in the chat box and may appear in the on-screen chat history of this PC (it is not sent to other players); the 200000-iteration cost on a slow PC is not measured; the plain-text `exporter` command is unchanged; no `CompileAllBlueprints` re-run (no Blueprint touched since section 79); no two-PC test.

## 82. Versioned local career save (9 December 2026)

**Scope:** `DECISIONS_ZERO_DATA_2026-12-06.md` section 7.3 and spec 18 "Progression locale" (atomic, versioned save, backup copy, damaged-file handling, version handling, included in the export). **Infrastructure only**: the game has no XP, level, challenge or statistics rules yet, so nothing increments a counter in gameplay. Which counters exist and when they grow needs an owner decision (spec 42 leaves the reward catalogue and challenges undefined). Phases 3–5 stay **Non vérifiées**.

**Change:** `FRixeCareerSave` (new, `RixeCareerSave.h/.cpp`): named counters (`[A-Za-z0-9_.-]`, 1–48 characters, at most 256, values 0..999999999999999999). File `Saved/RixeLocal/Career.txt` (`RIXE-CAREER 1`, one `c<TAB>name<TAB>value` line per counter, `SHA256` line over everything above). Write to a temporary file then replace; the previous valid file is kept as `Career.bak`. A damaged `Career.txt` is renamed `Career.corrupt-<UTC time>.txt` (never deleted or overwritten), then `Career.bak` is tried; a file of a newer version is never touched and the career becomes read-only. `URixeLocalProfileSubsystem`: `GetCounter`, `AddToCounter`, `GetCounterNames`; the export code now ends with `;#v1;#name=value...` (an older code without `#v1` leaves the counters alone; a code with it replaces them; invalid, duplicate or negative tokens are skipped; a friend part always contains `~` so a friend named like a career part is safe); `ResetAllData` also clears the career; `/profil stats`.

**Evidence:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded` (first attempt failed on a name clash `Header` with an engine header in the unity build, fixed by renaming). `Automation RunTests RIXE.LocalProfile` with `-nullrhi`: `CareerSave`, `ChatCommands`, `SecureExport` all `Result={Success}`. `CareerSave` covers: new career, add/clamp, invalid names, save/load, backup, truncated main recovered from backup with the damaged file kept, hand-edited main refused, both files damaged, newer version left untouched and read-only, table limit, strict value parsing, export/import with counters, old code without career, reset, `/profil stats`.

**Not run / not verified:** no migration path (version 1 is the only version, so the conversion hook is empty and untested); the checksum is not a protection against a player editing the file (spec 18); concurrent writers (two game instances on one profile) are not handled; `Profile.txt` and `Friends.txt` are still read without a checksum and a damaged `Profile.txt` still silently creates a new id (existing behaviour, not changed); nothing in the game feeds the counters; no PIE, no second PC; no `CompileAllBlueprints` re-run (no Blueprint touched since section 79).

## 83. Damaged `Profile.txt` / `Friends.txt` no longer overwritten silently (9 December 2026)

**Scope:** limit recorded in section 82 ("a damaged `Profile.txt` still silently creates a new id"); spec 18 (damaged-file handling, backup copy). Phases 3–5 stay **Non vérifiées**.

**Change:** `URixeLocalProfileSubsystem::Load` / `Save`. `Save` keeps the previous file as `Profile.bak` / `Friends.bak` only while that previous file is itself valid. `Load`: a `Profile.txt` that exists but holds no valid id is moved to `Profile.corrupt-<UTC time>.txt`, then `Profile.bak` is tried, and only if it is also unusable a new id is created (the damaged files stay in the folder). A `Friends.txt` with a damaged line keeps its valid lines and a copy is kept as `Friends.corrupt-<time>.txt`; if nothing valid is left in it, `Friends.bak` is used. `RixeLocalFiles::SetAsideDamaged` (shared with the career save). `ReloadFromDisk()` added (tests, future restore screen). File formats unchanged.

**Evidence:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`. `Automation RunTests RIXE.LocalProfile -nullrhi`: `DamagedFiles`, `CareerSave`, `ChatCommands`, `SecureExport` all `Result={Success}`. `DamagedFiles`: damaged id with valid backup restores the same id; both damaged gives a new id and keeps every damaged file and the friends; one damaged friends line; fully damaged `Friends.txt` restored from `Friends.bak`; a clean reload keeps no extra file; reset removes the damaged copies.

**Not run / not verified:** `ResetAllData` deletes the whole `Saved/RixeLocal` folder including the damaged copies and backups (intended, but the player is not warned in a UI); no checksum on `Profile.txt` / `Friends.txt` (an edited but well-formed id or friend line is accepted); two game instances on one profile not handled; no PIE, no second PC, no `CompileAllBlueprints` re-run (no Blueprint touched since section 79).

## 84. Player-chosen backup folder (9 December 2026)

**Scope:** `DECISIONS_ZERO_DATA_2026-12-06.md` sections 2.7 and 7.4 ("a player-selected backup folder", no cloud provider) and spec 18 (transfer through "un dossier personnel choisi par le joueur"; reset must say which external copies are not deleted). Phases 3–5 stay **Non vérifiées**.

**Change:** `URixeLocalProfileSubsystem::SetBackupFolder` / `GetBackupFolder` / `BackupToFolder` / `RestoreFromBackup`. The folder must be an existing absolute path outside `Saved/RixeLocal` (quotes and spaces accepted); it is remembered in `Saved/RixeLocal/BackupFolder.txt`. A backup is always the passphrase-encrypted export (`RIXE2:`, section 81: id, friends, career) written atomically to `RIXE-Backup-<UTC time>[-n].rixe` and read back for comparison; nothing is ever deleted in that folder. Restore takes a named file (relative to the folder or absolute) or the newest backup (UTC time in the name, then the `-n` suffix); a wrong passphrase, a damaged or missing file changes nothing; the replaced local files stay as `.bak` (section 83). Chat: `/profil dossier [CHEMIN|aucun]`, `/profil sauvegarder MOTDEPASSE`, `/profil restaurer MOTDEPASSE [FICHIER]`. Choosing the folder tells the player that a sync service sees file names, sizes and dates and may keep older versions; `/profil effacer` now says that backups in the external folder and codes copied elsewhere are not deleted, and forgets the folder setting.

**Evidence:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded` (first attempt failed on an unescaped `\` in a message, fixed). `Automation RunTests RIXE.LocalProfile -nullrhi`: `BackupFolder`, `CareerSave`, `ChatCommands`, `DamagedFiles`, `SecureExport` all `Result={Success}`. `BackupFolder` covers: no folder, relative / missing / inside-game-data folders refused, chat path with a space and quotes, setting kept after reload, short passphrase refused with no file written, encrypted content (no plain id), two backups, reset keeps external files and forgets the setting, wrong passphrase changes nothing, newest restored (id, two friends, xp 42), named older file restored (one friend, xp 40), damaged and missing files refused, `dossier aucun` keeps the files. `UnrealEditor-Cmd -run=CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load.

**Not run / not verified:** no folder picker UI (path typed in chat); the passphrase is typed in the chat box (same limit as section 81); no test on a real synced folder, a network drive, a read-only or full disk; no restore on a second physical PC (spec 18 forbids announcing multi-device sync before that); no PIE; no independent cryptographic review (section 81).

## 85. Full local "reset my data" (9 December 2026)

**Scope:** `DECISIONS_ZERO_DATA_2026-12-06.md` section 5 (a reset that deletes every player-data location managed by the game, enumerated and tested), spec 18 (reset, and which external copies are not deleted), `PRIVACY_RULES.md` rule 7. Phases 3–5 stay **Non vérifiées**.

**Change:** `URixeLocalProfileSubsystem::ResetAllGameData` and `GetManagedDataLocations`. Besides `Saved/RixeLocal` (identity, friends, career, backup-folder setting, `.bak` and damaged copies), it deletes `Saved/RixeSafety` (block list), `Saved/SaveGames/RixeReglages.sav` (sensitivity, FOV, volume, inversion of `BP_RixeGameInstance`), `Saved/SaveGames/RixeCrosshair.sav`, `Saved/RixeEpic.txt` (legacy Epic choice), the `GameUserSettings.ini` of this platform (graphics), `Saved/Crashes` and every file of `Saved/Logs` except the running log, which is locked: a flag in `Saved/RixeLocal` makes the next start delete it (it is then an old log). Live state goes back to defaults (graphics settings reset and saved as defaults, block list and crosshair re-read from the now missing files). Other files of those folders are not touched. `/profil effacer confirmer` now runs the full reset; its messages list what is erased and what is not (external backup folder, codes copied elsewhere, Windows or storage-provider copies) and ask for a restart. `URixeCrosshairSubsystem::ReloadSettings` and `URixeSafetySubsystem::ReloadFromDisk` added. `SetSavedRootForTests` keeps the tests away from the real logs and settings.

**Evidence:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`. `Automation RunTests RIXE.LocalProfile -nullrhi`: `BackupFolder`, `CareerSave`, `ChatCommands`, `DamagedFiles`, `FullReset`, `SecureExport` all `Result={Success}` (first run: `FullReset` failed because `GGameUserSettingsIni` is a config key, not a file path; fixed with `FConfigCacheIni::GetDestIniFilename`). `FullReset`: the live list has 7 locations, all under `Saved`, graphics file included; in a stand-in Saved folder every planted managed file is deleted (logs, crash folder included), an unrelated save slot and `Engine.ini` are kept, new id, no friends, no career, backup-folder setting forgotten, external backup kept. `UnrealEditor-Cmd -run=CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load.

**Not run / not verified:** the live branch (real Saved folder, graphics defaults, crosshair and block list reload) and the next-start log cleanup were not run (tests use a stand-in folder); no PIE and no packaged build test; `BP_RixeGameInstance` keeps the old sensitivity/FOV/volume in memory until restart and would save them again if the player changes a setting first (the message asks for a restart); legacy EOS data outside `Saved` is not covered: the EOS SDK cache (`%LOCALAPPDATA%` cache folder when configured) and any persistent Epic sign-in token kept by the EOS SDK (to go with the EOS removal, ZERO_DATA step 7); Windows backups and provider copies are out of reach (stated). `PRIVACY_RULES.md` still describes the former narrower `ResetAllData()` and needs an owner update.

## 86. Friends screen (10 December 2026)

**Scope:** spec 12 phase 3 item 2 (player interface to add and remove a friend from a voluntarily shared code, no third-party account or service) and item 4 (do not promise presence or automatic invitations); `DECISIONS_ZERO_DATA_2026-12-06.md` section 7.2. Phase 3 stays **Non vérifiée**.

**Change:** `SRixeFriendsPanel` (new, C++ Slate, no Blueprint or asset change), opened with the chat command `/profil menu` or `URixeLocalProfileSubsystem::OpenFriendsPanel`. It copies the player's friend code to this PC's clipboard (the code and the permanent id are never displayed), adds a friend from a pasted code (button or Enter), lists friend names with a remove button, shows the result of each action and states that there is no online status and no automatic invitation. It takes mouse and keyboard while open; Escape or the close button returns them to the game; the match keeps running behind it. `GetFriendEntries` added; `InputCore` module added.

**Evidence:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`. `Automation RunTests RIXE.LocalProfile -nullrhi`: `BackupFolder`, `CareerSave`, `ChatCommands`, `DamagedFiles`, `FriendsPanel`, `FullReset`, `SecureExport` all `Result={Success}`. `FriendsPanel` covers: empty list, add, invalid / empty / own code refused with a message that does not contain the own id, duplicate, remove, Escape. `UnrealEditor-Cmd -run=CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load. One `-game -windowed` 1280x720 run with a temporary command (not committed): `/profil menu` handled through `HandleChatCommand`, screenshot of the screen with two friends over the running match, mouse cursor shown; a simulated Escape key press through Slate closed it and hid the cursor (second screenshot).

**Not run / not verified:** typing `/profil menu` in the real chat box; real mouse clicks and pasting in the running game (buttons are covered only by calling their handlers in the test); no entry in the pause menu (a Blueprint change, not done); no controller navigation; no packaged build; no restart-persistence check; export, import, backup and reset are still chat commands only. Seen during the run, not changed here: the template AI state text ("Idling while Searching") is drawn on screen in the development build, over the panel.

## 87. Temporary connection code (10 December 2026)

**Scope:** spec 12 phase 3 item 3 (the host creates a temporary code, copies it and sends it by any channel; the friend pastes it into the game), with items 4 to 6; `DECISIONS_ZERO_DATA_2026-12-06.md` sections 2.9, 3.6 and 7.5; spec 79. Phase 3 stays **Non vérifiée**. Spec 79.1 (28 November, "Le code ne contient aucune donnée personnelle (adresse réseau, nom, identifiant de compte)") conflicts with the newer decision 2.9 (6 December, "a temporary connection code containing the endpoint and any required session secret"): the newer decision applies, so the code holds the host's address (encoded, **not** encrypted).

**Change** (extends `URixePrivateCodeSubsystem`; no Blueprint or asset change, no service, no account):
- Code `RIXE-` + 8 groups of 5 symbols: IPv4, port, expiry (60 min by default, 240 max), random 64-bit secret, game version tag, check sum (`RixeConnectCode`).
- Host: `/code`, `/code <minutes>`, `/code ip <public address>`, `/code off`, `/code show|copy`, or the new screen `/code menu` (`SRixeConnectPanel`). The code is copied to the clipboard. Local network address by default.
- Friend: pastes it in that screen, in the main menu join field or after `/join`; the last two open the screen, which says before joining that the host will see their IP address. The host part says the same before creating a code.
- The host checks the secret at login (`ARixeGameSession`, put in place of the engine's default session): revoked, replaced, expired or used-up (11 players) codes are refused with a French message; a player already let in can reconnect.
- Direct IP joining is unchanged. The legacy EOS code is now `/code eos` (the EOS invite and group prototypes need it).

**Evidence:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`. `Automation RunTests RIXE -nullrhi`: 11/11 `Result={Success}`, including `RIXE.ConnectCode.Format` (round trip, every one-symbol typo refused, truncated code, foreign symbol and bad address refused), `JoinChecks` (expired, other version, damaged), `HostAdmission` (wrong secret, expired, used up, revoked, reconnection) and `Screen`. `CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load. One PC, separate `-game -nullrhi` processes over 127.0.0.1 (`rixe.test.connecthost` / `rixe.test.connectjoin`, code passed through a file; only comments changed afterwards): client A joined with the code (host: 2 players); after the host revoked it, client B was refused (`PreLogin failure: RIXE_CODE_REVOKED`) and was shown the French refusal message. One `-game -windowed` 1280x720 run with a temporary command (not committed): screen opened by `/code menu` through `HandleChatCommand`, code created and copied to the Windows clipboard, pasted into the field with a simulated Ctrl+V and submitted with Enter ("C'est votre propre code"), Escape closed the screen and hid the cursor.

**Not tested between two machines:** two PCs, LAN, Internet, router port forwarding, Windows firewall, CGNAT.

**Not run / not verified:** real mouse clicks; typing `/code` in the real chat box; the main menu join field with a code (the Blueprint calls `LooksLikeCode` and `JoinWithCode`, not exercised); expiry, "code used up", "server full" and a match restart with a code in a running match (admission rules covered by unit tests only); packaged build; controller navigation.

**Limits:** IPv4 only. The game does not discover the public address (that needs an outside service): the host types it. Revoking stops new joins with the code, but someone who decoded the address can still use the direct IP path. The engine writes the address and the login secret to the local logs. No block list on code joins (no identity is sent).

**Found, not fixed (follow-up, phase 3 item 6):** at login the engine sends the platform nickname and unique id; on the Null platform both contain the PC name (host log: `Login request: ?Name=DESKTOP-...`), so the temporary alias the code path asks for is overridden. The direct IP path does the same. The in-match name seen afterwards was `JoueurNN`.

## 88. No PC name or Windows account id sent at login (11 December 2026)

**Scope:** the follow-up of entry 87, approved by the owner (spec 12 phase 3 item 6; `DECISIONS_ZERO_DATA_2026-12-06.md` sections 2.4 and 3.3). Phase 3 stays **Non vérifiée**.

**Cause:** on the Null online platform the engine's player id is `<PC name>-<Windows login id>` and the nickname is the same text. Both were sent at login and replicated to the match, and the nickname replaced the `?Name=` of the travel URL.

**Change:** new `URixeLocalPlayer` (`LocalPlayerClassName` in `DefaultEngine.ini`). On the Null platform the player id is random, new at each game launch and never saved, and no nickname is sent, so a `?Name=` of the travel URL (the connection code's temporary alias) is now kept. The EOS platform is unchanged. No asset change.

**Evidence:** `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`. `Automation RunTests RIXE -nullrhi`: 12/12 `Result={Success}`, including the new `RIXE.LoginIdentity`. `CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load. One PC, separate `-game -nullrhi` processes over 127.0.0.1: a host, a join with a connection code (host log: the temporary alias in `?Name=`, a random `userId`) and a direct IP join (`?Name=Player`, another random `userId`); 3 players. The PC name appears in none of the host's login lines or player reports.

**Not run / not verified:** two machines; EOS platform; packaged build; reconnection after a dropped connection.

**Limits:** a player who restarts the game gets a new id, so the host sees a new player (no score or team restored for them).

## 89. Friends survive a restart; connection code checked in a packaged build (11 December 2026)

**Scope:** spec 12 phase 3 pass criterion (the profile and friends list survive restarts; codes work in the tested paths) and the packaged-build gap of entries 87 and 88. Code `2684e9e`, no code change. Phase 3 stays **Non vérifiée**.

**Restart persistence:** three launches of the game from the editor build (`-game -nullrhi`). A friend was added with `/profil ajouter`; after a restart `/profil liste` showed it and `/profil retirer` removed it; after a second restart the list was empty. `Profile.txt` (the local id) was identical after each launch.

**Packaged build:** `RunUAT BuildCookRun -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive`: `BUILD SUCCESSFUL`, cook 0 errors / 0 warnings, 1.1 GB, `D:\RIXE_Builds\dev-2684e9e` (local only, not distributed). Three packaged processes on one PC over 127.0.0.1 (`-nullrhi`): a host, a join with a connection code and a direct IP join; 3 players for over 3 minutes. The host received random player ids and the PC name is in no login line or match report. This is the case that matters for entry 88: outside the editor the engine's own id is the permanent `<PC name>-<Windows login id>`. No Blueprint runtime error, `Accessed None` or fatal error.

**Match restart:** same packaged build, host with 60 s matches (`rixe.match.TimeLimit 60`). A player joined with the code, the match ended and restarted (the host loaded a new world), the player stayed connected, and a second player then joined with the same code (3 players). No refusal, no Blueprint runtime error.

**Not run / not verified:** two machines (LAN, Internet, firewall, port forwarding); the packaged build with a window and real input; reconnection after a dropped connection; Shipping configuration.

**Next verifiable action for phase 3:** host on one PC and join with the code from a second PC (same network first, then over the Internet with UDP port 7777 forwarded).

## 90. "Amis" and "Partie privée" buttons in the pause menu (11 December 2026)

**Scope:** spec 12 phase 3 items 2 and 3: the friends screen and the connection code screen can be opened without typing a chat command. The owner approved the two menu buttons on 11 December 2026. Phase 3 stays **Non vérifiée**.

**Change:** `URixeMenuButtonsSubsystem` (C++) adds an "Entre amis" row to the multiplayer section of `WBP_RixeMenu` when the menu is shown; no asset changed.

**Bug found and fixed:** both screens were added to the player layer, which Unreal draws under the menus. Opened over a menu they were invisible and out of reach of the mouse (this includes pasting a code in the menu's join field). They are now viewport content above the menus, and closing them gives cursor and keyboard back to the menu.

**Evidence** (editor build, Windows): `Build.bat fpsEditor` succeeded; 13/13 RIXE automation tests, including the new `RIXE.MenuButtons` (real menu asset: row position, both buttons bound, no duplicate row); CompileAllBlueprints 0 errors, 0 warnings. In a running game (`-game -RenderOffscreen`, temporary uncommitted command, screenshots): the menu opened with M, each button opened its screen above the menu, Escape closed it with the menu and cursor still there, and M then closed the menu; no Blueprint runtime error.

**Not run / not verified:** real mouse clicks (buttons and keys were triggered by code); packaged build; gamepad; two machines.

**Seen, not changed:** bot debug text ("Idling while Searching", "Roaming while Searching") is drawn over the menu and these screens in the editor build.

## 91. Bot debug text no longer drawn on screen (11 December 2026)

**Scope:** the defect noted in entry 90.

**Cause:** the template's bot StateTrees held engine "Debug Text" tasks (7 in `ST_Shooter`, 3 in `ST_Shooter_ShootAtTarget`). They draw on the local HUD in every non-Shipping build, including the packaged Development build of `2684e9e` (checked by screenshot).

**Change:** the 10 tasks are removed and both StateTrees recompiled. States, transitions and other tasks are unchanged (editor listing before and after); the removed tasks did not count for state completion. In the provenance manifest both assets move from `EPIC_EXAMPLE_VERIFIED_EXACT` to `EPIC_EXAMPLE_DERIVATIVE_MODIFIED`.

**Evidence:** on `194cca4` plus this change: `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`; `CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load; manifest check of `Tools/validate_project.py`: OK. Offscreen solo match, editor build `-game`, change applied on `2684e9e`: 5 screenshots with UI over about 100 s, no debug text, bots moving. Same capture method on the packaged build without the change: texts visible.

**Not run / not verified:** packaged build with the change; screenshot with a menu open; multiplayer (no network change).

**Seen, not changed:** no bot attacked during about 100 s, even next to an enemy (score 0-0), also on the packaged build without this change, where every visible bot still showed a "Searching" text. Cause not investigated.

## 92. Career statistics fed by the game (11 December 2026)

**Scope:** phase 5, spec 18 "Progression locale" (personal statistics saved on this PC). Section 82 built the career save but nothing incremented a counter. Owner request of 11 Dec 2026: feed it with parties, wins, kills and deaths. **Kills are not done**: the game records no killer (`BP_ShooterCharacter` keeps team scores and `RixeLastEnemyTime` only), so counting them needs a Blueprint change; it was not attempted (no editor session). Phases 3-5 stay **Non vérifiées**.

**Change:** `URixeCareerStatsSubsystem` (new, `RixeCareerStats.h/.cpp`, a game-instance subsystem) polls every 0.1 s on each machine with a local player (not on a dedicated server): the `ARixeGameState` `WinningTeam`, the local pawn's `Team Byte` and `Current HP` (float). Counters in the career save: `matches_played`, `wins`, `losses`, `draws`, `deaths`. A death is counted on the machine of the player who dies, once per pawn, only after the pawn was seen with health above 0 and only while the match runs. A match is counted once, when it ends while the player had a pawn during the running match (a player who arrives after the end, or leaves before it, counts nothing); the result uses the last known team of the player. The rules are a pure struct (`FRixeCareerStatsTracker`) so they are unit tested. No Blueprint, `Content/` or `Config/` file is touched.

**Evidence:** code on `f66ac3e` plus this change: `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`. `Automation RunTests RIXE.CareerStats+RIXE.LocalProfile` with `-nullrhi`: `CareerStats.Rules`, `CareerStats.PawnVariables` (loads `BP_ShooterCharacter`: `Current HP` is a `FloatProperty`, `Team Byte` a byte) and the 7 `LocalProfile` tests all `Result={Success}`.

**CompileAllBlueprints:** 0 errors, 0 warnings, 0 blueprints failed to load (no Blueprint changed).

**Not run / not verified:** the live subsystem in a running match (no PIE, no packaged build): that the 0.1 s poll sees the pawn at 0 health before the corpse goes, and that `WinningTeam` is readable on a client; a win/loss in a real match; the counters after a match restart; kills. A bot-attack fix from another session may change how often matches end.

**Next verifiable action:** play one short match (`rixe.match.TimeLimit 60`) and check `/profil stats`: `matches_played` and one of `wins`/`losses`/`draws` +1, `deaths` +1 per death.

## 93. Scoreboard: per-player eliminations and deaths, Tab overlay (11 December 2026)

**Scope:** spec 012/024 "score et fin de partie" and spec 019 E (end-of-match table, first step: eliminations and deaths only); credit rules from `DECISIONS_GAMEPLAY_2026-11-25.md` section 2. Owner request of 11 Dec 2026: progress on the game interfaces. Phases 2-5 stay **Non vérifiées**.

**Change:** `ARixePlayerState` gains replicated `RixeKills`, `RixeDeaths`, `RixeTeamKills` and `RixeTeam` (not copied on a match restart, so they start at 0). `URixeScoreTracker` (new world subsystem, server only, `RixeScoreboard.h/.cpp`) binds every pawn's `OnTakeAnyDamage` (fired after the Blueprint `Event AnyDamage` has lowered `Current HP`), resolves the attacker (instigating controller, else the projectile's instigator or owner), remembers the last enemy damager, and on the hit that takes `Current HP` to 0 applies the pure rule `FRixeKillCredit::Decide`: enemy kill; suicide/environment with enemy damage in the last 5 s credits that enemy; team kill gives the killer a team kill and the victim no K/D death; otherwise a plain death. It also copies each pawn's `Team Byte` to `RixeTeam` every 0.5 s. Team score and victory stay in the Blueprints. `URixeScoreboardWidget` (painted overlay added by `URixeScoreboardSubsystem`, like the match clock) shows both teams with score, players sorted by eliminations then deaths, ping (or BOT), the local row highlighted, while Tab is held and automatically once the match is over. Test-only CVars (non-Shipping): `rixe.scoreboard.Show 1`, `rixe.scoreboard.LogEvery N`. No Blueprint, `Content/` or `Config/` file touched.

**Evidence:** code on `7b21f72` plus this change, UE 5.8, Windows 10, one PC.
- `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`.
- `Automation RunTests RIXE.Scoreboard` (`-nullrhi`): `Credit`, `Sort`, `Replication` all `Result={Success}` (`Replication` also loads `BP_RixeGameState` (child of `ARixeGameState`, int `RedScore`/`BlueScore`) and checks that `BP_ShooterGameMode` spawns `ARixePlayerState`).
- `CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load.
- Loopback host + client (`UnrealEditor -game -nullrhi`, host `Lvl_RixeDepot?listen -port=17781`, client `127.0.0.1:17781`, both `rixe.scoreboard.LogEvery 15`, about 2.5 min): `Welcomed by server`; the host logs `[R Joueur66 K0 D0 local] [B Joueur91 K0 D0]` and the client `[R Joueur66 K0 D0] [B Joueur91 K0 D0 local]` with `red 0, blue 0`: teams, names, counters and team scores reach the client.

**Not run / not verified:** a counted death or kill in a live match (no death happened in the loopback run: the bots did not attack the idle players); the overlay drawn on screen (no rendering run, no screenshot); Tab while the pause menu is open; `Lvl_ArenaShooter`; separate machines; Shipping. Bots have no player state, so they are not listed and their kills are not credited. Deaths from a fall or out-of-world without damage are not counted.

**Next verifiable action:** play a short match on `Lvl_ArenaShooter`, kill a bot and get killed, hold Tab: own row K1 D1, and the client sees the same numbers.
## 94. New original map Lvl_RixeDepot, generated from a script (11 December 2026)

**Scope:** spec 3 "Cartes de lancement" (three maps at most for the alpha). Owner request of 11 Dec 2026: progress on a map. The repository had `Lvl_ArenaShooter` (pilot match map, modified Epic Example), `Lvl_RixeRange` (shooting range) and `Lvl_FirstPerson` (unused template map); this is the first original match map. It is not the default map and does not replace the pilot map. A recreation of an existing commercial map (asked for as "Nuketown") was declined; this map only shares the small, fast, close-range pace.

**Change:** `Tools/rixe_mapgen.py` (editor Python) builds `/Game/Rixe/Maps/Lvl_RixeDepot` from a text layout: 40 x 30 m freight depot, point-symmetric (red at -x, blue at +x); each spawn closed by a 3 m wall with three 4 m exits; two offset 6 m containers in the centre form an S passage that cuts every spawn-to-spawn sightline; per team a 1.5 m control booth with one ramp, rail and post, yard crates and a pillar, and a loading lane of pallets. 35 boxes (engine `Cube` only, `MI_Rixe_*` materials), 6 `PlayerStart` per team tagged `RED` / `BLUE`, `BP_RixeMatchRules`, `BP_RixeBotDirector`, movable sun/sky light/atmosphere/fog, `NavMeshBoundsVolume` + `RecastNavMesh` with dynamic runtime generation (navmesh built at load). Manifest entry added as `RIXE_CANDIDATE_UNVERIFIED` / `UNASSIGNED_PENDING_VERIFICATION` / `BLOCKED_PENDING_VERIFICATION`: the proposed classification (original, CC BY-NC 4.0 like `Lvl_RixeRange`) needs the owner's decision.

**Evidence:** UE 5.8, Windows 10, one PC, code `7b21f72` + the scoreboard branch (SUIVI 93).
- Generation: `UnrealEditor fps.uproject -ExecCmds="py <scratch>/rixe_mapgen.py" -RenderOffscreen` logged `RIXE mapgen: /Game/Rixe/Maps/Lvl_RixeDepot saved (35 boxes, 12 starts, 1 navmesh)`; the saved package (109 940 bytes) references `RecastNavMesh`, `PlayerStart`, `BP_RixeMatchRules_C`, `BP_RixeBotDirector_C`, `NavMeshBoundsVolume`, `MI_Rixe_Red`.
- Loopback host + client (`-game -nullrhi`, host `/Game/Rixe/Maps/Lvl_RixeDepot?listen -port=17781`): client `Welcomed by server (Level: /Game/Rixe/Maps/Lvl_RixeDepot, Game: BP_ShooterGameMode_C)`, host `Join succeeded`; players placed on red and blue; bot director ran (it removed a bot when the client joined); navmesh recreated at load (`Recreating dtNavMesh instance` warning, expected for runtime generation); no fatal error.
- `CompileAllBlueprints`: 0 errors, 0 warnings, 0 failed to load. Manifest check (`validate_asset_provenance_manifest`): passes.
- Same run, existing warning: `BP_RixeBotDirector.RemoveOneBot` accessed a bot pending kill (`Attempted to access BP_ShooterNPC_C_2`), not caused by the map.

**Not run / not verified:** any rendered view or screenshot (lighting, materials, readability); bots navigating and fighting on this map; fairness, sightline and spawn-kill measurements in play; packaged build (the map is not in the cook list unless added); separate machines. The commandlet `-run=pythonscript` cannot create the navmesh and `-ExecutePythonScript` closes the editor too early: use the editor console or `-ExecCmds`.

**Next verifiable action:** owner decides the manifest classification; open the map in the editor (or `open Lvl_RixeDepot` in game), play a bot match and adjust the layout in `Tools/rixe_mapgen.py`.

## 95. Career statistics: kills counter (11 December 2026)

**Scope:** spec 18 "Progression locale", follow-up of SUIVI 92 (kills were not counted because no killer was recorded). Owner request of 11 Dec 2026. Phase 5 stays **Non vérifiée**.

**Change:** new career counter `kills`. `FRixeCareerStatsTracker::ObserveKills` (pure) follows the local `ARixePlayerState::RixeKills` (server-credited, SUIVI 93): the first value seen for a player state is the baseline (kills before tracking are never credited), each increase adds one `kills` entry, a new player state (match restart) resets the baseline, a decrease credits nothing. `URixeCareerStatsSubsystem::Tick` feeds it from the local `PlayerController->PlayerState`.

**Evidence:** UE 5.8, Windows 10, one PC, code `a1fd097` + this change.
- `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`.
- `Automation RunTests RIXE.CareerStats` (`-nullrhi`): `Rules` (now with baseline, one kill, three at once, decrease, restart cases) and `PawnVariables` both `Result={Success}`.
- `CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load.

**Not run / not verified:** a real kill in a live match written to `Career.txt` (only the pure rules are tested; the Tick wiring is not exercised); client-side replication timing of `RixeKills`; separate machines; Shipping.

**Next verifiable action:** play a bot match, kill a bot, check `kills` in `Career.txt` after the next write.

## 96. Community dedicated-server target and operator guide (11 December 2026)

**Scope:** `ROADMAP.md` phase 4, required-order step 6 ("Produce and test the community dedicated-server target and its operator documentation"); spec 12 phase 4 item 2; `DECISIONS_ZERO_DATA_2026-12-06.md` sections 2.8 and 7.6. Owner request of 11 Dec 2026 (continue unfinished phases that do not need two PCs). Phase 4 stays **Non vérifiée**.

**Change:** `Source/fpsServer.Target.cs` (`TargetType.Server`, same settings and `fps` module as the game target); operator guide `docs/DEDICATED_SERVER.md`. No gameplay, Blueprint, asset or config change.

**Evidence:** UE 5.8.4 (launcher build, `Engine/Build/InstalledBuild.txt` present), Windows 10, one PC, code `a1fd097` + this branch.
- `Build.bat fpsServer Win64 Development`: `Server targets are not currently supported from this engine distribution.` / `Result: Failed (OtherCompilationError)`. **Blocker:** a dedicated-server executable needs an Unreal Engine source build (Epic's GitHub repository, which needs an Epic account linked to GitHub: owner decision). No packaged server (`-server -noclient`) was produced. The target file is harmless on the installed engine: only built when named.
- `Build.bat fpsEditor Win64 Development` with the new target present: `Result: Succeeded`. `CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load.
- Editor binary in dedicated-server mode (uncooked): `UnrealEditor fps.uproject /Game/Variant_Shooter/Lvl_ArenaShooter -server -port=17790`: `World NetMode = Dedicated Server`, `IpNetDriver listening on port 17790`; match rules loaded (`first team to 100, time limit 600 s`). Client `UnrealEditor fps.uproject 127.0.0.1:17790 -game -nullrhi`: `Welcomed by server (Level: Lvl_ArenaShooter, Game: BP_ShooterGameMode_C)`; server `Login request … platform: NULL`, `Join succeeded: Player`; bots spawned and moved. Server log errors: 58 from engine experimental Python toolset plugins (`unreal.ToolsetDefinition` missing) and 1 `LogGameFeatures`, not project code; the known `BP_RixeBotDirector.RemoveOneBot` pending-kill warning (SUIVI 94) appeared once. Git Bash rewrote `/Game/...` into a Windows path on the first try (map failed to load); `MSYS_NO_PATHCONV=1` fixes it.

**Not run / not verified:** server executable and packaged server (blocked above); Linux server; two machines, LAN, Internet, port forwarding, firewall, CGNAT; full 12-player match; match restart on a dedicated server; connection codes with a dedicated server (codes are made by a host player, not supported on a dedicated server); admin tools (kick/ban, password).

**Next verifiable action:** owner decides whether to get the engine source (Epic account linked to GitHub, EUR 0) and build it; then `RunUAT BuildCookRun -server -noclient`, run `fpsServer.exe` and join from a second PC.

## 97. Security audit follow-up: dedicated-server admin limits documented (11 December 2026)

**Scope:** `rixe-security-auditor` read-only audit of `main` at `1ff81d2` (no critical/high finding). Medium finding: the community server has no kick/ban/password. Low: career save is editable (no trust decision uses it); MCP plugins on the server target.

**Change:** docs only. `docs/DEDICATED_SERVER.md` section 10 now states the limit plainly (trusted players only, no engine password check) and records that `ModelContextProtocol` / `MCPClientToolset` are `TargetAllowList: Editor` in `fps.uproject`. No admin tool was implemented: that is new scope, **not done**.

**Not run / not verified:** any kick/ban or password mechanism; audit did not cover `RixeScoreboard.cpp` internals, `VerifyIdToken`, git history for secrets, `.github/rulesets`, Blueprint RPCs.

**Next verifiable action:** owner decides whether to add a minimal admin path (server password and kick) as a spec item.

## 98. Graphics presets: six presets plus Personnalisé, C++ (11 December 2026)

**Scope:** spec 30.1 (and the custom part of 30.8) with `DECISIONS_SETTINGS_LICENSE_2026-11-28.md` section 3. Owner request of 11 Dec 2026: the presets were specified, not implemented.

**Change:** `URixeGraphicsSubsystem` + `FRixeGraphicsRules` / `FRixeGraphicsState` (`Source/fps/.../RixeGraphicsPresets.*`). Six presets Ultra performance / Performance / Équilibré (default on first start) / Qualité élevée / Très haute qualité / Ultra mapped to the 11 scalability groups and the 3D resolution scale (75 / 90 / 100 / 100 / 100 / 100 %); Ultra performance turns shadows, Lumen GI, reflections, post-process, foliage, shading and landscape detail to level 0. Separate Personnalisé entry: unsaved custom values, up to 20 named configurations (save/overwrite, rename, delete), restore from any preset. `Resolve` checks what the PC supports (levels, Lumen, virtual shadow maps, hardware ray tracing) and keeps view distance and effects at level 1 or more (level 0 cuts skeletal mesh LODs/draw distance and particle spawn rate, which would hide enemies and gameplay effects); every replacement is recorded and returned by `GetActive`. Applied with `UGameUserSettings::ApplyNonResolutionSettings` (resolution and window mode untouched); choice saved in `Saved/RixeLocal/graphics.json`, cleared by the local data reset (`ResetAllGameData` now calls `ResetToFirstInstall`). Not created on dedicated servers; not auto-applied in the editor. Console: `rixe.gfx.List`, `rixe.gfx.Preset`, `rixe.gfx.Show`, test-only `rixe.gfx.Sweep`. The prototype `BP_RixeGameInstance.ApplyGraphicsPrefs` forces `r.Lumen.DiffuseIndirect.Allow` / `r.Lumen.Reflections.Allow` from the console, which outranks scalability: the subsystem now re-sets them to match the active preset (seen in the log at start). No gameplay, collision, network or Blueprint asset change; `WBP_RixeMenu` not edited.

**Evidence:** UE 5.8, Windows 10, GTX 1070 (driver 582.78, D3D12 SM6), build, tests and blueprint compile on `bf53093` + this change; rendered runs on `a1fd097` + this change; then rebased on `b3451c2` (adds only the server target and docs).
- `Build.bat fpsEditor Win64 Development`: succeeded (also after a unity-build name clash fix).
- `Automation RunTests RIXE` (`-nullrhi`): 22 tests, all success, including `RIXE.GraphicsPresets.Mapping`, `.Default`, `.CustomConfigs` (CRUD + file round trip), `.Fallback` (no Lumen, no ray tracing, no VSM, 4 levels only, floors).
- `-run=CompileAllBlueprints`: 0 errors, 0 warnings, 0 failed to load.
- Rendered `-game -windowed 1280x720` on `/Game/Rixe/Maps/Lvl_RixeRange`, `t.MaxFPS 0`, `r.VSync 0`, `rixe.gfx.Sweep 15 quit` (static view, first second of each preset ignored): engine levels read back equal to the applied values for every preset. Average FPS / 1 % low: Ultra performance 165.3 / 81.7, Performance 108.5 / 90.0, Équilibré 79.2 / 45.8, Qualité élevée 70.3 / 43.4, Très haute qualité 58.8 / 43.9, Ultra 35.7 / 33.0. Support detected: Lumen yes, VSM yes, hardware ray tracing no (project `r.RayTracing=False`), so Très haute qualité and Ultra report "Lumen hardware ray tracing -> Software Lumen". First start with no file logged `Graphics: Équilibré (first start, default preset)`.

**Not run / not verified:** the menu (no UI yet: `WBP_RixeMenu` still shows the 4-level prototype, which writes scalability directly and is not seen by the subsystem); packaged build; other GPUs (AMD, Intel, modest/high-end), other resolutions and the DX11/SM5 path; in-match readability of each preset; benchmark (30.2), resolution confirmation countdown (30.8) and upscalers (30.7) are not part of this change.

**Next verifiable action:** replace the prototype quality buttons in `WBP_RixeMenu` and the quality/Lumen part of `ApplyGraphicsPrefs` with the subsystem API, then run the presets on a second GPU.

## 99. Bots attack again: controller lookup in the perception task (11 December 2026)

**Scope:** the defect seen in entries 91 and 92: no bot attacked, even next to an enemy (score 0-0), on the packaged `dev-2684e9e` and in the editor. Phases 3-5 stay **Non vérifiées**.

**Cause:** `StateTreeTask_SenseEnemies` (global task of `ST_Shooter`) subscribes to the AI perception events of its controller in EnterState, through its `Controller` context variable. That variable is `None` for the whole run (a dump of the 19 task instances: `Controller=None`, `Character` set, outer = the bot's `BP_ShooterAIController`), so the "IsValid(Controller)" guard added on 28 Nov skipped the subscription for every bot: `OnTargetPerceptionUpdated.IsBound()` was 0 for all 19 bots, `Current Target Enemy` stayed `None`, and the bots never left "Search for Enemy" although their sight lists held enemies (log of 19 "controller INVALID" on EnterState and on every Tick). Why the context binding does not fill `Controller` was not established; the engine's own binding code was read, not changed. `dev-f42e3bd` (3 Dec, same Content) showed kills in a bots-only match, so something outside the assets changed since; also not established.

**Change:** in `StateTreeTask_SenseEnemies` the controller is no longer read from the `Controller` variable: EnterState, ExitState, a new Tick event (same entry as EnterState: the subscription is an AddUnique, so repeating it is harmless), and the two handlers that call `SetCurrentTarget` / `ClearCurrentTarget` (and `ClearFocus`) take it from `Get Outer Object` of the task cast to `BP_ShooterAIController`. The `IsValid` guards and the four `Controller` getters are removed. `ST_Shooter` is recompiled with the `StateTreeCompileAll` commandlet (0 errors, 0 warnings) so the task is flagged as ticking. Manifest: new blob and size for both assets (classification unchanged).

**Evidence (this PC, code `7b21f72` plus this change, editor build `-game -nullrhi`, `Lvl_ArenaShooter`, bots only, about 80 s, temporary console command logging each bot every 10 s, not committed):** before the change 19/19 bots `bound=0`, `target=None`; after: 15/15 then 17/17 bots `bound=1` with a target, from the first report (t=60 s), and bot health fractions at 0.15 to 0.9 at t=80 s (bots damaging each other; bots die and respawn, ids above 19). `CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load. `Tools/validate_project.py` manifest check: see the PR.

**Not run / not verified:** packaged build with the change (the evidence is the editor `-game` run); a screenshot or a kill count (health loss and targets are the proof of attack, no score read); a human player being shot at; multiplayer or a dedicated server; whether match length now matches the 3 Dec figures (a standard match was not run to its end); `ST_Shooter_ShootAtTarget` still uses its own `Controller`/context bindings, untested here for the same reason.

## 100. Graphics presets in the menu: Préréglage row and graphics screen (11 December 2026)

**Scope:** remaining part of spec 30.1 after SUIVI 98: the player-facing menu. `DECISIONS_SETTINGS_LICENSE_2026-11-28.md` section 3: the prototype 4-level option "must be replaced, not extended". Owner request of 11 Dec 2026: "Fais ce qui reste à faire".

**Change:** `URixeGraphicsSubsystem::AddToMenu` (on `UGameViewportSubsystem::OnWidgetAdded`, same technique as `URixeMenuButtonsSubsystem`) hides `WBP_RixeMenu` `PageGfx/RowQuality` and inserts a "Préréglage" row in its place, styled from the old row; its button shows the active preset (`Équilibré  ›`) and opens `SRixeGraphicsPanel` (`Source/fps/.../RixeGraphicsPanel.*`): the six presets and Personnalisé (active one highlighted), −/+ editor for the 11 groups and the 3D resolution (5 % steps, 50-100 %; view distance and effects cannot go under 1) with the active value beside each, "Appliquer ces réglages", the replaced options with French reasons, Lumen / VSM / ray tracing support, named configurations (save + apply, apply, rename, delete) and status line; Escape / "Fermer" restores the menu's input mode. Fallback reasons are now in French. The Lumen switches are re-set when the menu closes (the menu's `ApplyGfx` may set them from the console). No `.uasset` modified. Test-only console commands `rixe.gfx.MenuTest [panel]` and `rixe.gfx.Shot PATH [s] [quit]`.

**Evidence:** UE 5.8, Windows 10, GTX 1070, `df18ca4` + this change.
- `Build.bat fpsEditor Win64 Development`: succeeded.
- `Automation RunTests RIXE` (`-nullrhi`): 23 tests, all success (new `RIXE.GraphicsPresets.Panel`: draft steps, floors, limits, names).
- `-run=CompileAllBlueprints`: 0 errors, 0 warnings, 0 failed to load.
- Rendered `-game` on `Lvl_RixeRange`, `rixe.gfx.MenuTest`: log `preset row present, button 'Équilibré  ▸', prototype quality row hidden` (arrow changed to `›` after the screenshot showed a missing glyph); screenshot with interface: Graphismes page shows "Préréglage [Équilibré]" above Affichage / Synchro / Limite FPS / Anticrénelage / Champ de vision, no 4-level row. `rixe.gfx.Preset ultra` + `rixe.gfx.MenuTest panel`: screenshot shows the screen with Ultra highlighted, all groups "Cinématique", 100 %, the replacement "Éclairage global : Lumen avec ray tracing matériel → Lumen logiciel" and "Pris en charge : Lumen oui, ombres virtuelles oui, ray tracing matériel non".

**Not run / not verified:** clicking the buttons with a mouse in a running game (the actions are covered by the panel test and the subsystem tests, not by a UI click); opening the menu through its real key (the test creates it from the console); gamepad navigation; packaged build; other GPUs and resolutions. The menu's tab highlight in the screenshot stays on JOUER because the test switches the page directly.

**Next verifiable action:** owner opens the menu (Échap or M) → Graphismes → Préréglage, tries each preset and a saved Personnalisé configuration; then the multi-GPU validation of spec 30.8.

## 101. Graphics screen made clearer, verified with real clicks (11 December 2026)

**Scope:** spec 30.1 / 30.8 (player-facing clarity of the presets and Personnalisé). Owner request of 11 Dec 2026: "vérifie tout pour moi et dans les paramètres graphiques, il faut que tout soit clair. Et au niveau de l'organisation aussi".

**Change:** the graphics screen is reorganised in numbered sections (active-setting banner; 1. Préréglages with a one-line description each and ✓ on the active one; 2. Personnalisé with options grouped Image / Lumière et ombres / Détails / Effets, columns Option / Votre choix / Actif, tooltip per option, pending changes in orange, "Appliquer mes réglages" and new "Annuler les changements"; 3. Mes configurations; 4. Ce PC with adapted options shown as level names). The panel's anti-aliasing entry is renamed "Qualité de l'anticrénelage" (the method stays in the menu). Menu row renamed "Qualité graphique", button `<active>  ›  modifier`. Fixes found while testing: the menu button kept the old name after a rename or delete; the Apply button was enabled after a −/+ click that changed nothing (floor reached). Start log now names the active configuration and the number saved. `UNREAL.md` graphics section rewritten as a structured description.

**Evidence:** UE 5.8, Windows 10, GTX 1070, build, tests and clicks on `0f42394` + this change, then rebased on `117c1cd` (adds only a CI script fix).
- `Build.bat fpsEditor Win64 Development`: succeeded. `Automation RunTests RIXE`: 23/23 success. `CompileAllBlueprints`: 0 errors, 0 warnings, 0 failed to load.
- Real mouse and keyboard in a rendered `-game` window (1280x720, `Lvl_RixeRange`, Windows desktop control): M opens the menu → GRAPHISMES shows "Qualité graphique [Ultra › modifier]" and no 4-level row → click opens the screen → click Équilibré (applied, ✓ moved) → Ombres − (orange "Moyen", tooltip shown) → "Appliquer mes réglages" (Actif Ombres = Moyen; log `Applied Personnalisé ... Shadows=1`) → type "Tournoi", save (log `Applied Personnalisé : Tournoi`) → rename to "LAN" (message « Tournoi » renommée en « LAN ») → Escape back to the menu → QUITTER. Restart: log `Graphics: Personnalisé : LAN (saved choice), 1 saved configuration(s)` and the same values (persistence). Menu shows "Personnalisé : LAN › modifier" → screen → Ultra performance (all values Bas/Moyen, 75 %) → Supprimer LAN ("Aucune configuration enregistrée") → Effets − stays at Moyen (floor) → Fermer → Escape → game view without shadows → QUITTER.
- The two fixes above were rebuilt and re-tested by the automation suite, not again by hand.

**Not run / not verified:** gamepad navigation; packaged build; other GPUs (AMD, Intel) and resolutions above 720p for the screen layout; a full match with each preset.

**Next verifiable action:** owner tries the screen (M → GRAPHISMES → Qualité graphique) and says what is still unclear.

## 102. Ultra at the game's maximum, presets-first graphics screen, packaged build tested (12 December 2026)

**Owner request (11-12 Dec 2026):** Ultra must be the best the game can render for everyone, not tuned to one PC; the graphics screen shows only the six presets and "Personnaliser", which opens every option; package the game and test above 720p.

**Change:** Ultra = every scalability group at Cinematic, native resolution and Lumen with hardware ray tracing (`r.RayTracing.Enable`, `r.Lumen.HardwareRayTracing`, `r.Lumen.HardwareRayTracing.LightingMode=1`). Project: `r.RayTracing=True`, `r.RayTracing.EnableOnDemand=True`, `r.RayTracing.Enable=0` (off until a setting asks). `Tools/validate_project.py` now accepts `r.RayTracing=True` only with `EnableOnDemand=True` and `r.RayTracing.Enable=0` (off by default). New custom option "Ray tracing matériel"; without DXR it is replaced by software Lumen and recorded. Graphics screen: default view = presets + "Personnaliser…"; custom view = options, saved configurations, "Ce PC". Old `graphics.json` files load (ray tracing off).

**Evidence (code `671e6fc`, GTX 1070, UE 5.8):** editor build OK; Automation `RIXE` 23/23 success; CompileAllBlueprints 0 errors / 0 warnings / 0 failed to load. Packaged `BuildCookRun -clientconfig=Development -build -cook -stage -pak -archive`: `BUILD SUCCESSFUL`, 1.1 GB, `D:\RIXE_Builds\dev-671e6fc` (local, not distributed). Package at 2560x1440 (windowed, captured backbuffer), 1920x1080 fullscreen with real clicks (menu → Qualité graphique → Personnaliser → Ombres −, ray tracing off → Appliquer → Retour → Fermer → QUITTER) and 1600x900 after restart: layout readable, "Personnalisé (saved choice)" restored. Ultra on this PC logs the ray tracing replacement (no DXR: "bindless resources are not supported").

**Not verified:** Ultra with hardware ray tracing on a DXR GPU (none available); its frame rate. The 72 D3D12 "Failed to create pipeline state" errors at startup are pre-existing (same count in package `dev-f66ac3e`).

## 103. No D3D12 pipeline errors at start: global shader PSO precache off on Windows (12 December 2026)

**Owner request (12 Dec 2026):** fix the D3D12 errors seen at each start of the packaged game.

**Cause:** with the engine default `r.PSOPrecache.GlobalShaders=1`, the startup precache compiles every permutation of two TSR history shaders, including the 16-bit ones, which they do not filter out. GPUs without native 16-bit ops (GTX 10xx) reject them: the D3D12 debug layer reports "Shader uses native 16bit ops, but the device does not support this" for 24 compute PSOs (72 error lines). They were never used in game. The engine is an installed build, so its shaders cannot be patched.

**Change:** new `Config/Windows/WindowsEngine.ini`, `[SystemSettings] r.PSOPrecache.GlobalShaders=0`.

**Evidence (GTX 1070, UE 5.8):** package `dev-671e6fc` with `-dpcvars` 1 then 0, `rixe.gfx.Sweep 6`: 24 errors → 0, max frame times no worse (Équilibré 37.6 → 22.5 ms). Package `D:\RIXE_Builds\dev-38d6251` (`BuildCookRun` Development, `BUILD SUCCESSFUL`, local only) at 1920x1080: 0 `Failed to create`, 0 `LogD3D12RHI: Error`; sweep avg FPS Ultra performance 92.1, Performance 55.8, Équilibré 39.5, Qualité élevée 34.7, Très haute qualité 28.8, Ultra 15.5. CompileAllBlueprints 0 errors / 0 warnings / 0 failed to load.

**Not verified:** first-use stutter on other GPUs (AMD, recent NVIDIA) with the global precache off.

## 104. Built-in graphics benchmark with recommendation (12 December 2026)

**Approved source:** spec 30.2 (next item after the presets, spec 30 "ordre de réalisation"); owner "continue" of 12 Dec 2026.

**Change:** graphics screen, presets view → "Tester les performances…": runs the six presets on the current still view (1.5 s warm-up + 6 s measured each, frame limit and VSync off during the measure and restored), then re-applies the player's choice. Shows average FPS, 1 % low, worst frame, date, map and resolution, and the previous run with the change in percent. Recommends, for a chosen target (60/90/120/144/240 FPS), the best-looking preset whose average reaches it and whose 1 % low reaches 75 % of it; "Appliquer <preset>" only on click. Runs saved in `graphics.json` (damaged reports dropped, choice kept); cancelled by closing the screen, choosing a setting or the data reset. API `StartBenchmark`, `CancelBenchmark`, `GetLastBenchmark`, `GetPreviousBenchmark`; test command `rixe.gfx.Bench`.

**Evidence (GTX 1070, UE 5.8):** editor build OK; Automation `RIXE` 24/24 success (new `RIXE.GraphicsPresets.Benchmark`: measure, recommendation, JSON round trip, damaged report, reset; `.Panel` covers the benchmark view); CompileAllBlueprints 0 errors / 0 warnings / 0 failed to load. Real clicks in `-game` on `Lvl_RixeRange` at 1600x900: two runs, results shown, comparison column, recommendation "Performance" at 60 FPS (avg 80-82, 1 % low 51-62), Équilibré re-applied after each run (log). Run 2 avg FPS: Ultra performance 126.9, Performance 82.3, Équilibré 58.9, Qualité élevée 50.4, Très haute qualité 42.5, Ultra 24.9.

**Not verified:** packaged build with the benchmark (not rebuilt for this change); other GPUs; CPU/GPU split indicators (not exposed). The test uses a still view, not a scripted camera path: short measure, shown as such to the player.

## 151. One-page graphics settings: immediate apply and undo (13 December 2026)

**Owner request (12 Dec 2026):** redo the graphics settings interface: not clear, fast or simple enough.

**Change:** one page instead of two views: the six presets side by side, the six main options below (one click per value, applied at once), « Plus d'options » and « Mes configurations » unfold in place, « Annuler mes changements » restores what was active on opening. No Apply step. All spec 30.1 features are kept; Escape still closes after a section is unfolded.

**Evidence (code `f7ac516`, UE 5.8.4, one PC):** editor and game builds OK; Automation `RIXE` 42/42; CompileAllBlueprints 0 errors / 0 warnings / 0 failed to load; off-screen captures at 1280x720 in `-game` on `Lvl_RixeRange` (folded and unfolded).

**Not verified:** mouse and keyboard use by a player; packaged build; other resolutions; the benchmark view was not captured.

## 105. Arsenal series 1: ten original weapon models from Blender (11 December 2026)

**Scope:** owner request of 11 Dec 2026 ("crée les armes dites dans le GitHub, maximum 10, avec Blender"): spec 71.3 first series (8) plus the first two of the next series. Gameplay references only (spec 71.1); every design and name is original RIXE. Sheet: `docs/ARSENAL_SERIE1.md`.

**Change:** `Tools/rixe_blender_weapons.py` (Blender 5.3.1, headless) builds VEX-3, KORA, BASTION, DUET, KESTREL, ORMEAU, CARREAU, FLAMBERGE, MOUCHE, VAPEUR from named parts (moving parts separate in the `.blend`), UVs, bevels, weighted normals, `SOCKET_Muzzle/Sight/Under`; `Tools/rixe_import_weapons.py` imports them headless to `/Game/Rixe/Weapons/Meshes/Series1/SM_Wpn_<ID>` with the `SM_Wpn_AR` material slots and a box collision. 10 new `.uasset`, manifest entries `RIXE_CANDIDATE_UNVERIFIED`.

**Tested (code `7720174` + this branch, UE 5.8, one PC):** import log: 10 meshes, 3,468 to 10,698 triangles, muzzle socket at +Y (same axes as `SM_Wpn_AR`), slots BodyMat/DetailMat/AccentMat set. Blender previews and one editor screenshot of the ten meshes checked by eye.

**Not run / not verified:** no gameplay: reference stats are not documented (spec 71.1 forbids inventing them), so no weapon Blueprint, loadout entry or balance value exists; no PBR textures, rigging, animations or LODs; no first-person or in-build test; spec 71.4 single-prototype step replaced by the owner's request for up to ten.

**Next verifiable action:** owner picks the prototype to finish first; document its reference stats; create its `BP_Rixe_*` and test in PIE.

**Handoff, DUET made playable (11 Dec 2026, branch `claude/creation-armes-github-a31cd3`, PR 212):** owner chose DUET first and asked for exact reference stats, textures and animations. Reference sheet and owner decisions (damage bands, hyperburst, head 1.2, qualitative recoil, reload 2.39 / 3.12 s) are in `docs/ARSENAL_SERIE1.md`. Weapon data today lives on `BP_ShooterWeaponBase` CDO fields (`RixeDamage`, `RixeRange`, `RixeMinDmgMul`, `RixeHeadMul`, `Refire Rate`, `Mag Size`, `RixeReloadTime`, `RixeAdsTime`, `RixeMoveMul`, `RixeSpreadDeg`, `Firing Recoil`, `RixeVisualMesh`...); player `Max HP` = 100. Not started: C++ damage-band/hyperburst helpers spliced into the weapon/projectile graphs, `BP_Rixe_DUET`, PBR textures, rig and animations, PIE and multi-client tests.

## 106. Chosen pseudonym, favourite servers, complete encrypted export (12 December 2026)

**Scope:** spec 012 phase 3 item 1 (chosen pseudonym), phase 4 item 3 (servers added by hand and kept locally), phase 5 item 3 (complete export/import: blocks and settings were missing). Owner request of 12 Dec 2026: advance on the phases. Phases 3-5 stay **Non vérifiées**. (105 is claimed by PRs #212 and #222.)

**Change (C++ only, no asset, no config):** pseudonym in `Saved/RixeLocal/Pseudonym.txt`, used by the friend code, never sent to a match (`/profil pseudo`, field on the Amis screen). Favourite servers (name, IPv4:port) in `Saved/RixeLocal/Servers.txt`, new section on the Partie privée screen, join with a temporary alias. Export carries file sections: pseudonym, servers, block list; the encrypted code and backups also carry graphics.json, crosshair and game settings saves. Settings are never read from an unencrypted code; an import keeps each replaced file as `.bak`, which the full reset deletes.

**Evidence (code `ca0d231`, UE 5.8, Windows 10, one PC):** `Build.bat fpsEditor Win64 Development`: Succeeded. `Automation RunTests RIXE -nullrhi`: 26/26 success (new `LocalProfile.PseudonymAndServers`, `LocalProfile.CompleteExport`). `CompileAllBlueprints`: 0 errors, 0 warnings, 0 failed to load. Loopback, two `-game -nullrhi` processes, temporary command not committed: a client joined through a favourite, host log `Login request: ?Name=Joueur-8478` then `Join succeeded`, no fatal error or `Accessed None`. Both screens rendered off screen at 1280x720 with a temporary test: all controls visible.

**Not run / not verified:** real mouse clicks and typing on the new controls; packaged build; two machines; restore on a second PC; applying imported settings in a running game and after restart (tests use stand-in files); a long encrypted code typed in the chat box (restoring from a backup file is the reliable path).

## 107. Kick and session ban for hosts and community servers (12 December 2026)

**Scope:** spec 012 phase 4 item 2 (server guide including moderation), spec 27.7 (administration tools for community servers), spec 004 (sanctions belong to the server's administrator). SUIVI 97 had left this as an owner decision; the spec text already asks for it, so the pull request is left for the owner to merge. Not covered: server password, graduated permissions, permanent ban list, remote administration.

**Change (C++ only, no asset, no config):** `URixeModerationSubsystem`: host chat commands `/joueurs`, `/kick NAME`, `/ban NAME`, `/unban`; server console `rixe.players`, `rixe.kick`, `rixe.ban`, `rixe.unban`. Bans are by network address and kept in memory until the process stops; `ARixeGameSession::PostLogin` removes a banned address on the next frame. Clients that type these commands get a refusal and send nothing. Test-only `rixe.test.whenplayer` and `Tools/net_moderation_test.py`; guide section 10 of `docs/DEDICATED_SERVER.md`.

**Evidence (code `f1ad504`, UE 5.8.4, Windows 10, one PC):** `Tools/verify.ps1`: build `fpsEditor` succeeded, `Automation RunTests RIXE` 27/27 success, `CompileAllBlueprints` 0 errors, 0 warnings. `Tools/net_moderation_test.py` (editor binary, listen host and loopback clients): kicked and banned players gone with their pawn (no pawn left without a controller), the bystander stays, a join from the banned address is removed at login, no script error: PASSED in two runs on the final code. A first run of the script timed out waiting for the host to listen (first start of this worktree, cause not established).

**Not run / not verified:** packaged build; dedicated-server mode and its console commands; commands typed by hand in the chat box; `/joueurs` and `/unban` with players connected; two machines. The removed player only sees "connection to the host has been lost", not the reason.

## 108. Lvl_RixeDepot: spawn walls fix and visual pass (12 December 2026)

**Scope:** follow-up of SUIVI 94 (PR #206 was merged before these two commits of branch `feat/map-depot`). Owner request of 11 Dec 2026 "plus beau"; original design, no resemblance to any existing game's map. Gameplay footprint, spawns, exits and cover positions unchanged.

**Change:** `Tools/rixe_mapgen.py` (regenerated `/Game/Rixe/Maps/Lvl_RixeDepot`):
- Spawn walls neutral with a team-coloured band on top; every start faces its nearest exit (the first rendered run spawned the player facing a solid red wall 3 m away).
- 230 parts with 15 new material instances `/Game/Rixe/Maps/Depot/MI_Depot_*` (children of the original `M_RixeSurface`): ribbed containers with corner posts and door bars, rimmed crates, wrapped pallet loads, barrels, 4 lamp posts with point lights (1200, radius 6 m, no shadows), wall buttresses and caps, asphalt loading lane with yellow markings, roofed booth, a far warehouse and gantry crane outside the walls.
- Warm late-afternoon sun, sky light, thin fog; no post-process volume (exposure overrides washed the image out with the project's extended luminance range).

**Evidence:** UE 5.8, Windows 10, one PC. Generation log `RIXE mapgen: /Game/Rixe/Maps/Lvl_RixeDepot saved (230 parts, 12 starts, 4 lamps, 1 navmesh)`. Rendered `-game -windowed -RenderOffscreen` runs at 1280x720 with a temporary uncommitted screenshot hook (three lighting iterations): last one readable, no blown-out areas, bots of both teams moving in the yard.

**Manifest:** the 15 `MI_Depot_*` assets and the new map hash are **not** in `ASSET_PROVENANCE_MANIFEST.json` (project settings deny the agent reading that file): the provenance check fails until the owner adds them as pending/unverified entries. PR left open for the owner.

**Not run / not verified:** CompileAllBlueprints after this regeneration; loopback host + client on the new version; bots navigating the whole map; packaged build; separate machines.

## 120. Atomic, versioned and conflict-safe local saves (12 December 2026)

**Scope:** spec 012 phase 5 item 2. Phase 5 stays **Non vérifiée**.

**Change (C++ only):** new `RixeSaveFile` (temporary file, flush, read-back, `MoveFileExW` replace: `IFileManager::Move` deleted the target first). Folder format marker `Saved/RixeLocal/Version.txt` (0 to 1: marker only); a newer format or a locked file makes the profile read-only. Damaged pseudonym/server files are kept aside and restored from `.bak`. A second game instance no longer loses changes (lists re-read before a change, career re-read, `.conflict-` copy). An import keeps `.before-import-` copies. A reset reports a profile folder it could not delete.

**Evidence (code `39f06ee`, UE 5.8.4, one PC):** `Tools/verify.ps1`: build succeeded, `RIXE` tests 29/29, `CompileAllBlueprints` 0 errors. Merged code `ec951f5`: PASSED (kick, ban, moderator kick, ban kept after restart).

**Not run / not verified:** packaged build, power loss on a real disk, two real game instances (tested with two subsystems in one process).

## 121. Full local reset coverage and the « Mes données » screen (12 December 2026)

**Scope:** spec 012 phase 5 items 6, 3, 5 and 7. Phase 5 stays **Non vérifiée**.

**Change (C++ only):** the reset now also lists the Enhanced Input settings save and the `.tmp` / `.bak.tmp` leftovers of the three save files (17 locations besides `Saved/RixeLocal`), and reports a profile folder it could not delete. The friends screen has a « Mes données » page: local statistics labelled unverified, backup folder, encrypted backup, restore of the newest backup, two-click full reset.

**Evidence (code `511fb0d`, UE 5.8.4, one PC):** `Tools/verify.ps1`: build succeeded, `RIXE` tests 32/32 (new `Save.ResetCoversEverything`, `Save.DataScreen`), `CompileAllBlueprints` 0 errors, 0 warnings.

**Not run / not verified:** real mouse clicks and screen layout, packaged build, restore on a second PC. `PRIVACY_RULES.md` section 2 still lists the old locations.

## 130. Phase 2 item 2 — the deciding elimination is counted; door use refused to dead players and after the match (12 December 2026)

**Scope:** spec 012 phase 2 item 2 (server authority, double events, abusable RPCs), owner request of 12 December 2026 (parallel autonomous sessions, lane C). C++ only; no `Content/` or `Config/` change.

**Found by reading the code:**
- The engine runs the Blueprint `Event AnyDamage` before `OnTakeAnyDamage` (`Actor.cpp`). On a score-limit victory the Blueprint sets `WinningTeam` in that event, so `URixeScoreTracker` saw a finished match and skipped the elimination that decided it: one kill and one death missing on the end scoreboard.
- `ServerRixeInteract` accepted requests from a dead player and after the match (other actions are refused by `RixeCanAct`), and only accepted toggles were rate-limited, so refused requests could be repeated freely.

**Change:** `FRixeKillCredit::CanBeDecidingDeath` (score-limit result, victim of the losing team) lets the tracker count that one death; a result on time (`ARixeGameState::IsTimeUp`) counts nothing. `ARixeCharacter::RixeIsActionAllowed` gates the interaction RPC (match running, `Current HP` > 0) and every attempt now counts for the rate limit. `Tools/match_rules_test.py` gains `--case score`, `--editor` (uncooked project) and `--port` (default 7791).

**Evidence** (code `30d8615` = fix plus `main` at `82a5429`; UE 5.8, Windows 10, one PC):
- `Build.bat fpsEditor Win64 Development`: `Result: Succeeded`.
- `Automation RunTests RIXE` (`-nullrhi`): 28 `Success`, 0 failed, including `RIXE.Authority.DecidingDeath`, `RIXE.Authority.ActionGate`, `RIXE.Scoreboard.*`.
- `CompileAllBlueprints`: 0 errors, 0 warnings, 0 blueprints failed to load.
- `match_rules_test.py --editor D:/UE_5.8 --case score --score-limit 10` (listen host + loopback client, bots, `Lvl_ArenaShooter`, port 7791): PASSED; red 9, blue 10; deaths logged red team 10, blue team 9 (equal to the other team's score, deciding death included); client scoreboard rows equal to the host's.

**Not run / not verified:** the match test on the unfixed code (the missing death follows from the engine call order, not from a failing run); a door used by a dead or post-match player in a live match (rule unit tested only); whether death disables movement on the server for a modified client (Blueprint side); packaged build; separate machines.

## 131. Phase 2 item 2 — a dead pawn no longer obeys its client (12 December 2026)

**Scope:** spec 012 phase 2 item 2 (server authority). C++ only.

**Found by reading the code:** death only disables the local input (`Die`: `DisableInput`, actor destroyed 5 s later, never unpossessed), so a modified client could keep sending moves and move or jump its body during those 5 s.

**Change:** on the server, `URixeCharacterMovement` ignores acceleration, sprint, aim, slide, mantle and jump once `Current HP` is 0 or less (`RixeServerOwnerIsDead`, authority only). Gravity and momentum still apply. Clients are unchanged.

**Evidence:** `RIXE.Authority.DeadMovement` spawns `BP_ShooterCharacter` in a test world: input and jump accepted at 100 HP, refused at 0 HP. Build, `RIXE` tests and `CompileAllBlueprints` results, and the loopback `--case score` match test, are in the pull request.

**Not run / not verified:** a modified client sending moves after death; how the death looks on a real client (server corrections during the 5 s); packaged build; separate machines.

## 122. Data screen wording and locked-file refusal (12 December 2026)

**Scope:** spec 012 phase 5 items 2 and 6, follow-up of sections 120 and 121.

**Change:** a change is refused, not reported as saved, when a profile file is found locked while it is re-read. The « Mes données » page points to its own folder field instead of a chat command.

**Evidence (code `3bb0c7f`, main up to #238, UE 5.8.4, one PC):** `Tools/verify.ps1`: build succeeded, `RIXE` tests 35/35 success, `CompileAllBlueprints` 0 errors. Both friends-screen pages rendered off screen at 1280x720 with a temporary test (not committed): all controls visible.

**Not run / not verified:** real mouse clicks, packaged build.

## 140. Sound effects for game events (12 December 2026)

**Scope:** owner request of 12 December 2026 (a sound for every event that should make one); spec 26 (sound identity per weapon), 33.3 (spatial audio), 77.2 (hit sounds from server-confirmed results). Phases stay **Non vérifiées**.

**Before:** nothing in the game played a sound (the only sound asset, the template grenade launcher shot, has no referencer).

**Change (C++ only, no asset, no RPC):** new `RixeAudio*` files; sounds are synthesized in code and triggered from replicated state on each machine. `EnhancedInput` added to `fps.Build.cs`. Events: shots (one per weapon family, grenade launcher included), reload start and end, empty trigger, weapon swap, weapon pickup, hit (body, head; pitch per weapon), elimination, damage taken, death (own and others), respawn, footsteps (quiet when crouched), jump, landing, slide, mantle, door open and close, bullet impact, explosion, match start, last ten seconds, win, loss, draw, menu buttons, chat message.

**Evidence** (code `1f7c93d`, which includes `main` at `7430077`; UE 5.8.4, Windows 10, one PC): `Tools/verify.ps1`: build succeeded, `Automation RunTests RIXE` 37/37 success (new: `RIXE.Audio.Synth`, `.Events`, `.BlueprintNames`), `CompileAllBlueprints` 0 errors, 0 warnings. Local standalone run of `Lvl_ArenaShooter` with bots (`-game -nullrhi`, `rixe.audio.Log=1`, 200 s): 9246 sounds started on the audio device (bot shots, reloads, footsteps, impacts, deaths, doors, jumps; match start, damage, death and respawn of the idle local player), no audio error, no `Accessed None`. The events that need the local player to act (firing, hits, empty trigger, menu clicks) or a match end were covered by the unit tests only.

**Not run / not verified:** sound quality and mix by ear (owner to judge); packaged build; two machines. **Limits:** on a client, another player's reload is heard when it ends, not when it starts (the start is not replicated); no per-category sound choice or volume yet (spec 77), no visual sound indicator (spec 76), no warm-up isolation (spec 23.2, the warm-up does not exist yet).

## 141. The packaged game compiles again with the sound effects (12 December 2026)
**Scope:** defect found while packaging `918824d` for a new test build.
**Problem:** SUIVI 140 hooked menu clicks with Slate events that exist in editor builds only; the editor build, tests and Blueprints passed, the `fps` game target did not compile.
**Change:** a `IInputProcessor` that watches clicks and confirm keys without consuming them. `Tools/verify.ps1` now builds the `fps` game target as well.
**Evidence** (code `dd9eac5`, UE 5.8.4, one PC): `Build.bat fpsEditor` and `Build.bat fps` (Win64 Development) succeeded, `Automation RunTests RIXE` 38/38, `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
**Not verified:** the menu click sound with a real mouse.

## 132. Phase 2 item 6 — performance baseline of the packaged build, by graphics preset (12 December 2026)

**Scope:** spec section 8 and spec 30; same PC and tool as sections 53 and 64 (i5-4670K, GTX 1070, 16 GB, 1920×1080, Windows 10). Phase 2 stays **Non vérifiée**.

**Build and procedure:** packaged Development build `pub-52d02a5` (main `52d02a5`), `Lvl_ArenaShooter` listen host, idle local player, frame rate uncapped. `Tools/perf_baseline.py` with a new `--user-dir`, so game data goes outside the package: each preset run starts from a fresh profile. 45 s warm-up, match restarts included. The game applies **Équilibré** at first start; other presets through `--exec "rixe.gfx.Preset NAME"`.

| Preset, pawns | Seconds | Avg FPS | 1 % low | Frame p95 / p99 (ms) | Frames > 50 ms | Game thread avg / p95 (ms) | GPU avg / p95 (ms) | Physical / virtual max (MB) |
|---|---|---|---|---|---|---|---|---|
| Équilibré, 2 | 165 | 42.8 | 35.6 | 24.5 / 25.2 | 0 | 3.4 / 4.5 | 22.7 / 23.4 | 1237 / 4612 |
| Équilibré, 10 | 165 | 42.0 | 24.1 | 25.2 / 33.6 | 8 | 8.2 / 11.1 | 22.9 / 23.6 | 1271 / 4703 |
| Équilibré, 20 | 164 | 38.9 | 28.3 | 26.8 / 29.2 | 1 | 13.1 / 15.8 | 24.9 / 25.5 | 1336 / 4819 |
| Ultra performance, 20 | 122 | 68.5 | 11.3 | 21.7 / 35.2 | 34 (worst 2187 ms) | 14.0 / 18.8 | 9.7 / 10.1 | 1246 / 4340 |
| Performance, 20 | 128 | 59.5 | 31.0 | 19.7 / 26.2 | 2 | 14.2 / 18.7 | 15.9 / 17.0 | 1331 / 3555 |
| Très haute qualité, 20 | 124 | 29.4 | 27.3 | 35.5 / 36.1 | 0 | 13.3 / 15.8 | 33.3 / 34.5 | 1341 / 4861 |

- **Network** (20 pawns, one loopback client, `stat net`): host upload 4.3 KB/s average, 16 KB/s maximum; `ServerReplicateActors` 0.66 ms average. The frame rate of that run (13 FPS) is two game instances on one PC, not the host's performance.
- **GPU load during the preset runs:** 94 % busy, 1936 MHz average (1923 minimum), 66 °C maximum: no throttling seen (not sampled during the Équilibré runs).

**Against the provisional budgets of section 53 (20 pawns):** frame time and 1 % low over on every preset measured; game thread over on every preset (the two light presets are limited by the CPU and by hitches); GPU within only on Ultra performance (9.7 ms), over on Performance (15.9) and Équilibré (24.9, the default); memory and network within. The 34 hitches of the Ultra performance run are not explained and were not reproduced in a second run.

**Regression against section 64 (3 December, 20 pawns: 53.7 FPS, GPU 17.9 ms):** the default preset now gives 38.9 FPS and 24.9 ms of GPU. Cause **not established**: graphics presets, maps and content changed in between, and no older build was re-measured today. To do next: a GPU breakdown (`r.GPUCsvStatsEnabled 1`) on Équilibré, and an owner decision on the default preset or the GPU budget for this class of card.

**Not verified:** Shipping build, other hardware, human players, a second PC, `Lvl_RixeDepot`, visual comparison of the presets.

## 123. Local bug report file (spec 69, 12 December 2026)

**Scope:** spec 69 under the service-free decision of 6 December 2026. The game sends nothing: it writes a text file on the PC that the player reads and sends by hand.
**Changes:** friends screen > « Signaler un bug » (`RixeBugReportPanel`, `RixeBugReport`): seven categories, description (required), optional steps, expected and observed result. Version, platform and map, and separately a technical report (hardware, connection summary, warning and error lines of the current and previous log), are added only when ticked; a technical report must be previewed before it is written. Addresses, links, paths, e-mails, long codes and known names (player, friends, PC and Windows account) are removed; log lines about chat or secrets are dropped. Reports have a random 8-character identifier, can be completed, copied and deleted, are not written twice, are limited to 20, and live under `Saved/RixeLocal/Signalements`, so the full reset removes them.
**Not done:** no entry on the end-of-match screen (`RixeScoreboard` belongs to another work lane); no built-in screenshot or clip attachment (the player attaches one when sending). The removal of personal data is pattern based: the player must still read the file before sending it.
**Evidence** (code `bc09030`, UE 5.8.4, one PC): `Build.bat fpsEditor` and `Build.bat fps` (Win64 Development) succeeded, `Automation RunTests RIXE` 41/41, `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
**Not verified:** real mouse and keyboard use of the page, "Ouvrir le dossier", a packaged build.

## 142. Personal data in the published test build (12 December 2026)
**Scope:** phase 6 privacy check of the published `v0.1.0-test.2` archive and of its packaged test logs (one PC).
**Result:** the archive contains no file with the build PC's computer name. The user name (4 characters) appears only as 14 random byte matches in the compressed `.ucas`, none inside a path. The game logs record the Windows user name and computer name (standard engine start lines); they stay on the player's PC. No e-mail address, password or connection code was found in the logs.
**Change:** the player notice now says what the logs contain (next build).
**Not checked:** network traffic capture; logs after a real two-PC session.

## 124. Local XP and levels (phase 5 item 1, 12 December 2026)

**Owner decision, 12 December 2026** (answer « Oui, valide » given to the coordinating session and relayed to this work lane): 10 XP per elimination, 100 XP per finished match, 50 XP more for a win, one level every 1000 XP.
**Changes:** `RixeCareerStats` adds the XP to the versioned local career save (counter `xp`) with the statistics it follows; the « Mes données » page shows the level, the XP and what is left for the next level. XP counts from this change on: earlier statistics are not converted. Local and unverified like the other statistics; no unlock or reward depends on it.
**Not done:** challenges, mastery and cosmetic unlocks (no approved values); no level display during a match.

## 143. Chosen hit sounds and visual sound indicator (12 December 2026)

**Scope:** spec 77 and spec 76. Phases stay **Non vérifiées**.

**Change (C++ only):** `RixeSoundPrefs`, `RixeSoundPanel` (opened from the Audio tab of the pause menu), `RixeSoundIndicator`. Three original sounds per category (hit, head hit, elimination, damage taken) with preview, volume capped at the default, on/off and reset. Indicator: eight directions, three strengths, one shape per category, same range and wall muffling as the audio, never the player's own sounds; off by default. The `RixeSounds` save is in the export/import sections and in the full reset.

**Evidence** (code `438e647`, UE 5.8.4, one PC): `Tools/verify.ps1`: `fpsEditor` and `fps` builds succeeded, `Automation RunTests RIXE` 42/42 success (new: `RIXE.Audio.Choices`), `CompileAllBlueprints` 0 errors. The merged head is in the PR body.

**Not run / not verified:** the screen and the indicator seen or used in a running game; sounds by ear; frame cost; Steam Deck resolutions; several clients. **Limits:** no assist sound (the game does not track assists); spec 76.3 comparison with the audio by a person not done.

## 133. Phase 4 — community server administration: kept bans, moderators, admin log (12 December 2026)
**Scope:** spec 27.7 and spec 012 phase 4, what SUIVI 107 left out. Owner request of 12 December, relayed by the coordinating session.
**Changes:** graduated action (`/kick`, `/ban` for the run, `/ban NOM 7j`, `/ban NOM toujours`); kept bans in `Saved/RixeLocal/ServerBans.txt` as a salted digest, never the address (`PRIVACY_RULES.md` section 5 rule 3), with `/bans` and `/unban NOM`; moderators (`/modo`, `/demodo`) who can only remove a player, checked by the server; server console commands `rixe.players/kick/ban/bans/unban/mod/unmod`; one-line administration log `ServerAdmin.log` with rotation; `docs/DEDICATED_SERVER.md` section 10, `docs/PLAYER_HOSTING.md` section 6, `PRIVACY_RULES.md` section 2.
**Not done:** no server password and no remote administration (the spec asks for neither).
**Evidence** (one PC, UE 5.8.4, on the commit of this section): `Build.bat fpsEditor` and `Build.bat fps` (Win64 Development) succeeded, `Automation RunTests RIXE` 42/42, `CompileAllBlueprints` 0 errors, `Tools/net_moderation_test.py` PASSED over loopback (moderator and host removals, 7 day ban, refusal before and after a host restart).
**Not verified:** dedicated server build, packaged build, two machines, typing the commands in the real chat window.

## 150. Legacy EOS code removed (decision of 6 December, step 7; 13 December 2026)

- Removed: the EOS online, matchmaking, party, invite and Epic account subsystems, the EOS tools and tests, the six EOS plugin entries and the EOS module dependencies; the player state no longer replicates an EOS identity. Connection codes, moderation and blocking by name remain. Rollback: tag `eos-last`.
- Code 04d29c4, UE 5.8.4, one PC: fpsEditor and fps builds succeeded; RIXE automation 43/43; CompileAllBlueprints 0 errors.
- Loopback network tests on the same code: `net_moderation_test.py` passed (kick, ban, moderator, bans kept after restart); a connection code was created by a listen host and a second process joined with it.
- Not verified: two machines, voice chat, packaged build without the EOS plugins.

## 144. Default graphics preset back within the GPU budget (13 December 2026, issue 251)

**Cause:** the prototype `BP_RixeGameInstance` forced Lumen off; the graphics subsystem re-enables it because Équilibré used GI and reflections at level 2, and it also forced 100 % 3D resolution (the larger share).

**Method:** packaged Development build `pub-52d02a5`, `Lvl_ArenaShooter` listen host, 20 pawns, 1920x1080, i5-4670K / GTX 1070, `Tools/perf_baseline.py --teams 10 --seconds 60`, preset values applied with `--exec` overrides (not a rebuilt package). One run per line.

| Setting | avg FPS | 1 % low | frame p95 ms | game thread ms | GPU ms |
|---|---|---|---|---|---|
| no Lumen, 100 % | 42.3 | 38.5 | 24.46 | 11.17 | 22.91 |
| no Lumen, 75 % | 55.4 | 39.4 | 19.16 | 12.71 | 17.33 |
| new Équilibré (also AA 1, shadows 1) | 70.2 | 38.5 | 16.1 | 12.8 | 13.43 |
| new Performance (all groups 1, textures 2, 75 %) | 69.4 | 42.1 | 17.85 | 14.19 | 13.25 |

**Change:** Équilibré = view 2, AA 1, shadows 1, GI 1, reflections 1, post 2, textures 2, effects 2, foliage 2, shading 2, landscape 2, 75 %. Performance 90 % -> 75 % so it does not cost more than the default.

**Result:** GPU (<= 14 ms) and frame p95 (<= 16.7 ms) within budget for Équilibré. **Still over budget:** 1 % low (38.5, needs 45) and game thread (12.8 ms, needs 8) - CPU side, not addressed here; issue 251 stays open.

## 152. Map choice in the menu: Arena or Depot (13 December 2026, issue 256)

- Play page: a "Carte" row (Arène / Dépôt), added from C++ (`URixeMenuButtonsSubsystem`); "Héberger" opens the chosen map in listen mode. `WBP_RixeMenu` change: the host `Open Level` node reads its level name from `HostMapName`. Arena stays the default; the choice lasts until the game is closed.
- Loopback host + client on one PC (`-game`, UE 5.8, code of this branch), host started through the menu buttons by a temporary command removed before commit: for each of Depot and Arena, the host listened and the client joined, loaded the same map and had a Blueprint pawn (`BP_...`) in both.
- `Tools/verify.ps1` (code `75b08b5`): editor and game builds OK, Automation `RIXE` 43/43, CompileAllBlueprints 0 errors / 0 warnings / 0 failed to load.
- Not verified: two machines, packaged build, the look of the row on screen.

## 153. Crosshair settings screen (13 December 2026, issue 264)

- Scope: owner request "build the missing interfaces"; spec section 21, issue 264.
- « Réticule » button at the end of the graphics page (added from C++ by `URixeMenuButtonsSubsystem`) opens `SRixeCrosshairPanel`: live preview drawn by the in-game paint function, every existing setting, presets, 3 profiles, reset; Escape or gamepad B closes. No new setting, no asset change.
- Review fixes (`c47976f`): mouse, double-click and keys stay inside the screen, gamepad focus starts on the first control, preview clipped.
- `Tools/verify.ps1` (code `c47976f`, UE 5.8, one PC): editor and game builds OK, Automation `RIXE` 43/43, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load.
- Not verified: on-screen look, mouse and gamepad navigation, packaged build.

## 154. Ally and enemy colours chosen by the player (13 December 2026, issue 263)

- Spec 88, sections 88.1 and 88.2. Graphics page: "Couleurs d'équipe" (added from C++, no asset change): official colours, palettes for deuteranopia, protanopia and tritanopia, or two custom hues, with a preview over three backgrounds. Local only: no network or rules change.
- Custom pairs are checked (CIELAB distance between both colours and against dark, middle and light greys, Machado 2009 simulation). Refused pairs keep the official colours; weak ones show a warning. The thresholds are provisional.
- `Tools/verify.ps1` (code `529ba41`, UE 5.8.4, one PC): editor and game builds OK, Automation `RIXE` 47/47, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load.
- Not done: paint mode (88.3), tracers, radar or map, spectator view; palettes not tried on the maps with a colour-blindness simulation (88.4). Not verified: on-screen look, gamepad navigation, two machines, packaged build.
- Update (15 December 2026, issue 263): on-screen look checked through the Unreal MCP (editor PIE, Arena, UE 5.8.4, one PC, code `c8fa996`). Menu M, Graphismes, «Couleurs d'équipe» opens: five presets (official, deuteranopia, protanopia, tritanopia, custom), allied and enemy hue sliders, preview over three backgrounds, Reset and Back buttons. Not checked: gamepad/mouse navigation, preset effect in the match, maps under a colour-blindness simulation (88.4), two machines, packaged build.

## 155. Loading-screen background chosen by the player (13 December 2026, spec 72)

- Scope: owner request "build the missing interfaces"; spec section 72.
- « Écran de chargement » button on the graphics page opens the panel: choose a PNG or JPEG, preview, veil, zoom, pan, confirm/cancel/remove. Stored under Saved/RixeLocal/, never sent; « Tout effacer » removes it. Shown by MoviePlayer on map loads and by a widget during seamless travel. Limits 20 MiB, 64 to 8192 px, no WebP.
- Tools/verify.ps1 (code 19076d3, same Source tree as the verified 185e25f, one PC, UE 5.8): fpsEditor and fps builds succeeded, Automation RIXE 46/46 success, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load.
- Not verified: on-screen look, actual display during loading, mouse/gamepad navigation, packaged build. Also not verified: that a hosted match keeps running while the file dialog is open. EXIF orientation is not handled.

## 156. Test build 0.1.0-test.3 published (13 December 2026)

**Commit:** main `5471f1d`. **Procedure:** `Tools/release/make_release.ps1` on one PC, output `pub-5471f1d`.

**Results:** packaging successful; private-file check passed; clean start on both maps passed; packaged listen/restart test passed (all flags true, 2 travels, one-PC loopback). `FRAYSHIFT-test-5471f1d-win64.zip`, 434,274,234 bytes, SHA-256 `c98a4df94694679799481615e23a67bec528ac3ff80efbe5a620b2fc7782aa63`. Compared with the test.2 archive: 49 to 48 files, the only removal is the legacy `EOSSDK-Win64-Shipping.dll` (PR #271), nothing added.

**Publication:** pre-release https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.3 (both assets listed with `gh release view`, archive digest matches the local file, download link answers 200). README and website updated (PR #277); the live website shows test.3.

**Not verified:** play between two PCs or over the Internet; a player has not tried the new screens with a mouse; sounds not judged by ear. **Open:** `Tools/release/PLAYER_NOTICE.txt` still mentions Epic Online Services SDK runtime files although no EOS DLL ships.

## 157. Bot "stuck" warnings on Arena (14 December 2026, issue 292)

**Build:** existing local packaged Development build of main `7c604ec`, one PC, `Tools/packaged_listen_restart_test.py --map arena` (loopback, 2 travels): PASSED.

**Observed:** host log 1 `is stuck and failed to move` warning, client log 4; never two for the same character. The host has one too, at the same spot as the client (30 cm into `StaticMeshActor_UAID_F4A475FF15A38E6A02_1934405442`, X -56 Y 1304), so it is not a client-only artefact. Unreal logs at most one such warning per second and character, so these were passing overlaps: no stall of 2 s or more was reproduced.

**Change:** the test now fails (`no_stalled_character`) when a character logs 3 warnings with gaps of 2 s or less. Checked on the two logs above and on synthetic lines; the full packaged run was not repeated with the new check.

**Not verified:** movement judged by eye, longer matches, Depot, separate PCs. Issue 292 stays open.

## 158. Phase 2 — Lumen on the default preset (13 December 2026, #251)

Section 144 measured console overrides. The released test.3 binary actually logs GI 1 and sets `r.Lumen.DiffuseIndirect.Allow=1` on this GTX 1070. UE 5.8 enables diffuse Lumen at GI 1. Balanced and Performance now request GI 0 with reflections 1. This keeps Performance below Balanced in the preset ordering. Custom settings and higher presets are unchanged.

**Reproduction** — Development package `pub-5471f1d`, Arena listen host, 1920×1080 requested, idle local player, median 20 moving pawns. Run `Tools/perf_baseline.py --build <Windows> --teams 10 --warmup 25 --seconds 30 --user-dir <fresh-folder> --exec "r.GPUCsvStatsEnabled 1"`. For the second run use another fresh folder and append `, sg.GlobalIlluminationQuality 0, r.Lumen.DiffuseIndirect.Allow 0` inside the command string. The second switch overrides the prototype's console priority. The tool includes unused startup allowance in measured time.

| Balanced | Measured s | FPS | 1% low | Frame p95 ms | Game thread avg / p95 ms | GPU avg ms |
|---|---:|---:|---:|---:|---:|---:|
| test.3 default | 66.4 | 43.8 | 20.8 | 23.96 | 12.02 / 14.83 | 21.86 |
| test.3 with GI 0 overrides | 67.6 | 60.4 | 43.2 | 17.57 | 11.71 / 14.46 | 15.89 |

One capture per setting. The default capture included a 322 ms hitch, so the low FPS difference cannot be attributed to GI alone. GPU time fell by 5.97 ms but remains above 14 ms. Frame p95, 1% low and game thread still miss section 53 targets. These runs do not measure a rebuilt package or the Performance preset. Recheck both on a fresh package, including lighting on both maps. Issue #251 and phase 2 remain open.

The code change itself reached `main` with #297; #281 now only records this measurement.

## 159. Phase 2 — fresh-package measurement of the default preset (14 December 2026, #251)

**Build:** local Win64 Development package `surface-7c604ec` (`Source/`, `Content/`, `Config/` identical to main `5273cd3`), UE 5.8, i5-4670K / GTX 1070, one PC. Fresh profile per run; the log reports Équilibré as the first-start default.

**Procedure:** `Tools/perf_baseline.py --map <map> --teams 10 --warmup 25 --seconds 60 --exec "r.GPUCsvStatsEnabled 1"`, 1920x1080, listen host, median 20 moving pawns, three runs per map. Raw data: `D:\RIXE_Builds\perf-7c604ec-1214` (local only).

| Median of 3 runs | FPS avg | 1% low (>= 45) | Frame p95 ms (<= 16.7) | Game thread avg / p95 ms (<= 8 / 10) | GPU avg ms (<= 14) |
|---|---:|---:|---:|---:|---:|
| Arena | 54.3 | 41.7 | 19.35 | 11.38 / 13.74 | 17.70 |
| Depot | 78.9 | 47.7 | 15.88 | 12.18 / 16.04 | 11.39 |

Frames above 50 ms: 1 in Arena runs 1 and 3, none elsewhere.

**Result:** Depot meets the frame, 1% low and GPU budgets. Arena misses all of them (GPU bound: render thread and GPU about 18 ms). The game thread misses on both maps. Phase 2 and #251 stay open.

**Not verified:** Performance preset, lighting by eye, a remote client, other hardware, reference-commit comparison, screenshots.

## 160. Phase 2 — temporal AA on the low anti-aliasing levels (14 December 2026, #251)

**Change:** the graphics presets now set `r.AntiAliasingMethod`: anti-aliasing level 0-1 (Ultra performance to Équilibré) uses temporal AA (2), higher levels keep TSR (4). The prototype sets the CVar from the console, so it is written at the existing priority.

**Cause:** per-pass GPU stats on Arena showed TSR at 4.5 ms (Depot 4.9 ms). Cheaper clouds and shadows added nothing once TSR was replaced.

**Build:** package `dev-taa2` (main `a528009` plus this change), same PC and procedure as section 159, three runs per map.

| Median of 3 runs | FPS avg | 1% low (>= 45) | Frame p95 ms (<= 16.7) | Game thread avg / p95 ms (<= 8 / 10) | GPU avg ms (<= 14) |
|---|---:|---:|---:|---:|---:|
| Arena | 73.1 | 45.2 | 16.93 | 12.94 / 17.26 | 12.53 |
| Depot | 81.8 | 51.3 | 15.00 | 12.00 / 15.01 | 6.96 |

No frame above 50 ms. `Tools/verify.ps1`: editor and game builds succeeded, RIXE automation 47/47, `CompileAllBlueprints` 0 errors and 0 warnings.

**Result:** Arena now meets GPU and 1% low; frame p95 is still 0.23 ms over budget (runs 17.61 / 16.93 / 15.61). Game thread stays over budget on both maps. #251 stays open.

**Image:** one Arena screenshot per method at the same spot looks nearly identical at rest. Motion ghosting and fine-detail shimmer: **not verified**. Also not verified: remote client, other hardware.

## 161. Phase 2 — paired performance measurements (15 December 2026, #251)

**Scope.** Spec 8, 12.2 item 2.6, 22.9 and 30.1. Tool commit `8c47dcb` on top of `34ca7cf`. No runtime or preset changes.

**Reproduction.** A synthetic CSV with 200 frames, alternating a 12 ms game thread sample and an empty cell, produced a false 6 ms average on `34ca7cf`. The updated reader reports the 100 missing samples and omits the incomplete timing. This does not establish that any earlier real capture had gaps.

**Procedure.** [The paired runner](docs/PHASE2_BENCHMARK.md) collects three runs per package with separate profiles and checks the requested case against host logs and movement ticks. It reports per-run data and median differences. Re-capture both builds with the same test-only score limit.

**Checked locally.** Linux, Python 3.12.14. `python Tools/split_spec.py check` and `python Tools/validate_project.py` passed. `python -m unittest discover -s Tools` passed 29 tests including 22 performance tests. `python -m unittest discover -s Tools/release` passed 18. An additional local simulation exercised both maps and both presets with 24 synthetic child processes and simulated Windows task commands.

**Not run / not verified.** No Win64 or Unreal runtime here. Actual engine logs, gameplay, image quality, performance and the cause of the residual game-thread cost need packaged trials on the reference PC. Section 160 remains the latest real measurement. Phase 2 and #251 remain open.

## 162. Phase 2 — early client exit, retained evidence and night run (16 December 2026, #296)

**Retained local evidence, 15 December, `dev-taa2`.** After the failed cold sequence and the standalone retry recorded on #296, a second sequence (`seq2`, 15:41-15:47 local) finished 2 of 2 seamless travels on host and client, on Arena and on Depot, with no early exit. Its check summary was not retained and the editor state is unknown. In the two failed runs the client exited with code 1, its log stops without an exit sequence, and a query of the Windows Application and System logs for that window found no matching crash, display or resource event.

**16 December, `dev-taa2`, editor closed, 640x360, test-only `t.MaxFPS=30`, BelowNormal.** Arena then Depot: **not usable**. Both processes exited with code 0 after `UGameEngine::Tick.ViewportClosed`, meaning their windows were closed; the run does not reproduce or rule out #296. Not repeated.

**State.** Cause still unproven; #296 and phase 2 stay open. Next: rerun the cold sequence when nobody is using the PC.

**Handoff.** Open and not merged by this session: #305 and draft #310 (other agents). Worktree `.claude/worktrees/festive-almeida-ca1965` holds uncommitted `Content/` changes, left untouched.

## 163. Phase 2 — HUD team label follows the chosen team colours (16 December 2026, #263)

**Change.** `TxtTeam`, `LblRed` and `LblBlue` of `WBP_RixeHUD` are tinted from C++ with the chosen team colours; the asset is unchanged.

**Not verified.** No on-screen check of the tinted HUD. Build, automation and Blueprint results are recorded in the pull request. #263 stays open.

## 164. Phase 2/3 — team colours seen on screen, XP checked, save stall removed (16 December 2026, #263, #255)

**#263, editor PIE, two clients on Arena with bots.** Official colours: red and blue HUD headings and team labels. Protanopia selected on client 2 applied live to client 2 only (ally blue, enemy yellow on headings, team label, enemy character and bars); client 1 kept the official colours; returning to the official preset restored red and blue. The words "ROUGE" and "BLEU" still name the teams whatever the preset. The team label sits tight under the score box in a small window (cosmetic). Not checked: gamepad navigation, map colours under colour blindness, two machines, packaged build.

**#255.** Editor PIE, with the server `RixeKills` counter set by hand (not real shots): 1 gave 10 XP and 100 gave 1000 XP in `Career.txt`. The level on the "Mes données" screen was not checked. Test career files were moved out of the profile folder afterwards.

**Save stall.** Each elimination caused two full career saves on the game thread. A script repeating the same disk steps on the project drive (hard disk, 30 samples) measured a median of 122 ms per elimination (maximum 155 ms); this is an emulation, not an in-game measurement. One save per report now runs on a worker thread, and every other use of the career waits for it. Build, `RIXE` automation (47/47) and `CompileAllBlueprints` passed on UE 5.8.4. The frame time in game after the change was not measured.

**#296.** Not rerun: an Unreal editor this session did not start was open, so the cold condition could not be met. Cause still unproven.

## 165. Phase 2 — early client exit rerun with no editor open (16 December 2026, #296)

**Procedure.** `dev-taa2` packaged build, this PC, host plus loopback client, 640x360, two restarts per run, no editor open (the owner's was closed first). NVIDIA driver 582.78.

| Run | Result |
|---|---|
| Arena, first run of the series | **Failed**: client exited with code 1 about 15 to 20 s after launch |
| Depot, run 1 | Passed |
| Depot, run 2 (same command) | All game checks true; reported failed because the client had not left 5 s after `taskkill` |
| Arena x4, client with `-forcelogflush` | Passed 4/4 |

**The failure.** The host stayed up. The client log stops after a normal report line, shortly after a burst of pipeline-state compilations (`PSOPrecacheState: Missed`; passing runs log about as many). No fatal line, no dump, and no crash, display-driver or memory event in the Windows System and Application logs. At least 8.6 GB of RAM and 6 GB of commit stayed free.

**What this shows.** The exit happens with no editor open and on Arena too, so neither the editor nor Depot explains it. It was seen on the first run of the series only, which fits a cold-start effect but does not prove it: `-forcelogflush` also changes timing. Cause still unproven; #296 and phase 2 stay open.

**Test script.** New `--client-args` option for diagnostic switches; the wait after `taskkill` is now 30 s instead of 5 s. **Not run:** a cold rerun after a reboot, two machines.

## 166. Phase 2/3 — audio, team colour panel and weapon detail per graphics level (16 December 2026)

**Code audit, owner request.** Most of `Source/fps/Private` was read; `RixeSafetySubsystem`, the bug report files, part of `RixeLocalProfileSubsystem` and the Blueprints were not. Fixed: synthesised sounds were rebuilt on every request; the kill-feed scan ran every frame (now 5 times a second); audio and team colour state kept entries for actors that were gone; the team colour panel did not come back after a level change.

**Graphics presets.** All six presets (Ultra performance, Performance, Balanced, High, Very high, Ultra) have values and tests. Each one now also chooses the level of detail of the weapon models through `r.StaticMesh.MinLodQualityLevel`. The current weapon models have one level only, so nothing changes on screen until the new models land.

**Evidence, code commit `32af5de`, UE 5.8.4, one PC.** `fpsEditor` and `fps` builds succeeded, `RIXE` automation 48/48, `CompileAllBlueprints` 0 errors and 0 warnings. **Not run:** frame time before and after, the six presets on screen, multi-client (no network code changed).

## 167. Phase 3 — detailed base weapons, one model per graphics level (16 December 2026)

**Owner request.** Base weapons must already look good below Ultra, and weapon quality must follow the chosen graphics preset.

**Done.** The 28 weapon, iron sight and attachment meshes (Series 1 included) were rebuilt with Blender scripts. Each has five models, chosen by the preset: Ultra, High and Very high, Balanced, Performance, Ultra performance. Triangle counts and rebuild steps: `docs/ARSENAL_SERIE1.md`. New shared material `M_RixeWeapon` with its own grain texture; the run-time material swap in `RixeMenuButtons` is gone. `NearClipPlane` went from 5 to 2 cm because the rear of the weapon was cut while aiming.

**Bug fixed.** The ammunition counter stayed hidden until the first shot. It now gets the held weapon's values when it appears.

**Evidence, code commit `8160bae`, UE 5.8.4, one PC.** `fpsEditor` and `fps` builds succeeded, `RIXE` automation 48/48, `CompileAllBlueprints` 0 errors and 0 warnings. In the shooting range: the eight stock weapons seen from the hip and while aiming, sights aligned and scopes clear; red dot, 2x scope and skins 3 to 5 on some weapons. Depot with bots for about 120 s: normal fights and respawns. Loopback `Tools/net_moderation_test.py`: passed.

Average frames per second, shooting range, 1600x900, editor build in game mode:

| Ultra performance | Performance | Balanced | High | Very high | Ultra |
|---|---|---|---|---|---|
| 141.6 | 130.6 | 102.6 | 54.0 | 44.4 | 24.3 |

**Provenance.** The asset manifest was updated on 16 Dec 2026 with the owner's agreement, by a script the owner ran (43 entries updated, 2 added pending owner verification); `Tools/validate_project.py` then passed, generator smoke tests skipped locally. The totals in `ASSET_PROVENANCE_AUDIT.md` are not updated. **Not run:** frame rate with the old models for comparison, Series 1 models and the arsenal preview on screen, the counter after a respawn or weapon swap, two machines, packaged build.

## 168. Phase 2/3 — fixes for the eleven priority items of the global audit (16 December 2026)

**Owner request.** Fix the eleven priority items of the 16 December audit. Its 35 minor items are not part of this work.

**Privacy.** Voice chat is off: every voice packet carried "<PC name>-<Windows login id>", relayed by the host, against `DECISIONS_ZERO_DATA_2026-12-06.md`. The online session the menu opened answered local network queries with the same text; it is now closed as soon as it is created. Both were read in the engine code, not captured on a network.

**Fair play.** Packaged builds no longer open the console or run the engine's debug keys (F1 wireframe and others). Limit: `-ExecCmds` still works in a Development build; only a Shipping build closes it (#257).

**Matches.** A host who shows a connection code has a private game until hosting stops: an address alone is refused. The match clock waits for the first ready player while nobody is loading, 20 s at most.

**Saves.** A failed save is reported instead of passing for a success, a damaged graphics file is set aside and its backup used, and encrypted backups no longer run on the game thread. The tests use their own files.

**Other.** Blueprint variable lookups are cached, the anti-aliasing menu row whose choice did not hold is hidden, two map names have their accents, and `Tools/validate_project.py` refuses text files that are not UTF-8.

**Evidence, code commit `86dc75b`, UE 5.8.4, one PC.** `fpsEditor` and `fps` builds succeeded, `RIXE` automation 54/54, `CompileAllBlueprints` 0 errors and 0 warnings. Local packaged Development build, loopback, all passed: `net_private_game_test.py` (new), `net_name_test.py` (host and three clients), `packaged_late_join_test.py`, `match_rules_test.py` (time and score), `packaged_listen_restart_test.py` (Arena, two restarts). With the editor binary: `net_moderation_test.py`. The packaged logs examined say the voice interface is disabled by config.

**Not run:** two machines or Internet, a `test.8` player on a new host (the engine code says pressing V disconnects them), the closed console and debug keys by hand in the packaged build, the frame-time gain of the lookup cache. The 8 ms game-thread budget of section 160 is still not shown to be met.

## 169. Phase 2 — v0.1.0-test.9 pre-release and early client exit frequency (16 December 2026, #296)

**Release.** Owner-approved Development pre-release built from `c01a10d`: 468,340,777 bytes, SHA-256 `0396779e98bc77739a888a9f36731257abdc13fb7965218df209a47f77a25044`. The public ZIP was downloaded back and has the same hash.

**Evidence on this exact build, one PC, loopback.** Passed: `make_release.ps1` (clean start and two restarts on Arena and Depot), `check_windows_zip.py`, licence check of 266 cooked packages, `net_private_game_test.py`, `net_name_test.py`, `match_rules_test.py` (time and score).

**#296, client that closes by itself soon after joining** (exit code 1, host stays up, no fatal line):

| Test on Arena | test.8 | test.9 |
|---|---:|---:|
| `packaged_late_join_test.py` | 0 of 6 | 3 of 12 |
| 20 s joins, builds alternated | 3 of 30 | 2 of 30 |

The defect is already in test.8, so test.9 did not introduce it. The samples are too small to compare the rates. It is not limited to the first join of a series. One test.8 join was never welcomed, and one test.8 late-join run failed on a script warning ("Accessed None") during a map change; neither was investigated. Cause of #296 still unproven.

**Not run:** two machines or Internet, a test.8 player on a test.9 host.

## 170. Phase 2 — game thread cost of a 20-pawn match (16 December 2026, #251)

**Goal:** game thread at most 8 ms on average and 10 ms at p95 on Arena and Depot (`docs/PHASE2_BENCHMARK.md`), with no change to gameplay, hits, bots, replication or visuals.

**Changed** (C++ and one setting, no asset):

- `URixeFrameCostSubsystem`, bullets: both bullet meshes were navigation obstacles, so on Depot (dynamic navmesh) every shot rebuilt the tiles it crossed. One Depot run logged 23,552 such requests, all from bullets. They no longer affect navigation; their collision is untouched. Arena never had this (0 requests).
- `URixeFrameCostSubsystem`, weapons: the hidden skeletal meshes under the RIXE weapon models stop ticking. They have no animation, so each tick wrote the same pose again. Muzzle sockets still follow the hand.
- `P.Chaos.SyncKinematicOnGameThread=0` (`Config/DefaultEngine.ini`): animated bodies are placed by the game, so their position is no longer copied back from physics every frame. Ragdolls are simulated and still copied.

**Build and procedure:** game target Win64 Development of `3e9f900` plus this change, UE 5.8.4, reference PC (i5-4670K, GTX 1070, 16 GB). Before = published test.9 package (`c01a10d`, same `Source`, `Content` and `Config` as `3e9f900`). After = the same package with the new `fps.exe`; its pak was not cooked again, so the setting was given on the console. `Tools/perf_baseline.py` as in section 159 (10 per team, 25 s warm-up, 60 s), before and after alternated in the same session.

| Median of 3 runs | FPS avg | 1% low (>= 45) | Frame p95 ms (<= 16.7) | Game thread avg / p95 ms (<= 8 / 10) | GPU avg ms (<= 14) |
|---|---:|---:|---:|---:|---:|
| Arena, before | 69.6 | 45.5 | 17.10 | 12.64 / 17.28 | 13.65 |
| Arena, after | 75.2 | 46.4 | 14.81 | 11.58 / 14.06 | 12.48 |
| Depot, before | 81.5 | 45.7 | 15.02 | 11.82 / 14.25 | 6.81 |
| Depot, after | 88.0 | 52.3 | 13.52 | 11.13 / 13.32 | 6.90 |

Game thread average per run, ms: Arena 11.72 / 12.64 / 14.14 before, 11.58 / 11.10 / 11.60 after; Depot 11.98 / 11.82 / 11.65 before, 11.51 / 10.85 / 11.13 after. Every "after" average is below every "before" average of its map, but run-to-run noise (up to 2.4 ms on Arena before) is as large as the gain. One frame above 50 ms in Depot run 1 before, Depot run 1 after and Arena run 1 after (the last two have 1% lows of 36.3 and 40.9).

**Result:** the game thread target is **not met**. The median average falls by 1.06 ms on Arena and 0.69 ms on Depot. Frame p95, 1% low and GPU medians are within budget on both maps. #251 stays open.

**Where the time goes** (CSV, exclusive game thread ms, mean of the 3 runs, before / after):

| System | Arena | Depot |
|---|---:|---:|
| Wait for the physics step | 2.55 / 2.46 | 2.54 / 2.51 |
| Animation | 2.60 / 2.33 | 2.40 / 2.37 |
| Character movement | 1.81 / 1.65 | 1.65 / 1.63 |
| Actor, Blueprint and StateTree ticks | 1.79 / 1.63 | 1.52 / 1.57 |
| Other waits on worker and render threads | 1.38 / 2.20 | 0.51 / 0.36 |
| HUD and UMG | 0.71 / 0.66 | 0.58 / 0.62 |
| Copy back from physics | 0.71 / 0.22 | 0.60 / 0.19 |
| Physics, other | 0.35 / 0.33 | 0.34 / 0.33 |
| End-of-frame updates | 0.29 / 0.30 | 0.28 / 0.27 |
| Bot perception | 0.18 / 0.18 | 0.16 / 0.16 |
| Navigation rebuild | not listed | 0.15 / 0.01 |

The copy back (about 0.4 to 0.5 ms) and the navigation rebuild (0.14 ms) are clearly attributable to the changes. The other differences are within noise.

**What remains, and why it stays.** Waits alone take about 3 ms on Depot and 4.7 on Arena, and the rest is spread over several systems. An Unreal Insights trace of Depot shows the largest single item: moving about 860 animated collision bodies to each pose, about 1,500 updates per frame (2.4 ms with tracing on). Part of it is the bodies of the first-person arms, present on every pawn and invisible to others. They stick out of the capsule and stop bullets, so removing them would change hit registration: **not done, owner decision**. Also not done because they would change behaviour or visuals: slower animation or bot updates, asynchronous physics.

**Checks on this change** (one PC, 16 December 2026):

- `Tools/verify.ps1` passed: `fpsEditor` and `fps` (game) build, `RIXE` automation tests 57 of 57, `CompileAllBlueprints` 0 errors and 0 warnings.
- `Tools/match_rules_test.py --case score` passed with the new `fps.exe` (packaged host and client on loopback, setting left at the engine default): red 10, blue 4, every death on the scoreboard, same scoreboard on the client, no error.
- Depot after the change: 0 navmesh rebuild requests with 43 bot deaths.
- Bot kills per run are comparable: Arena 88 / 89 / 89 before, 84 / 90 / 94 after; Depot 81 / 86 / 85 before, 83 / 78 / 81 after. No script error in any of the 12 runs.

**Limits:**

- Depot bots no longer react to the short-lived holes bullets cut in the navmesh. This is how Arena always worked; kills are the only bot measure compared.
- All 12 runs, published build included, ended with exit code 777003: the crash monitor process failed at shutdown, the game log closed cleanly. It cut the last line of the captures, which was removed; the 60 s windows are complete.
- Development build only: the installed engine has no Test configuration, so the figures include development overhead. Host only, one PC.

**Not run:** a newly cooked package reading the setting from the ini (it was measured from the console; the automation test only checks the editor reads it), a host and client match with the setting at 0, two machines or Internet.

## 171. Phase 5 — XP after real packaged matches (17 December 2026, #255)

**Procedure:** `Tools/match_rules_test.py --build D:/RIXE_Builds/pub-c01a10d/Windows --case score --score-limit 10 --tag xp255` (published test.9 package, `c01a10d`, UE 5.8.4, one PC, loopback host with bots plus one idle client, `-nullrhi`). Test PASSED (red 10, blue 9, all five checks true). The idle client's `Saved/RixeLocal/Career.txt` was rewritten by this run (timestamp).

**Result:** the file holds `matches_played 60, wins 25, losses 33, draws 2, kills 0, deaths 5, xp 7250`. This is the sum of this run and earlier test runs in the same folder. It matches the approved values exactly: 60 x 100 + 25 x 50 + 0 x 10 = 7250, so the level would be 1 + 7250 / 1000 = 8. Finished-match and win XP therefore work in packaged matches, with the career saved on the client.

**Not verified:** the XP of one run alone (the file is cumulative); kill XP from real shots (the client was idle; kills were only checked in the editor with a hand-set counter, section 164); the level shown on the "Mes données" screen; two machines. #255 stays open for kill XP and the level display.

## 172. Phase 6 — read-only security and anti-cheat review of main (17 December 2026)

**Procedure:** two read-only reviews of `2fab8a8` (security auditor, anti-cheat red team), C++ and config only, after section 168. No code was run and nothing was changed. Blueprint graphs could not be read, so Blueprint-side checks (fire rate, ammo, damage, pickups, chat) were not re-verified.

**Findings, none fixed yet (each needs its own approved change):**

| # | Severity | Finding | Where |
|---|---|---|---|
| 1 | medium, confirmed | A kicked guest of a private game rejoins at once with the same key and seat: the connect gate lets any known seat back in and kick never removes it. Only `/ban` holds. | `RixeConnectCode.cpp:278`, `RixeModeration.cpp:250-323` |
| 2 | medium, confirmed | One admitted guest can share key and seat; each copy counts as a reconnection, so it bypasses the use limit, revoke and expiry (only MaxPlayers=12 limits it). | `RixeConnectCode.cpp:278` |
| 3 | medium, confirmed | Persistent bans store a salted HMAC of the IP with the salt on the same line; 2^32 IPv4 values make it reversible. Conflicts with the zero-data rule (`DECISIONS_ZERO_DATA_2026-12-06.md`). | `RixeModeration.cpp:396-421` |
| 4 | medium, plausible | Wallhack data: every pawn is relevant to every client; no `IsNetRelevantFor` override. Blueprint defaults not read. | `RixeCharacter.h:57` |
| 5 | medium, plausible | No server-side recoil: a client that skips the camera kick gets a steady spray. Blueprint side not read. | `AUDIT_PHASE2_COMBAT_AUTHORITY.md` S8 |
| 6 | medium, plausible | Weapon pickup event `EventAddWeaponClass` documented as not server-only; not traced. | `UNREAL.md:79` |
| 7 | low | Imported `.sav` sections are only checked for the `GVAS` header, not the expected save class. | `RixeLocalProfileSubsystem.cpp:47` |
| 8 | low | Permanent platform id replaced by a session id only for the NULL platform (NULL today). | `RixeLocalPlayer.cpp:22` |
| 9 | low | No size limit on the restore file or a pasted import code (local denial of service only). | `RixeLocalProfileSubsystem.cpp:1504` |
| 10 | low | Look-alike Unicode names can impersonate a player for `/kick` and `/ban`. | `RixePlayerState.cpp:111-127` |
| 11 | low | IP bans are best effort (new address, shared NAT). | `RixeModeration.cpp:260,339` |

**Checked and sound:** server RPCs for interact and moderator kick (rate, alive, match state, reach, line of sight, moderator right on the server); movement time-discrepancy detection on; sprint, ADS, slide and mantle decided by the server; match clock and kill credit server-only; RIXE2 decrypt (MAC before decrypt, constant-time compare); name cleaning and rename rate limit; chat commands run only from the local HUD.

**Limits:** read-only, one pass, not a penetration test. Findings 4 to 6 depend on Blueprint graphs that were not read. Nothing here was exploited or reproduced.

**Next:** findings 1 and 2 are small and testable (`RixeConnectCodeTests.cpp`, `Tools/net_moderation_test.py`); finding 3 needs an owner decision on whether any ban may survive a restart.

## 173. Phase 6 — Shipping package of `2fab8a8` (17 December 2026, #257)

**Procedure:** `RunUAT BuildCookRun -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -archive` from a detached checkout of `2fab8a8` (UE 5.8, one PC, HDD). Output `D:/RIXE_Builds/ship-2fab8a8/Windows` (747 MB), exit code 0. Local only, not published.

**Result:**
- The Shipping executable `fps-Win64-Shipping.exe` compiled and the package cooked and staged without error.
- Content check on the staged manifests: no `EOSSDK` dll, no `*secret*`, `.env`, `.pem`, `.pfx`, `.p12`, `*.eos.json` or `User*.ini` file. Two engine settings templates (`BaseGameUserSettings.ini`, `EditorPerProjectUserSettings.ini`) match a loose pattern and are stock engine files. The package contains `fps-Win64-Shipping.pdb`; `Tools/release/make_release.ps1` excludes `*.pdb`, so a release zip would not.
- Started the root `fps.exe` launcher on the development PC with a window: it reached a running bot match in `Lvl_ArenaShooter` (HUD, score 20 to 23, 9:02 left, objective 100) and stayed up, checked by one screenshot.

**Not verified:**
- A Windows Sandbox clean-system run: the Windows Sandbox feature is no longer installed on this PC (`WindowsSandbox.exe` missing), so no clean system was available. This is the open part of #257.
- `Tools/match_rules_test.py` cannot drive a Shipping build (it needs `-log` files and `-ExecCmds`, which Shipping removes). No host and client match, no Career/XP check, no network test, no packaged restart test on Shipping.
- No performance measure of Shipping. One PC, one start.

## 174. Phase 6 — private-game seat fix: findings 1 and 2 of section 172 (17 December 2026)

**Change (owner approved the fix on 17 December 2026):** `FRixeConnectGate` now treats one seat as one player.
- Finding 1 (kicked guest rejoins): kick, moderator kick and ban all end in `RixeModeration::Remove`, which now calls `URixePrivateCodeSubsystem::RefuseSeat`. The seat is refused with `RIXE_CODE_KICKED` until hosting stops (`Reset()`). A kicked seat still counts as a use, so `MaxUses` bounds seat swapping.
- Finding 2 (seat shared by several copies): `ARixeGameSession::PostLogin` binds the seat to its `UNetConnection` (`BindSeat`, from `RequestURL`). A second login with the same key and seat is refused with `RIXE_CODE_INUSE` while that connection is open. Once the connection is closed or gone, the same seat may reconnect, as before.
- Player messages (French): kicked, and "code already used by a connected player".

**Evidence** (code `ae46d33` + this change, UE 5.8.4, one PC, HDD):
- `Tools/verify.ps1`: fpsEditor and fps builds succeeded; `RIXE` automation tests 57/57 (`RIXE.ConnectCode.HostAdmission` now covers in-use, kicked, dropped-connection reconnection); `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- New `Tools/net_gate_test.py` (editor binary, loopback host and client): a guest joins with the connection code, is kicked, joins again with the same code and seat and is refused with `RIXE_CODE_KICKED`; the host ends with one player. The first run FAILED (the guest came back): `UNetConnection::RequestURL` starts with the map path, so `ParseOption` found no seat and `BindSeat` never bound it. Fixed by passing the options from the first `?`; second run PASSED.
- `Tools/net_moderation_test.py` re-run as a regression check of `Remove`: PASSED (kick, ban, moderator kick, ban kept after restart).

**Not verified:** the same seat used by two live connections at once is covered by the unit test only (no network test with two clients on one seat); one PC on loopback, no second machine or Internet test; Shipping build not re-packaged; findings 3 to 11 of section 172 are untouched.

## 175. Phase 6 — save import hardening: findings 7 and 9 of section 172 (18 December 2026)

**Change (code only):** imported profile data is now checked before it touches disk.
- Finding 7 (imported `.sav` only checked for the `GVAS` tag): `RixeSaveFile::ReadSaveClassName` parses the save header with bounds checks and no object creation. `IsUsableSection` accepts a section only if the class named in the header is the expected one (`URixeCrosshairSave`, `URixeSoundPrefs`, `URixeColourPrefs`; for `reglages`, `BP_RixeSaveSettings_C` or the class of the existing local file). Otherwise the section is ignored with a note and nothing is written. This stops `LoadGameFromMemory` from instantiating an arbitrary class named by an imported file.
- Finding 9 (no size limit): pasted import codes over 2 M characters, encrypted codes over 3 M characters and backup files over 4 MB are refused before parsing, with "Rien n'a été changé."

**Evidence** (code `3a2eeb6` + this change, UE 5.8.4, one PC, HDD):
- `Tools/verify.ps1`: fpsEditor and fps builds succeeded; `RIXE` automation tests 63/63. `RIXE.LocalProfile.CompleteExport` now plants real save bytes and adds a wrong-class case (crosshair bytes in `RixeSounds.sav` are ignored, the rest restored). New `RIXE.LocalProfile.SaveHeaderAndSizeLimits` covers the header reader (real save, truncations, mutation fuzz, text and empty input) and the two size limits.
- `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load (first run, same product code; the re-run after test-only fixes used `-SkipBlueprints`).

**Not verified:** the `reglages` class path relies on `BP_RixeSaveSettings_C` or the local file's class; imports from older engine versions untested; no packaged build, no second machine; findings 3 to 6, 8, 10 and 11 of section 172 are untouched.

## 176. Phase 6 — Gun Game match end and standings (#262) (18 December 2026)

**Change (code only, still behind `?GunGame`):**
- The Gun Game director ends the match once the tick of the winning kill is over (another last-weapon kill in the same tick makes a draw), and at time up on the standings (best step, then most eliminations) after refreshing presence, so a player who has left cannot win on time.
- `ARixeGameState::EndMatch(Result)` is now the single match end (team time up and Gun Game); `WinningTeam` 4 = one player won a free-for-all; restart after 6 s as before.
- Replicated `bGunGame`, `GunGameStandings`, `GunGameWinners`; `GunGameEndText` (winner name kept as written, #172) and `FreeForAllResultFor` for the HUD and the end sound. In Gun Game the team score limit is out of reach and the team objective hidden; career stats and XP skip the match (decision record: mode stats kept apart).

**Evidence** (code `6b9b8b0`, UE 5.8.4, one PC, HDD):
- `Tools/verify.ps1`: fpsEditor and fps builds succeeded; `RIXE` automation tests 66/66, including the new `RIXE.GunGame.Standings` and `RIXE.GunGame.End`.
- `CompileAllBlueprints`: 0 errors, 0 warnings, 0 failed to load.
- Adversarial read-only review of `257bb3f` (2 reviewers, 2 verifiers): one confirmed defect (stale presence at time up), fixed in `6b9b8b0`.

**Not verified:** no multi-client test (new replicated properties), so the PR stays open for the owner; the team time-up refactor was not observed in a live match; no packaged build. Remaining for #262: weapon swap per step, free-for-all teams, spawns and friendly fire, HUD end banner and mode menu (Blueprint/visual, Codex); separate Gun Game stats storage; the Blueprint team scores still count kills.

## 177. Phase 5 — kill XP and level screen in a packaged build (#255) (18 December 2026)

**Change (test tooling only, not compiled in Shipping; game rules untouched):**
- `rixe.test.aim [S]`: turns to the nearest visible living enemy and clicks through Enhanced Input's forced-key command, so eliminations go through the normal fire input and server path. Logs server kills next to the career counters. Compiled only with `-ProjectDefine:RIXE_TEST_AIM=1`, because the published pre-releases are Development builds and would otherwise give players an automatic aim.
- `rixe.test.datapage M [PATH]`: after M finished matches, opens « Mes données », logs its level text, takes a screenshot, closes it.
- `Tools/packaged_kill_xp_test.py`: packaged listen host + loopback client with empty profiles; compares kills credited by the server with the career in each match, the XP formula, and the level shown.

**Evidence** (C++ `25114e7`, test script `2e6f3c4`, UE 5.8.4, Win64 Development package, one PC, score limit 20 through the test override, bots present):
- `Tools/verify.ps1`: fpsEditor and fps builds succeeded; `RIXE` automation tests 66/66; `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- `BuildCookRun` succeeded (32 min). Three runs of the final script, all checks passed, no network failure, Blueprint runtime error or `Accessed None`:

| Run | Host career | Client career |
|---|---|---|
| Arena, 1 match | 12 kills, 1 win: 270 XP, level 1 | 1 kill, 1 loss: 110 XP, level 1 |
| Depot, 1 match | 17 kills, 1 win: 320 XP, level 1 | 6 kills, 1 loss: 160 XP, level 1 |
| Arena, 5 matches | 74 kills, 5 wins: 1490 XP, **level 2**, 510 XP to the next | 29 kills, 5 losses: 790 XP, level 1 |

- XP always equals 10 x kills + 100 x matches + 50 x wins. Career kills rise by the same number as the server-credited kills in every match, across seamless restarts (no double count, no loss).
- « Mes données » shows the matching level, XP and remaining XP (screenshots checked).
- Aim command left out by default (`12e85c7`; the three runs above predate this guard): `Tools/verify.ps1` gives the same results. In a normal Development package `fps.exe` does not contain `rixe.test.aim`, and the test script fails as expected (no shot fired). In a package built with the define, one Arena match passes: host 16 kills, 310 XP; client 4 kills, 140 XP. Both packages reused the cooked content of `25114e7`.

**Not verified:** two machines or the Internet; a full-length match at the normal score limit; a Shipping build (the test commands are not in it). Aim is automated, so this says nothing about weapon feel.

## 178. Phase 5 — Gun Game: bot kills and match restart (#262) (18 December 2026)

**Change:**
- A player killed by a bot no longer loses a Gun Game step: it was counted as a suicide. It now changes no step (`FRixeGunGameNames::CauseOf`). The decision record does not mention bots; a suicide is the player's own death, so a bot kill is not one.
- `Tools/match_rules_test.py --case gungame`: listen host with `?GunGame` + loopback client, match ended at time up, then the next match must be a Gun Game too. No code fix was needed for the restart: the server travel keeps the option.

**Evidence** (code `3822be5`, UE 5.8.4, one PC):
- `Tools/verify.ps1`: fpsEditor and fps builds succeeded; `RIXE` automation tests 66/66 (4 new checks in `RIXE.GunGame.Director`); `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- `--case gungame --time-limit 60`: passed. Time up gives a draw between the two players, the match restarts, "Gun Game on: 8 steps" in both matches, the client follows without reconnecting, no error in the logs.
- `--case time --time-limit 60` (team match, regression): passed, red 18, blue 22, blue wins, restart followed by the client.

**Not verified:** a bot kill in a live Gun Game (unit test only, none happened to a player during the run); two machines or the Internet; a packaged build.

## 179. Phase 5 — Gun Game: free-for-all, weapon of the kill, rename (#262) (18 December 2026)

**Change:**
- Free-for-all: the director gives each player's pawn its own team number (10 and up) through the Blueprint `Set Team`. Damage, kill credit and colours keep their existing same-team rules. Bots and controllers keep 0/1.
- Scoreboard in Gun Game: one panel « CHACUN POUR SOI » with everybody, no team score.
- **Defect fixed (already on `main`):** the weapon of a live kill was read as `None`, so nobody could climb. A projectile is owned by the pawn, not by the weapon; the director now records the weapon held when the projectile is spawned.
- **Defect fixed (already on `main`):** a player who changed name during the match lost the step and left a ghost in the standings. The step, eliminations, team and win now follow the player.
- `Tools/match_rules_test.py --case gungame`: second loopback client; `--aim` (editor built with `RIXE_TEST_AIM=1`) makes the three players shoot and checks teams, kills, weapon, steps and scoreboards.

**Evidence** (code `1c86266`, UE 5.8.4, one PC):
- `Tools/verify.ps1` (without the aim define): fpsEditor and fps builds succeeded; `RIXE` automation tests 68/68 (new: `RIXE.GunGame.Teams`, `RIXE.GunGame.Rename`); `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- `--case gungame --aim --time-limit 150`, host + 2 clients: passed. 15 kills between players, all between players of the same Blueprint team before the change; weapon read as AR; best step 2; bot kills changed no step; same boards on the three machines; restart followed.
- `--case gungame --time-limit 60` and `--case time --time-limit 60` (team match, regression): passed.

**Not verified:** the rename in a live match (unit test only); steps beyond the second, because the weapon is not swapped yet; more than three players; two machines or the Internet; a packaged build.

## 180. Phase 5 — Gun Game: weapon of the step given by the server (#262) (18 December 2026)

**Change:**
- The server gives each living player exactly the weapon of their step: after a spawn, a counted kill, a suicide or any new weapon (loadout, pickup), and as a check every 0.5 s. Anything else the pawn holds is removed, so no equipment outside the sequence remains. No attachment or skin.
- The swap waits for the next frame, never inside the fire code of the weapon it removes.
- `Tools/match_rules_test.py --case gungame` checks that every weapon given matches the player's step; with `--aim`, that every kill was made with the killer's step weapon and that each client really held every weapon it was given.

**Evidence** (code `cdf2e4a`, UE 5.8.4, one PC):
- `Tools/verify.ps1` (without the aim define): fpsEditor and fps builds succeeded; `RIXE` automation tests 68/68; `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- `--case gungame --aim --time-limit 150`, host + 2 loopback clients, normal order: passed. 6 kills between players, with AR, SMG and Shotgun; best step 4 (LMG held by a client).
- Same test with a temporary order (Pistol, Revolver, DMR, Sniper, AR, SMG, Shotgun, LMG; not committed): passed. 8 kills between players, with Pistol, Revolver, DMR, Sniper, AR and SMG; best step 7.
- So each of the 8 weapons was given by the server and held by a client; all but the LMG also made a kill.
- `--case gungame --time-limit 60` and `--case time --time-limit 60` (team match, regression): passed.

**Not verified:** a win by the last weapon in a live match (unit test only); a kill with the LMG; a suicide or fall in a live match; a pickup in a live match (no map has one); more than three players; two machines or the Internet; a packaged build.

## 181. Phase 2 — six relances et contrôle de la déconnexion forcée (20 décembre 2026, #296)

Paquet Windows Development correspondant à `d137333`, dont le code du jeu est inchangé dans `c1bb607`. Empreinte SHA-256 de l’exécutable interne `DEC6086BA14F3963A51BD0598A3CA0B7DB69D108D52FF77F384FDBE60181F0FD`. Un seul PC, rendu actif, profils séparés, parties en équipe à 20 points.

| Ordre de lancement | Relances suivies par l’hôte et le client | Sortie avant nettoyage | Fichier de plantage |
|---|---:|---|---|
| Depot seul, nouveaux processus | 2/2 | Aucune | Aucun |
| Arena | 2/2 | Aucune | Aucun |
| Depot juste après Arena | 2/2 | Aucune | Aucun |

`Tools/packaged_listen_restart_test.py --build <Windows> --travels 2 --map <carte>` a vérifié la carte, le personnage, les équipes, la mobilité et l’interface après les relances. Le code de sortie 1 des six processus provient de leur arrêt forcé par le test. Aucune reconnexion automatique, erreur de script ou panne réseau relevée. Ces trois essais ne déterminent pas la cause du défaut intermittent.

**Arrivée tardive.** `Tools/packaged_late_join_test.py --build <Windows> --map <carte> --warmup 12 --play 23 --play-after 100` utilise désormais des profils séparés, conserve les journaux antérieurs et vérifie que le premier client est encore actif avant la coupure. Il attend la fin du processus avant de lancer son remplaçant. Les rapports confirment un personnage jouable sur la carte attendue et le suivi de la relance par le second client.

- Depot a réussi avec un délai maximal de 15 s pour l’arrêt. Arrivées à 22,5 puis 63,2 s de la manche en cours.
- Sur Arena, un premier arrêt forcé a dépassé 15 s. Le test a échoué et n’a pas lancé le remplaçant. Avec la même limite de 30 s que le test de relance, le nouvel essai a réussi. Arrivées à 21,5 puis 67,2 s. Arrêts du premier client, du second et de l’hôte en 3,92 s, 5,11 s et 0,39 s.

Le délai dépassé concerne le nettoyage demandé par le test. Aucune conclusion sur deux PC ou deux réseaux. Le ticket #296 reste ouvert.

## 182. Phase 4 — modération de Dépôt et persistance du bannissement (21 décembre 2026)

Le paquet Windows Development correspondant à `d137333` (exécutable interne SHA-256 `DEC6086BA14F3963A51BD0598A3CA0B7DB69D108D52FF77F384FDBE60181F0FD`) a passé les huit contrôles de `Tools/net_moderation_test.py` sur Dépôt, sans rendu, sur un PC. Le lanceur a imposé la liaison locale `127.0.0.1`. Les profils de chaque processus étaient séparés ; seuls les deux hôtes successifs partageaient le magasin de bannissements isolé du test.

Le test a confirmé les deux exclusions, le bannissement, le refus du joueur banni avant et après redémarrage, le maintien du modérateur et le chargement de Dépôt par les deux hôtes. Deux alertes de mouvement sans immobilisation prolongée sur le client modérateur ; aucune erreur de script reconnue par le test. Le délai de fermeture était de 120 s ; les arrêts observés ont tous pris moins de 2 s. Les journaux, les copies de profils et le magasin de bannissements ne sont pas publiés. Aucun exécutable de serveur dédié ni réseau distant testé ; la phase 4 et #253 restent ouverts.

## 183. Dépôt — deux matchs en salon privé sur un PC (21 décembre 2026)

Sur `49e67c1f3dcbb232ad211da653f1e2d5ed7dc84b` ([#367](https://github.com/zouavi/FRAYSHIFT/pull/367)), deux processus UE 5.8 Win64 Development Editor en mode `-game`, profils isolés, D3D SM6, 960 × 600, sans son, 25 FPS maximum et résolution interne demandée de 65 %. Hôte lancé directement sur Dépôt en écoute locale, matchs de 35 s avec bots. Ces paramètres de test ne mesurent ni Ultra ni le budget CPU. Les sources du jeu, le contenu et la configuration sont identiques sur `ead910f` après intégration de `f5fda61`.

- L’adresse seule est refusée (`RIXE_CODE_REQUIRED`). Depuis l’accueil, l’invité rejoint via « Rejoindre par code » avec le code copié dans le salon. À un prêt sur deux, le lancement reste désactivé. À deux prêts, l’hôte lance le match.
- Hôte rouge, invité bleu. Scores rouge–bleu de 6–7 puis 8–9. Après chaque fin au chronomètre, retour automatique au même salon avec deux joueurs et zéro prêt. Les deux joueurs ont confirmé à nouveau avant le deuxième départ, sans ressaisie du code. Les journaux locaux `host.log` et `guest.log` du lot `lobby-v4-guest-depot-20261221` montrent une admission réussie côté hôte et quatre transitions achevées côté invité. Les deux processus ont quitté normalement.
- Après les deux matchs, les onglets Statistiques et Profil affichent deux victoires et 300 XP chez l’invité, deux défaites et 200 XP chez l’hôte, sans élimination personnelle. Les deux fichiers de carrière concordent. Après fermeture et relance du profil invité sur le code fusionné `4ed1f65` (checkout documentaire `3e20ec0`, journal local `resume.log`), les menus affichent toujours deux victoires et 300 XP. Restauration sur un autre PC non vérifiée.
- Lors de cette relance distincte, l’ancien invité a sélectionné Dépôt depuis l’accueil et créé un salon privé par le menu. Un hôte, zéro prêt, code masqué. Pause et reprise de l’aperçu, sortie du salon puis retour à l’accueil avec Dépôt encore sélectionné.
- Défauts observés à cette taille de fenêtre : la bannière de victoire chevauche le tableau final et certains clics après changement de fenêtre ont dû être répétés. Erreurs Python des outils expérimentaux Unreal au démarrage. Le test à deux joueurs et la création depuis l’accueil sont deux essais distincts. Aucun test de serveur dédié, de réseaux distincts ou de paquet Windows V4. Les tickets #250, #253, #255 et #296 restent ouverts.

Après intégration de main sur `ead910f`, compilation fpsEditor Win64 Development réussie, CompileAllBlueprints sans erreur ni avertissement, 70/70 tests Unreal RIXE et 70 + 18 tests Python réussis. Les neuf contrôles GitHub ont réussi avant fusion en `4ed1f65`.

## 184. Phase 6 — provenance du Shipping privé historique (21 décembre 2026)

Le seul ZIP Shipping retrouvé sous `RIXE_Builds` est le lot privé `2fab8a8` (SHA-256 `b304f4c33281d42f17b8dac8cc702adf2c80e28d7fd6c7c6c5d37aacdb60d3f3`). Il précède le salon V4. Contrôle en lecture seule avec `Tools/release/check_windows_zip.py`, puis lecture de chaque entrée et comparaison SHA-256 avec `payload.sha256`. Les 30 chemins et empreintes concordent. Les trois notices LICENSE, LICENSE-ARTWORK.md et THIRD_PARTY_NOTICES.md correspondent octet pour octet au commit historique.

Les 13 DLL correspondent par SHA-256 aux fichiers installés avec UE 5.8. Huit sont aux mêmes chemins sous Engine (DbgHelp, MsQuic, NVIDIA Aftermath, Ogg, Vorbis, Vorbisfile, XAudio2 et ONNX Runtime). Les cinq autres correspondent à Agility SDK 1.618.5 (D3D12Core et d3d12SDKLayers), DirectML 1.15.4 et oneTBB 2022.3.0 (tbb12 et tbbmalloc).

La liste `distributable files.txt` du [paquet Microsoft 1.618.5](https://www.nuget.org/packages/Microsoft.Direct3D.D3D12/1.618.5) nomme les deux DLL Direct3D. Leurs signatures Microsoft locales sont valides. Les sections PE x64 correspondent à celles du paquet Microsoft, mais les empreintes des fichiers complets diffèrent. Aucune conclusion juridique ni validation du ZIP. Il reste à vérifier les conditions et notices applicables à chaque dépendance, les contenus cuits et le prochain candidat exact sur Windows propre (#257). Windows Sandbox absent sur le poste. Aucun ZIP publié.

## 185. Dépôt — lisibilité des résultats par équipe (21 décembre 2026)

Sur `8629bfbba94fd855c0d76793cb2fca2131d38c1d`, UE 5.8 Win64 Development Editor en mode `-game`, un hôte avec bots et profil isolé. Depuis l’accueil, choix de Dépôt, création du salon privé, confirmation puis lancement. Deux matchs de 18 s, limite de 30 FPS pour cet essai fonctionnel. Le journal local `depot-score-ce495b0/game.log` confirme les scores et quatre transitions achevées.

Le chevauchement signalé au §183 a disparu sur les deux écrans observés. À 960 × 600, victoire bleue 2–1. Après retour au même salon, nouvelle confirmation et relance en fenêtre agrandie, égalité 3–3. Dans les deux cas, le message de retour reste au-dessus du titre et des lignes du tableau. Deux retours automatiques avec zéro prêt puis sortie vers l’accueil.

Le test `RIXE.Scoreboard.EndLayout` couvre le calcul de position avec une et dix lignes. Seule une ligne de joueur a été observée en jeu. Le maintien de Tab, le rendu côté invité après ce correctif, les autres formats d’écran et le paquet Windows restent à vérifier. Aucune mesure Ultra ni modification des critères de phase.

## 186. Dépôt en paquet Windows Development (21 décembre 2026)

UE 5.8, Win64 Development privé, `36273548d032ad4102452db54dfb6374b650fd33`. Cuisson sans erreur ni avertissement. SHA-256 du lanceur `Windows/fps.exe` = `92BA074A5F9C1216ADC0684B67A5A546999BB91CA31A3D6F2767BE6FB50620EA`. Journaux locaux dans `dev-3627354-lobby` (uat.log, Host.log, Guest.log). Deux profils isolés sur un PC, boucle locale, fenêtres 960 × 600, sans son, plafond de 30 FPS et manches de 30 s avec bots.

Depuis le lanceur, choix de Dépôt et création du salon privé. Copie du code puis « Rejoindre par code » sur le second client. Lancement grisé avec le seul invité prêt, actif après confirmation de l’hôte. Trois matchs par équipe, une seule connexion acceptée et six transitions achevées sur chaque instance. Après chaque match, retour automatique au même salon, deux joueurs et zéro prêt après réplication. Deux relances sans ressaisir le code. Les deux processus ont quitté normalement, sans erreur fatale ni échec d’ensure relevé.

Scores rouge–bleu de 4–7, 4–7 et 2–5. Au troisième résultat côté invité, le message de retour laisse visibles le titre et une ligne par équipe (§185). Après deux matchs, les onglets Statistiques et Profil indiquent deux victoires et 300 XP pour l’invité. Après fermeture, les fichiers de carrière indiquent trois victoires et 450 XP pour l’invité, trois défaites et 300 XP pour l’hôte. Après relance de Windows/fps.exe avec le répertoire invité (Resume.log), les menus affichent toujours trois parties, trois victoires et 450 XP. Le fichier de carrière reste identique après cette seconde fermeture.

Inventaire avec l’outil de la PR #373. Les listes de conteneurs du Shipping historique `2fab8a8` et du Development `3627354` donnent chacune 266 chemins de paquets projet distincts, aucun bloqué ou absent du manifeste correspondant. Pour le Development, même ensemble que le manifeste UFS, dont 160 sous EPIC_EULA_TERMS_ONLY et 106 sous RIXE_LICENCE. Les deux audits restent non conclusifs (sortie 2). Les chemins identifiés ne prouvent ni les droits de redistribution ni la couverture de toutes les dépendances.

Sur ce même paquet, `net_moderation_test.py --map depot` a confirmé l’expulsion par l’hôte et par un modérateur, le maintien du témoin connecté, le refus de l’adresse bannie et la persistance du bannissement après redémarrage (mod.txt). Le premier essai de connexion tardive a échoué avant lancement sur la sortie localisée de `tasklist` avec Python en mode UTF-8. Les scripts de connexion tardive et de redémarrage (#374) lisent désormais le nom du processus en octets et bloquent le lancement si la vérification échoue. Cinq tests de régression réussis.

Deux essais supplémentaires en ligne de commande sur Dépôt, avec limite de score réduite pour le test.

- `packaged_listen_restart_test.py --map depot --travels 2` (restart.txt). Deux transitions par instance sans reconnexion. Équipes opposées, personnage présent, six widgets sans doublon ni omission. Quatre avertissements de collision côté client, aucun blocage prolongé détecté.
- `packaged_late_join_test.py --map depot` avec les délais par défaut. Première exécution en jeu interrompue après l’arrivée tardive, faute de confirmation de l’arrêt forcé du client A sous 30 s (late2.txt). Nouvel essai réussi (late3.txt, préfixe retry3627354). Arrêt de A en 1,25 s, deux connexions acceptées, une par client, deux transitions serveur et aucune erreur réseau ou de script détectée. A et B utilisent des profils distincts. Ce scénario ne vérifie pas la récupération du même profil.

Restent à vérifier sur ce lot le maintien de Tab, les autres formats d’écran, la stabilité longue, les essais sur deux PC, les droits et le prochain Shipping exact sur Windows propre. Aucun ZIP publié. Aucune conclusion sur les FPS Ultra ni sur le budget de 8 ms. Critères et pourcentages inchangés.

## 187. Phase 5 — Gun Game: step on screen, mode choice when hosting, 8-player limit (#262) (21 December 2026)

**Change:**
- On screen: the player's step, current weapon and next weapon, then the final table at the end of the match. The order of the weapons is replicated by the server, so a client shows the order of its host.
- Host page: a "Mode" line under the map (team match or « Jeu d'armes »). The lobby text names the mode.
- A Gun Game accepts 8 players at most, whatever the server setting; a team match keeps its own limit.
- Private lobby V4: the chosen mode follows the group from the lobby to the match and back. Nothing is played in the lobby itself, so the Gun Game rules stay off there (defect found by the packaged test, fixed in `a736dc0`).
- `Tools/net_lobby_gungame_test.py`: packaged test with 3 players in one lobby. `Tools/match_rules_test.py` no longer reads the empty line a client logs between two maps as a scoreboard.
- A full game now answers "the game is full" without naming the private code, since the limit can come from the mode.
- The headless test tools run each game at 60 frames per second at most. Without a limit, three hidden games use all four processors of this PC and a map change can stop for ever: the engine decompresses the map on background-priority threads that then get no processor time.
- `Tools/net_gate_test.py`: import repaired (broken since #369). The tool itself was not run.

**Evidence** (code `6521455b`, UE 5.8.4, one PC, Windows Development package `dev-6521455b-gungame`, private):
- `Tools/verify.ps1`: fpsEditor and fps builds succeeded; `RIXE` automation tests 72/72; `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- `net_lobby_gungame_test.py --time-limit 40`, host + 2 loopback clients: passed (two Gun Games in a row from the same lobby, each return to the lobby proven, home, then a team match).
- The same test without the frame limit failed: the players stayed in the transition map at the fourth map change. Repeated runs of 40 matches: failed 4 times without a limit, passed with normal priority for the decompression tasks, passed with the 60 frames per second limit. The game itself is not changed here; a player's own frame rate is unlimited by default, so a PC with few cores under full load could be affected.
- `match_rules_test.py --case gungame --time-limit 60`, host + 2 loopback clients: passed. On the earlier code `a736dc0`, a first run failed on `everyone_on_boards`, because the test read the line logged between two maps; test corrected, then passed twice.
- `match_rules_test.py --case time --time-limit 60` (team match, regression): passed, red 18, blue 22, blue wins, restart followed.
- Screenshots of a packaged windowed client (package of `a736dc0`; the later code changes only a message and test commands): step, weapon, next weapon and best opponent during the match; final table with the three players at the end.

**Limits:** the HUD Blueprint still shows the red and blue score box and the team label in a Gun Game; that is visual work, left out of this change. These matches ended on time: nobody climbed the ladder in the package.

**Not verified:** a packaged Gun Game won with the last weapon; the "Mode" line on a real screen (unit tests and code only); the refusal of a ninth real client (unit test only); two machines or the Internet.

## 188. Phase 5 — Safer spawn choice by the server (spec 35.1) (22 December 2026)

**Change:**
- `URixeSpawnSelector` (C++, server only): when a player or bot gets a new pawn on a `PlayerStart`, the server compares the starts of the same team (every start in Gun Game) and moves the pawn to the best one in the frame of its creation.
- The score rises with the distance to the nearest enemy (up to 40 m) and with an ally close by. It falls for an enemy within 12 m, an enemy with a clear line of sight, a start used in the last 15 s, a recent death within 10 m in the last 10 s, and an occupied start.
- Only what blocks visibility hides a player from sight. The host's own view is turned the right way on the next frame.
- A remote player's view is turned to the chosen start as well (`ClientSetRotation`). The first version did not do it: a packaged Gun Game match showed a client that came back to life at the right place, but looked 180° the wrong way. Fixed in `90b9322`.
- The host logs each spawn, each hit received within 3 s of a spawn, and a total per match.
- Finding 6 of section 172 was already closed by `bc74222`.

**Evidence (code `90b9322`, Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `fpsEditor` and `fps` builds succeeded; RIXE automation tests 75/75; `CompileAllBlueprints` 0 errors, 0 warnings.
- Packaged Windows Development build of a later commit that contains this one (`c2a5693`, local, not published), over the loopback address, both passed:
  - `Tools/match_rules_test.py --case standard`, a host, one client and the bots: 21 spawns, 2 of them players, 13 moved to a better start. The client saw itself on the start chosen by the server. 3 spawns were hit within 3 s (14 %); an earlier sample gave 6 of 21 (29 %).
  - `--case gungame --time-limit 60`, a host and two clients: 77 spawns, 7 of them players, 66 moved. Both clients saw themselves on the chosen start, looking the right way, also after a death. 73 spawns were in an enemy's sight and 25 were hit within 3 s (32 %).
- The target of the specification (fewer than 10 %) is **not reached** in these samples, which are almost only bots.

**Limits:** the weights are first values, to be tuned with real players. When every start is seen by an enemy, the least bad one is used: there is no added protection time.

**Not verified:** two machines or the Internet; matches with human players only; how the spawns feel.

## 189. Phase 5 — Gun Game counted apart in the career (#262) (22 December 2026)

**Change:** matches, kills and wins of a Gun Game have their own counters in the local career file and the career screen. They give no XP and do not change the team match figures. Career files written before this change stay readable. `match_rules_test.py --case gungame` now compares each player's counters with the final scoreboard.

**Evidence (code `dd6348a`, the same files as this commit apart from this document, Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `fpsEditor` and `fps` builds succeeded; RIXE automation tests 75/75; `CompileAllBlueprints` 0 errors, 0 warnings.
- Packaged Windows Development build of a later commit that contains this one (`c2a5693`, local, not published), over the loopback address: `Tools/match_rules_test.py --case gungame --time-limit 60`, a host, two clients and the bots, passed. For each of the three players the new match and kill counters agreed with the final scoreboard, and the XP and team match figures did not move.

**Not verified:** the win counter in a package (this match ended on time; unit test only); the career screen on a real display; two machines or the Internet.

## 190. Phase 5 — Look-alike letters in player names (section 172, finding 10) (22 December 2026)

**Change:** when the host checks that a name is not already used in the match, letters of other alphabets that look like Latin ones (Cyrillic and Greek, small and capital) count as the Latin letter. A player can no longer take a name that looks the same as another player's. The name shown is not changed.

**Evidence (code `f3f1a86`, the same C++ changes as this commit, tested on top of the Gun Game counters of section 189, Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `fpsEditor` and `fps` builds succeeded; RIXE automation tests 76/76; `CompileAllBlueprints` 0 errors, 0 warnings.

**Limits:** the list covers the usual look-alike letters, not every sign of Unicode.

**Not verified:** a second real client with such a name (unit test only).

## 191. Phase 5 — Coming back after a lost connection (spec 26) (22 December 2026)

**Change:**
- When a player who joined by private code loses the connection, the host keeps the name, team, kills and deaths for a grace period. The place counts as taken for newcomers, and the chat tells the players.
- The player's game tries to come back by itself from the menu. `/join stop` ends the attempts, the one under way included. Joining another game ends them too.
- Back in the same match, the player gets the score back, and the old team when that does not widen the gap between the teams.
- Only a real loss keeps a place: the host must have heard nothing for 5 s. A player who quits, or who was kicked or banned, keeps none.
- One network address keeps two places at most. The host can kick or ban a player who is away; a moderator cannot. Revoking the code gives up all the places.
- A connection that comes back and drops again within 30 s keeps its first time limit.

**Evidence (code `4cb63a3`, Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `fpsEditor` and `fps` builds succeeded; RIXE automation tests 80/80; `CompileAllBlueprints` 0 errors, 0 warnings.
- `Tools/net_rejoin_test.py` **PASSED** on a private packaged Development build of `39c9706`, which holds this code plus the loading, field-of-view and Gun Game test changes that follow: loopback clients, client process frozen past the time limit. The player came back after 17 s with the same team and score (3/0), then a second time (7/0); a kick was final; the player whose place was refused gave up alone; a player who opened another map during an attempt kept hosting without a crash.
- Earlier packaged runs failed and led to fixes. In the game: a game still connecting was taken for a joined one, so the attempts never ended; opening another map during an attempt could crash. In the test: it read the scoreboard of a renamed player, or the empty one shown after the host had closed, and its kick check was too strict.

**Limits:**
- A game joined by address has no seat, so no place is kept. A game that was closed and started again has lost its seat.
- No bot takes the place after the grace period.
- A player whose game sends its goodbye after a long cut is still counted as lost. A third absent player behind one address keeps no place.
- RIXE writes neither the address nor the seat to its log, but the engine's own network lines hold the whole login address, code included: raw logs stay private.

**Not verified:** a real cut of the network (the test freezes the client's process); two machines or the Internet.

## 192. Phase 5 — Map changes on a fully loaded PC (22 December 2026)

**Change:** `TaskGraph.TaskPriorities.IoDispatcherAsyncTasks=nnn` in `Config/DefaultEngine.ini`: the engine decompresses a map at normal instead of background priority. Section 187 showed that without it, on this 4-core PC, a map change could stop for ever when other programs used all the processors.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Code `c2a5693` (this setting on top of the return after a lost connection): `fpsEditor` and `fps` builds succeeded; RIXE automation tests 79/79; `CompileAllBlueprints` 0 errors, 0 warnings. Its private packaged build passed `Tools/match_rules_test.py` in a team match and in a Gun Game with two clients, map restarts included.
- Code `39c9706` (the later stack, same setting): a packaged build started alone reports `TaskGraph.TaskPriorities.IoDispatcherAsyncTasks = "nnn"`, set by the project's configuration.

**Limits:** one PC only.

## 193. Phase 5 — Field of view: 70 to 120 degrees (spec 75) (22 December 2026)

**Change:**
- The slider of the Graphics page goes from 70 to 120 degrees for every player and mode. A new player starts at 70. A saved value outside the limits is brought inside them.
- A reset button puts 70 back. A line under the slider says that the angle is horizontal on a 16:9 screen and that a high value can lower the performance.
- On other screen shapes the engine keeps the height of the view: a wide screen shows more on the sides.
- `rixe.test.fov` (test builds) and `Tools/fov_test.py`: packaged check of the default, the limits, the saved value, aiming and three screen shapes.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Code `39c9706` (the same C++ as this change, on the rejoin and loading changes of sections 191 and 192, plus the Gun Game test change that follows): `fpsEditor` and `fps` builds succeeded; RIXE automation tests 81/81; `CompileAllBlueprints` 0 errors, 0 warnings.
- `Tools/fov_test.py` **PASSED** on a private packaged Development build of the later stack `9394c8e`: a new player starts at 70, 120 is kept after a restart, 200 becomes 120 and 10 becomes 70, aiming narrows the view and gives it back, 21:9 and 4:3 windows keep the same height.

**Limits:** 70 as the lowest value is an assumption: the owner decision fixes the default (70) and the highest value (120). The weaker head bob asked by section 75.3 is not done. (Done later, section 208.)

**Not verified:** the slider, the button and the line moved by hand on a real screen; the performance at 120 degrees; how it feels.

## 194. Phase 5 — Test of a Gun Game won with the last weapon (#262) (22 December 2026)

**Change (test tools only, no change for players):**
- `rixe.test.aim`, which exists only in builds made with `RIXE_TEST_AIM=1`, shoots enemy players before bots: a bot gives no step.
- `Tools/match_rules_test.py --ladder AR,Sniper,Pistol` plays a Gun Game with fewer weapons, set on the command line of the host.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Code `39c9706` (the same `Source/` and `Config/` as this change): `fpsEditor` and `fps` builds succeeded; RIXE automation tests 81/81; `CompileAllBlueprints` 0 errors, 0 warnings.
- `Tools/match_rules_test.py` Gun Game case with `--aim --require-win`, on a private packaged Development build (`RIXE_TEST_AIM=1`) of the later stack `9394c8e`, one host and two clients: **PASSED** in two runs of three. In each run one player killed with the rifle, the sniper rifle and the pistol in turn, won the match, and only that player had the win counted. In the next match the steps started again from the first weapon.
- The third run also had its winner, but **FAILED** on another check (`same_blueprint_team_can_kill`): no kill between two players of the same Blueprint team happened before it ended.

**Limits:** the win is checked on a ladder of three weapons, not on the full one.

## 195. Phase 5 — A player who leaves just after being hit gives the kill (#262) (22 December 2026)

**Approved rule (`DECISIONS_GAMEPLAY_2026-11-25.md`, section 2):** when a player leaves, or loses the connection, within 5 s of enemy damage, the last enemy who hurt them gets the kill. The Blueprint gave the team point on a clean exit only when the pawn was still there, and nobody's kill count changed.

**Change (C++):**
- When a player leaves, the last enemy who hurt them in the last 5 s gets a kill and the team point (once per pawn, shared with the Blueprint's own check). For a lost connection the 5 s are counted at the moment the host last heard from the player, because the host only gives up later.
- The player who left gets no death.
- Test-only commands `rixe.test.hurt` (only in `RIXE_TEST_AIM=1` builds) and `rixe.test.leavehurt`; `Tools/net_quit_credit_test.py`.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1` on the code of this change (`28b32d8`, same files as this branch): fpsEditor and fps (game) builds OK, automation RIXE 82/82, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load.
- Packaged Development build with one host and real clients (`net_quit_credit_test.py`): PASSED. A player who left 2.1 s after a hit and a player whose game was frozen 1.2 s after a hit (the host gave up 15 s later) each gave the last enemy one kill and one team point; a player who left about 8 s after a hit gave nothing. Nobody who left got a death. This package was built from the later stack `9394c8e`, which contains this change, not from this change alone.

## 196. Phase 6 — Gun Game step of each player in the score table (spec 52.1) (22 December 2026)

**Change (C++):** in Gun Game the Tab table shows each player's step ("PALIER", for example 4/20) and sorts by it before kills. A bot shows "-". The values come from the standings that every client already receives; nothing new is sent.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1` on the code of this change together with sections 196 to 198 (`97573dd`, same files as this branch): fpsEditor and fps builds Succeeded, Automation RIXE 84/84, CompileAllBlueprints 0 errors / 0 warnings
- Packaged Development build of the later stack `9394c8e`, which contains this change: a Gun Game match with three players and a win ran twice without error. The step column was checked by automation tests, not looked at on a screen.

## 197. Phase 5 — Warning when the connection is bad (spec 35.3) (22 December 2026)

**Change (C++):** a client whose connection to the host is slow, uneven or loses packets reads it under the match clock; when nothing arrives for 3 s the text says that the host is not answering. Three bad seconds out of five are needed, and five good ones to remove the text. The host sees nothing. No address is shown or logged and no game rule changes.

**Assumption:** the limits (200 ms delay, 40 ms variation, 5 % loss, 3 s of silence) are starting values, to be tuned with real Internet games.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1` on the code of this change together with sections 196 to 198 (`97573dd`, same files as this branch): fpsEditor and fps builds Succeeded, Automation RIXE 84/84, CompileAllBlueprints 0 errors / 0 warnings
- Packaged Development build of the later stack `9394c8e`, which contains this change: `net_conditions_test.py --profile bad` (emulated 360 ms round trip, about 5 % loss) PASSED. The client with the bad connection read the "slow" and "unstable" texts; the client with the good connection read none.

## 198. Separate volumes per kind of sound (22 December 2026)

Spec 22.3 asks for separate volumes for weapons, footsteps, explosions, interface and communications. The game only had a general volume and four volumes for the hit, head hit, elimination and damage sounds.

- The "Sons" screen has five new sliders with a "listen" button: weapons (shots, reloads, impacts), steps and movement, explosions, interface and hit feedback, messages. There is no voice chat, so messages are the only communications.
- `URixeSoundPrefs::GroupVolumes`, saved with the other sound choices (export, import and reset cover it). A save from before this change keeps full volume; edited values are brought back between 0 and 100 %.
- A volume can only lower a sound, never raise it above the default, so it gives no advantage. Doors, objects and deaths only follow the general volume.
- The visual sound indicator (spec 76) is not affected: a player who lowers the steps still sees what the character can hear.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1` on the code of this change together with sections 196 to 198 (`97573dd`, same files as this branch): fpsEditor and fps builds Succeeded, Automation RIXE 84/84, CompileAllBlueprints 0 errors / 0 warnings
- Not checked by ear and not looked at on a screen.

## 199. Phase 6 — Death recap (spec 36.1) (22 December 2026)

**Change (C++):** a player who dies reads why: the last hit (who, with what), who got the elimination when it is somebody else, then the last hits since full health with their time before the death, attacker, weapon, health lost and distance, and each attacker's share when there are several. Backspace closes it; it goes away at the respawn.
- The host builds it from the damage it applied and sends it to the dead player only. The distance is rounded to the metre and no position is sent.
- In Gun Game the elimination line is left out, because a death without a killer gives nothing to anyone there.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1` on the code of this change together with sections 199 and 200 (`9394c8e`, same files as this branch): fpsEditor and fps (game) builds OK, automation RIXE 86/86, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load.
- Packaged Development build, one host and real clients (`death_recap_test.py`): PASSED. The victim read one recap per death with the right attacker, times, health and distance; another player received only the recaps of their own deaths.

**Limits:** the hit zone (head, body) asked by the spec is not shown, because the damage event does not carry it.

## 200. Phase 4 — Assists and contribution points (spec 3 and 55.5) (22 December 2026)

**Change (C++):** in team matches the table shows eliminations, assists, deaths and points.
- An assist goes to an enemy who took at least 20 % of the health the victim lost to enemies and whose last hit is less than 10 s old, two at most per death, never to the player who got the elimination. The threshold, the time and the cap are first values to tune.
- Points: 100 per elimination, 60 per assist, 150 for the winning team, from the score table of the specification.
- A player who comes back after a lost connection keeps the assists.
- Gun Game counts no assist and keeps its own table.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1` on the code of this change together with sections 199 and 200 (`9394c8e`, same files as this branch): fpsEditor and fps (game) builds OK, automation RIXE 86/86, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load.
- An assist between three real players was not run in a packaged game; the rule is covered by automation tests.

**Limits:** objectives, defence, support and healing give no points yet. No XP and no career counter changes. No sound for an assist.

## 201. Phase 4 — Spawn traps (spec 35.1) (22 December 2026)

Spec 35.1 asks that players do not appear again and again where enemies are waiting for them. Until now the choice of a start only looked at the present: enemies near or in sight, recent deaths nearby.

**Change (C++, `URixeSpawnSelector`):** when enemies end two lives within 5 s of a spawn in the same zone (10 m) in 30 s, that zone is left aside: it ranks after every other hidden start, but before a start in an enemy's sight.
- For the team concerned only; for everybody in Gun Game.
- Falls, suicides and departures never count, so nobody can move the spawns on purpose without an enemy kill.
- Nobody is moved after appearing and nobody is invulnerable.
- The server log gives each early death, each trapped start avoided, and the totals by team and by start at the end of the match.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1` on `3a2d4e9f` (code of sections 201 to 205 together): fpsEditor and fps (game) builds OK, automation RIXE 90/90 (new: `RIXE.Spawn.Trap`, `RIXE.Save.Export`, `RIXE.Display.Attempt`, `RIXE.GraphicsPresets.InterfaceSize`), CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load. Same results on `a876d51` (review fixes: "ready" taken off, page closed on a lost connection, button in the top bar).
- Packaged Development build of the same commit (private test build), one host and one real client with bots, `match_rules_test.py --case standard`: PASSED. 21 spawns, 11 moved to a better start, none in an enemy's sight, 2 hit within 3 s, none killed within 5 s.

**Limits:** the values (5 s, 10 m, 30 s, two lives) are provisional. No trapped zone appeared in the packaged match, so the avoidance itself is covered by the automation test only.

## 202. Phase 4 — Readable export of the statistics (spec 65) (22 December 2026)

Spec 65 asks for an export that a player can open in a spreadsheet or a script, beside the backup file that only the game reads.

**Change (C++, `RixeStatsExport`, « Mes données »):** the player picks a folder and what to export (everything, team deathmatch, Gun Game), and gets one CSV and one JSON file with the same values.
- Each value has its unit, its origin (counted on this PC, credited by the match host, calculated) and says if it is available. A value never recorded stays empty instead of showing zero.
- The files say themselves what they do not hold: no detail by match, map, weapon or period, and no check by a central service.
- Friends, the local identifier and other players are never in the files. Nothing is sent.
- The files get a new name each time, and a failed write leaves no half file.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Automation test `RIXE.Save.Export` (in the 90/90 of section 201): content of both files, empty values, real zeros, Gun Game draws, quoting, and a write that fails.
- Packaged build, screenshots of « Mes données » at 1280×720 and 960×600: the export row is shown and fits.

**Limits:** the export was not started by a click in a packaged game, and the files were not opened in a spreadsheet program.

## 203. Phase 4 — A new display must be confirmed (spec 30.8) (22 December 2026)

Spec 30.8 asks that a wrong resolution or window mode never leaves the player in front of a black screen.

**Change (C++, `FRixeDisplayChange`, graphics screen, section "Affichage"):** a new window mode or resolution is only tried. The screen asks "Garder cet affichage ?" for 15 s; without an answer the old display comes back.
- The working display is written to disk before the attempt, so a game that stops in the middle of it starts with the old one.
- The new display is saved only once the player keeps it. A save of another setting during the attempt keeps the old one.
- The prototype row that saved a new window mode at once is hidden.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Packaged build `3a2d4e9f`, `Tools/display_test.py` (new): PASSED. The attempt is shown and not saved, no answer brings the old display back, a kept display is saved and is still there after a restart, borderless fills the screen, a game stopped during the attempt starts with the old display, and a normal start repairs nothing.
- Portable tests of that tool (`test_display.py`): 5/5.
- Portable check of the startup path (`test_estuaire.py`) adapted: the deferred and the direct start both put the display back first, then apply the settings. A packaged first start shows the default preset applied right after the engine is ready.

**Limits:** Alt+Enter and F11 stay engine shortcuts and change the window without the question. The refresh rate cannot be chosen.

## 204. Phase 4 — Size of the menus and of the HUD (spec 22.3 and 30.5) (22 December 2026)

Spec 22.3 and 30.5 ask for a size of the interface and of its texts that the player chooses.

**Change (C++, graphics screen):** "Taille des menus et du HUD", 80 to 120 % in steps of 10, applied at once and saved. A graphics preset never changes it, and "Annuler mes changements" brings the opened value back. A line under it says that the lobby always fills the screen and does not follow this size.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Automation test `RIXE.GraphicsPresets.InterfaceSize` (in the 90/90 of section 201): bounds, steps, saving and reading back.
- Packaged build `3a2d4e9f`, screenshots looked at: HUD, menu, graphics screen and « Mes données » at 120 % in 1280×720 and 960×600, graphics screen at 80 % in 1280×720, menu at 120 % in 1920×1080. Everything stays inside the screen; at 80 % in 1280×720 the texts are small but legible.

**Limits:** one size for the menus and the HUD together; no effect in the lobby.

## 205. Phase 5 — Bug report from the lobby (spec 69.1) (22 December 2026)

Spec 69.1 wants the bug report within reach after a match. Players of a private game come back to the lobby after each match, and only the pause menu had the button.

**Change (C++, `SRixeLobbyPanel`, `ARixeLobbyView`):** the lobby has a "Signaler un bug" button, which opens the same page as the pause menu, over the lobby. Opening it takes the player's "ready" off, so that the match does not start while they write, and a lost connection closes the page. Nothing changes in what the report holds or in how it is prepared.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Packaged build `3a2d4e9f`, lobby host with `rixe.test.lobbybug` (new test command): the button is in the lobby and the bug report page opens over it (screenshots looked at, before the button moved from the left column to the top bar).

**Limits:** a text that is being written is lost when the connection to the host is lost. The new place of the button and the "ready" taken off were not looked at in a packaged game. The button that closes the page still reads "Retour aux amis".

## 206. Phase 4 — Sprint on one press (spec 22.3) (22 December 2026)

Spec 22.3 asks for a sprint that can be held or switched with one press. Only the held key existed.

**Change (C++, `URixeSprintToggleSubsystem`, `URixeGraphicsSubsystem`, `RixeMenuButtons`):**
- The Controls tab ("Commandes") has a "Mode de course" row: "Maintenir" (hold the key, default, as before) or "Basculer" (one press). The choice is saved on the PC and follows erased or restored data.
- With one press, the sprint goes on until a second press, 0.4 s without a direction, aiming, firing or a reload. A new life or an open menu starts without it. It follows the keys chosen for the sprint. The Blueprint and the server rules of the sprint are unchanged: the option only holds the key for the player.
- Test commands: `rixe.test.sprint` and `rixe.test.tap`.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Commit `7510e74a`: editor build and game build succeeded, 96 automation tests out of 96, `CompileAllBlueprints` with 0 errors and 0 warnings.
- Packaged build `7510e74a`, `Tools/sprint_test.py` passed: held by default, on and off with one press, stopped by a stop, the choice kept in the next run, speed 570 then 633 with the sprint on.
- Reviews found defects in the first version (keys changed by the player, a new life), corrected before this commit.

**Limits:** the "Mode de course" row was not looked at on a screen. Not tried with a real mouse and keyboard.

## 207. Phase 4 — Keys that do several things, default keys of one action (spec 32.2) (22 December 2026)

The keys tab let two actions share a key without a word, and only offered to reset every key at once.

**Change (C++, `RixeKeyBindings`, `RixeMenuButtons`):**
- A warning names each key that does several things and its actions, whose names change colour. The fixed keys of the game (M, Escape, Tab, F11) count too. A shared key stays allowed.
- An action whose keys were changed has a "Défaut" button, which gives back its shipped keys and leaves the others alone.
- The pages opened from the menu read "Retour" instead of "Retour aux amis", because they also open from the lobby and the pause menu.
- Test command: `rixe.test.keys`.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Commit `7510e74a`: editor build and game build succeeded, 96 automation tests out of 96, `CompileAllBlueprints` with 0 errors and 0 warnings.
- Packaged build `7510e74a`, `Tools/keys_test.py` passed: shared keys named, the fixed key Tab named, one action back to its shipped keys while the others stay changed, the changes kept in the next run.
- Looked at in 1280x720 (100 %) and 960x540 (120 %): the warning, the changed key and its "Défaut" button are visible.

**Limits:** no ready-made key sets.

## 208. Phase 4 — Less movement of the weapon on the screen (spec 75.3) (22 December 2026)

Spec 75.3 asks for a weaker head bob for players who feel sick. The camera never bobs in this game: only the arms and the weapon move.

**Change (C++, `FRixeViewMotion`, `ARixeCharacter::AnimateView`, `SRixeGraphicsPanel`):**
- The graphics screen offers "Mouvement de l'arme à l'écran": Normal (default) or Réduit. Reduced removes the movement of the walk and keeps 30 % of the draw and reload movements. Every preset keeps the choice.
- The view, the aim and the shots are the same with both choices.
- Test command: `rixe.test.motion`.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Commit `7510e74a`: editor build and game build succeeded, 96 automation tests out of 96, `CompileAllBlueprints` with 0 errors and 0 warnings.
- Packaged build `7510e74a`, `Tools/motion_test.py` passed, walking at 570: Normal moves the arms by 1.00 cm and 0.84 degrees and the hand by 4.42 cm in the view; Reduced moves both by 0.00 cm. The camera moves by 0.00 cm with both. The choice is kept in the next run.
- Looked at in 1280x720 (100 %) and 960x540 (120 %, after scrolling): the row is readable.

**Limits:** the 30 % kept for the draw and the reload is a provisional value.

## 209. Phase 2 — The weapon is always in hand after a respawn on a client (22 December 2026)

Seen on 22 December: on a remote client, after a death, the weapon, the arms and the ammunition bar were sometimes missing until the next life (2 runs out of 6, package `7510e74`). It was not checked whether earlier builds had it.

**Cause:** the weapon can reach the client before the player it belongs to. Its owner is still unknown when the player's list of weapons arrives, so the "weapon activated" message is lost and nothing is shown.

**Change (C++, `ARixeCharacter::PostNetReceive`):** before the received values are announced, every held weapon that has no owner yet gets this player as its owner. Only on the client, for display; the server decides as before.

**Tests added:** `RIXE.Weapon.ArrivesBeforePawn`; `rixe.test.report` now has one `Hands:` line per player; `Tools/respawn_weapon_test.py`.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Commit `bd788a7c`: editor build and game build succeeded, 97 automation tests out of 97, `CompileAllBlueprints` with 0 errors and 0 warnings. The next commit only changes the verdict of the test tool.
- Packaged build `bd788a7c`, `Tools/respawn_weapon_test.py` (one host, two clients) passed: 11 lives of the client and 1 of the others; 15 weapons arrived before their player, so the fault did happen, and every one was in hand and visible.
- Packaged build `bd788a7c`, 8 pictures of the client before and after its respawn: `Hands:` says weapon owned, weapon, arms and body shown; the last picture was looked at and has the weapon and the ammunition bar.
- Packaged build `bd788a7c`, `Tools/sprint_test.py`: failed once, then passed 3 times out of 3. In the failed run the player stood still (speed 0) at each of the first five readings, which ends a sprint; why it did not walk is not known. This test has no remote client, so it does not run the changed code.

**Limits:** one PC, local connection. Not checked between two PCs or over the Internet, nor whether builds before `7510e74` had the fault.

## 210. Phase 3 — End-of-match distinctions (22 December 2026)

Spec 6 asks for a few distinctions at the end of a match, with their criteria shown, that do not reward only kills.

**Change (C++, `RixeDistinctions`, `URixeScoreTracker`, `ARixeGameState`, score table):**
- Under the final table, at most a few lines: best support (assists), cool head (best series of kills without dying), best attack (kills), and team spirit for a team (share of its kills made with help). In Gun Game: cool head, attack and varied opponents only. Each line says why, nobody gets two. During the match, the same table shows the criteria.
- The server counts them during the match. Kills and assists on the same opponent count only up to a limit (5 and 3), bots never count, and a minimum is needed: without it, no line.
- The winner of a Gun Game gets none.
- They are kept by nobody: no XP, no career counter, nothing sent.
- A player who comes back with the same code keeps the same counts, after a lost connection and after leaving by the menu.
- In a Gun Game draw nobody has the title, so the tied players can receive a distinction.
- A new name chosen on the end screen also changes the distinction line.
- Also corrected: in Gun Game a suicide or a fall no longer gives a kill to the last enemy (`DECISIONS_GUN_GAME`).
- Leaving just after being hit ends the series of kills without dying, in Gun Game too (nobody earns the elimination there).

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1` on `bf32b8b`: `fpsEditor` and `fps` built, 101/101 `RIXE.*` automation tests, `CompileAllBlueprints` 0 errors, 0 warnings, 0 assets failed to load.
- Packaged Development build of `bf32b8b` (test define `RIXE_TEST_AIM=1`, private), one host, one or two real clients and bots on this PC, `Tools/match_rules_test.py`: a match ended by the score limit, one by the time limit, a Gun Game won with the last weapon and 90 s Gun Games over several matches. All pass; the host and each client logged the same distinctions as the server gave (`distinctions_agree`).
- In all of these matches the answer was "none": nobody reached the minimum against at least three real opponents. **A distinction given in a packaged match was not seen**; it is covered by the automation tests only.
- Same build: weapon in hand after 11 respawns of a client, and the sprint test: pass.
- A first Gun Game run failed because my command had left the default 2 s match, in which nobody can climb; the same test passed with a real duration.
- `Tools/net_rejoin_test.py` on this build: 5 of its 6 checks pass, `came_back_same_place` **fails**. The place is kept after a silent drop, but not when the host process itself was frozen: it then reads the farewell of its players late and counts them as having quit. Older packages, made before this change, fail in the same way in some runs, so it does not come from the distinctions. Corrected in a separate pull request.

**Limits:** a guest who restarts the game or uses another code gets a new private seat and cannot be recognised, so its counts and caps start again; the same for a direct connection without a code. Three or more players who agree together can still produce a line. The host runs the server and could cheat. Accepted because a distinction gives nothing. The numbers (5 and 3 per opponent; 6 kills, 4 assists, a series of 4, 10 team kills) are provisional, for the owner to confirm.

## 211. Phase 3 — The place of a player is kept after the host itself froze (22 December 2026)

Correction of the return after a lost connection (section 191): that section recorded a passing run, but the test did not pass every time. When the host's own computer freezes for several seconds, its players give up and say goodbye. The host reads that goodbye only once it runs again, so they looked heard just now and counted as having quit: name, team and score were lost.

**Change (C++, `URixeRejoinSubsystem`):**
- The host already checks the rejoin state about every second. A gap of 5 s or more between two checks means that the host was frozen; a departure in that frame or in the next 5 s is a lost connection, and the place is kept as usual (120 s, the existing setting).
- Known side effect: someone who really quits in those 5 s also has a place kept until the delay ends. It only holds a place for a while and gives nothing to that player.
- Two missing includes, hidden until now by the grouped compile.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- On `796db7c` (this pull request without this section): `fpsEditor` and `fps` built, 102/102 `RIXE.*` automation tests, `RIXE.Rejoin.FrozenHost` included, `CompileAllBlueprints` 0 errors, 0 warnings, 0 assets failed to load.
- Packaged Development build of `796db7c` (test define `RIXE_TEST_AIM=1`, private), `Tools/net_rejoin_test.py`, one host and three real clients on this PC by loopback, places kept 90 s by the test: 6 runs of 6 pass. The lost player came back with the same team and score, after a process killed and after a host frozen for about 27 s; the players who were removed or opened another map did not. Before the change, 3 runs of 4 failed.
- In 3 of the 6 runs the players' own close was the first thing the host read after the freeze, 0.06 s after it: this is the case that lost the place before, and the changed code kept it. In the 3 others the host reported the time-out itself, which the old rule already accepted.
- Same build, `Tools/net_quit_credit_test.py`: passes; the two players who quit normally got no place ("left, no place kept"), the one whose process was suspended got one.
- **Not verified:** two computers, a host that freezes for another reason than a suspended process (disk, sleep), and the side effect above in a real match.

## 212. Tools — One command for the test package, one for every packaged test (22 December 2026)

Until now the test package and the packaged tests were started one by one by hand, with options that are easy to forget: a Gun Game test failed only because its match lasted 2 s.

**Change (tools only, nothing in the game):**
- `Tools/package_test_build.ps1` packages the current commit for the tests. The test commands are turned on by a definition given to this build only (`-ProjectDefine:RIXE_TEST_AIM=1`); no source file changes. It refuses to start with local changes, takes the shared Unreal lock and never replaces a package.
- `Tools/packaged_suite.py` runs the packaged tests one after the other and prints one table with the verdict and the time of each. A test that fails runs twice more and is shown as unstable if a later run passes; the suite still fails. The game logs of a run that failed are kept beside its output: the next run of the same test writes over them in the build.
- `Tools/match_rules_test.py` refuses `--require-win` with a match shorter than 60 s.
- `Tools/match_rules_test.py` counts again, from the host log, the early deaths behind each trapped start left aside (section 201): the number announced, the start really used, and that this one was not trapped itself. The team of an early death is not in the log, so in a team match only the highest possible count is checked.
- `Tools/verify.ps1` has a new option `-NoUBA`.
- `Tools/release/check_windows_zip.py --require-shipping-layout` refuses a ZIP where a Development game was left beside the Shipping one.
- `Tools/test_packaged_suite.py` checks that every test and option of the suite exists and that a failure is never hidden.

**Editing the `#define` line instead of giving the definition: tried and dropped.** Compile step of the packages of 22 December on this PC, from their logs: with the definition, 9 packages, 92 to 137 s for eight of them and 858 s for one (game target only); with the edited line, 1 package, 3024 s, because the editor target was compiled and linked again too, with the test commands in it. One package is not enough to give the cost of the second way, but its extra work is certain.

**Trapped starts seen in real matches (limit of section 201):** the recount was replayed on the 55 logs with spawns of the packaged matches already played on this PC. Two Gun Game matches with bots (`bf32b8bf`) and one team match with bots (`6da121bb`) left a trapped start aside 27 times, with no fault. With the announced numbers changed by one on purpose in the two Gun Game logs, all 25 lines are refused when raised and 21 of 25 when lowered. None of these matches had several real players.

Order to follow: `verify.ps1`, `package_test_build.ps1`, `packaged_suite.py`.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- 174 portable tool tests in 22 files: all pass.
- `Tools/package_test_build.ps1 -NoUBA` on `e047321` (this branch merged for the test with the performance tool and the team colours test, never published): package made in 333 s, of which 137 s to compile and link; the test commands work in it and no source file changed.
- `Tools/packaged_suite.py` on that package, from 20:35 to 21:15: 21 tests, 19 pass at the first run.
- The two others show what the suite is for. `capacity` failed three times out of three: a player refused because the match is full is not told so. This is a real defect, already on `main`, corrected in a separate pull request. `gungame` failed once and passed twice, so it is shown as unstable: in the failed run the third player was connected but had no team and no weapon. The cause is not known, because the next run had written over the logs; the suite keeps them since then.
- `Tools/match_rules_test.py --case gungame --require-win --time-limit 2`: refused at once with the reason, exit code 2, no game started (command run by hand).
- **Not verified:** `Tools/verify.ps1 -NoUBA` to its end (its first complete run was in progress when this was written; the result goes into the next section), the copy of the logs after a real failure (unit test only, added after this run), the refusal of a ZIP with two games on a real ZIP (unit test only), a second PC.

## 213. Tools — The game ends its own performance capture, and the cost of each game-thread scope (issue 251, 22 December 2026)

Three gaps of the measuring tool. The 12 runs of 16 December (section 170) had a cut last line, because the tool closed the window during the capture. They also ended with exit code 777003, so the tool could not tell a good run from a crash. And a capture gave the total time of the game thread, not where it goes.

**Cause of exit code 777003 (corrects section 170, which blamed the crash monitor):** a defect of the engine at the end of the process, only after a CSV capture. The thread that writes the CSV is stopped by a global destructor, when the lock of the memory allocator no longer exists, and crashes there (access violation). Every file is already written and the log closed. A game that made no capture exits with code 0: players are not affected.

**Change (tools only, nothing in the game):** the capture ended by the game and the scopes come from work done locally with Codex.
- `Tools/perf_baseline.py` asks the game to stop the capture itself (`rixe.test.after N csvprofile stop` with `-ExitAfterCsvProfiling`). The game completes the CSV and exits. A run with another exit code than 0, without the end line in its log, or ended by force is refused.
- It also sets `csv.ForceExit 1`, the engine's own option to end the process as soon as the CSV is complete, so the defect above is not reached and a real crash stays visible.
- New option `--game-thread`: for every scope of the profiler, its average over the window and on the slowest 5 % of the frames, the most expensive first.
- The last rows of a complete capture (header again, then the metadata) are read as such.
- `docs/PHASE2_BENCHMARK.md` describes this.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- Portable tool tests: 179 pass in 22 files, among them those of this tool and of the comparison script, with the last rows of a real complete capture and a run refused for each of the three reasons.
- `Tools/perf_baseline.py --game-thread` on a packaged Development test build of `e047321`, Arena, 5 v 5 with bots, 1920x1080, 60 s: the game ended by itself with exit code 0 and the CSV is complete (5203 frames). The run before the change `csv.ForceExit 1`, on `796db7c`, had a complete CSV too and ended with 777003.
- Where the game thread spends more on the slowest 5 % of the frames, average then slowest frames, in ms: animation 1.49 and 3.34, waiting for the end of the physics 1.44 and 2.52, ticking actors 1.12 and 2.03, character movement 0.89 and 1.54, timers 0.06 and 0.41. In the capture of `796db7c` the timer peaks of 3 to 6.5 ms fall on the frames where bots come back: this is the search for a spawn point, handled in draft pull request 393.
- `Tools/verify.ps1 -NoUBA` (section 212, not yet run as a whole then) ran in full for the first time on `ac1b391`, a local test build that holds this tool: both builds, 104 of 104 automation tests, `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load. `Tools/package_test_build.ps1` then made the package in 350 s.
- **Not verified:** frame times are not a new baseline, because the PC was in use during the capture on `e047321` (86.7 fps on average, 1 % low 38.1, against 86.8 and 60.7 on `796db7c`); the client side of the tool (`--client`) after this change; another PC.

## 214. Phase 2 — Packaged test of the team colours (issue 263, 22 December 2026)

The colours chosen by the player (section 163) were only seen in the editor. A packaged test now covers them.

**Change (tests only, nothing for the players):**
- `rixe.test.colours [PRESET [ALLY ENEMY]]`, only in a private test build, chooses colours the way the menu does, then logs those that the characters, the overhead bars and the team labels of the HUD really have.
- `Tools/colours_test.py`: alone with bots, every palette and a custom pair, a refused pair that keeps the official colours, and the return to the official ones; then the saved palette after a restart, as a client of a second game whose host must see no change.
- The expected colours are written in the test, not read from the game. `Tools/test_colours.py` covers its checks without Unreal.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1 -NoUBA` on `ac1b391`, a local test build that holds this change with the other work of the day: Development Editor and Win64 game builds, 104 of 104 automation tests, `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- `Tools/colours_test.py` on the package of the same code, passed: a new player has the official colours; the three palettes and a custom pair reach the characters, the overhead bars and the team labels; a pair of colours too close to each other is refused and the official ones stay; the official colours come back; the choice is still there after a restart, on a client of a second game (host and client on this PC), and the host sees no change.
- The first packaged run, on `e047321`, failed because of the test itself: a hidden overhead bar keeps an old colour, which nobody sees. Hidden bars are now logged apart and are not judged under the official colours.
- `Source/fps/Public/RixePrivateCodeSubsystem.h` only gains the forward declaration of `SWidget`, without which a file that includes this header first does not compile. Nothing changes in the game.
- The test is now one of the tests of `Tools/packaged_suite.py`. Portable tool tests: 185 pass in 23 files.
- **Not verified:** the colours as a person sees them, the gamepad in the settings, the colours painted on the maps, two machines.

## 215. Phase 3 — The connection messages show on the start page (spec 12, 22 December 2026)

Correction of section 73. A player refused because the match is full came back to the start page without a word. The same went for "the host has left" and for the attempts to come back after a lost connection. Two causes: the start page pauses the offline map, where a game timer stands still, so the message was never delivered; and the chat box that shows it is behind that page.

**Change (C++):**
- `URixePrivateCodeSubsystem` delivers the waiting message from the core ticker, which runs while the map is paused.
- While the start page is open, the message is a line above it; in a match it stays in the chat box.
- A message that comes in the very frame of the loss is no longer thrown away with the old match: it waits four seconds before it may be judged out of date.
- The line goes away when the player joins another match, hosts one, gives up coming back or changes map.
- The messages have their accents and address the player like the rest of the game.
- `Tools/net_capacity_test.py` requires the line to be really shown to the refused player, not only received.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1 -NoUBA` on `e3c8d15`, a local test build that holds this change with the Shotgun and spawn choice changes of the same evening: Development Editor and Win64 game builds, 104 of 104 automation tests (the message line comes first on the start page, is hidden without a message and keeps the order of the page), `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- `Tools/net_capacity_test.py` on the package of the same code, passed twice: with two places, the third player is refused and the line is on that player's start page; with the usual capacity three clients get in.
- `Tools/packaged_suite.py` on the same package: 20 of 22 tests passed the first time, among them the rejoin, lobby, late join, private match and quit tests. `restart` and `colours` failed one run of three each, for causes outside this change: a bot stuck on a training target of the Arena, and a still player who had no hurt enemy in sight. Each is corrected apart.
- `Tools/net_gate_test.py --editor` on `e047321` (first version of this change), passed.
- **Not verified:** the line as a person sees it, a host that disappears without a word on two machines, the gamepad.

## 216. Phase 2 — The Shotgun hurts again (22 December 2026)

In the packaged builds the Shotgun hurt almost nobody: 838 shots at a visible enemy on four packages, no kill. With the default ladder of the Gun Game almost nobody could go past its third step.

**Cause:** the nine pellets of a shot start at the same point. Each is a sphere of 16 cm radius that blocks the channel of the other bullets, and a bullet is spent by the first thing it touches: the pellets used each other up before leaving the muzzle. The same test shows it on packages of older commits, so it does not come from the work of this day.

**Change (C++, `URixeFrameCostSubsystem`):** a bullet lets the other bullets through, on every machine. Characters, walls and everything else stop it as before. The rule is applied when the bullet appears and again after it has hit something: a spent bullet stays for a moment, and its Blueprint then gives it a physics profile that blocks every channel. At close range the first pellets therefore still stopped the next ones in front of the target. The numbers of the weapon do not change (9 pellets of 13, cone of 6.5°).

**Consequence:** the bullets of two players no longer cancel each other in the air. The spec asks that projectiles bring back no indirect blocking (`spec/034`).

New automated test `RIXE.FrameCost.Pellets`: nine bullets from one point stop each other without the rule (control), none does with it, and all nine reach a character 1.5 m from the muzzle, where some are lost without the second part of the rule (control).

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/verify.ps1 -NoUBA` on `e3c8d15`, a local test build that holds this change with the messages of section 215 and the spawn choice change of the same evening: Development Editor and Win64 game builds, 104 of 104 automation tests, `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- Same probe before and after, one host and a visible enemy: 838 shots on four packages without this change, no kill; on the package of `ac1b391`, which has it, 188 shots and 3 kills counted by the host in 26 s.
- `Tools/match_rules_test.py --case gungame --aim --require-win --ladder Shotgun,Pistol`: three runs out of three passed on the package of `e3c8d15`, two out of three on the one of `ac1b391`. In all six the players left the Shotgun step by killing with it and the match was won; the failed run only lacked a kill between two players of one Blueprint team, by chance, in a match of 3 kills.
- `Tools/net_lobby_gungame_test.py --win` over the whole default ladder on the package of `ac1b391`, passed: all three players crossed the Shotgun step with a kill, and the match was won with the Revolver, the last of the eight weapons.
- `Tools/match_rules_test.py` now says INCONCLUSIVE for that last check when a match has fewer than 12 kills, instead of FAILED. Portable tool tests: 188 pass in 23 files.
- `Tools/packaged_suite.py` on the package of `e3c8d15`: 20 of 22 tests passed the first time. `restart` and `colours` failed one run of three each, for causes outside this change: a bot stuck on a training target of the Arena, and a still player who had no hurt enemy in sight. Each is corrected apart.
- **Not verified:** the feel and the balance of the Shotgun now that its pellets arrive, bullets that meet a grenade in flight, two machines.

## 217. Phase 3 — Packaged tests that failed one run out of three (22 December 2026)

Three causes were found. Two are in the tests, the game was right; the third is a real defect of a map object.

**Change (tests only, nothing for the players):**
- Restart of the host's match: Unreal passes through an empty map without a name between two maps. A report made at that very moment counted as a player who had left the Arena. `Tools/packaged_listen_restart_test.py` and `Tools/net_moderation_test.py` no longer count that map as a place, and still require the player back in the Arena.
- Team colours: the test player stands still, and in one run no hurt enemy came in its sight at any of its looks, so no enemy bar could be judged. `Tools/colours_test.py` now says INCONCLUSIVE (exit code 3) when that is the only thing missing. A missing bar of a teammate, a wrong colour or a missing report is still a failure.
- `Tools/packaged_suite.py` runs an inconclusive test again and counts it apart: it neither passes nor fails a test, and a test that never could judge has not passed.

**A bot stuck on a training target of the Arena (issue 292, defect of the game):** in one restart run a bot walked into a target and stayed there; Unreal reported it as stuck three times or more in a row, which the test refuses. The correction of 15 December (PR 308) let characters through the target, but its answer was saved beside a named collision profile, which Unreal applies again at each load: once the map was loaded again, the target blocked as before. The new correction keeps the saved answers. It is in PR 399, which stays open for the owner because it changes an asset and the provenance manifest.

The restart and moderation tests now also print what a stuck character pushed against.

**Evidence (Unreal 5.8.4, one Windows PC, 22 December 2026):**
- `Tools/colours_test.py` read again on the kept logs of the failed run (package of `e3c8d15`): 26 bars of teammates and 23 of enemies on the host, 24 and none on the client. The only missing thing is the enemy bar on the client: INCONCLUSIVE, exit code 3. The two other runs of that suite had passed.
- The report made during the travel that failed one restart run on the package of `ac1b391` is a new case of `Tools/validate_project.py`: it is accepted next to a report from the right map, and a restart with no other report, a wrong map or another role is still refused.
- Portable tool tests: 189 pass in 23 files, with new cases for the inconclusive verdict of the colours and of the suite.
- The package of `e271edd` (the source of `main`, the lighter spawn choice of PR 393 and the correction of the target, PR 399) with these tools: the restart test and the moderation test passed three times each. No warning names a target; the 36 warnings left are characters against characters. Of the seven restart runs of the evening before the correction, only three had a warning against a target, so these six runs alone do not prove the correction; PR 399 gives the reading of the collision profile.
- **Not verified:** two machines; an inconclusive colours run in a new packaged match (it depends on chance).

## 218. Phase 2 — The server looks only at the starts that can win a spawn (issue 251, 22 December 2026)

Part of the game-thread budget (issue 251). In a capture of this day (Arena, 5 v 5, 1920x1080, 60 s, one PC, 5211 frames), 29 frames had more than 1 ms in the `TimerManager` scope, up to 7.53 ms, and the peaks of 3 to 6.5 ms fall on bot respawns.

**Change (C++, `URixeSpawnSelector`); the start chosen stays the same:**
- New columns in CSV captures: `RixeSpawn/GameThread/Place` (everything done here for a new pawn), `RixeSpawn/GameThread/Move` (the teleports, part of `Place`) and `RixeSpawn/SightTraces` (number of line traces). The Blueprint respawn is in none of them. Compiled out in Shipping.
- The other characters (place, team, alive or not) are read once per placement instead of once per start.
- The line traces that tell whether an enemy sees a start are made only for a start that comes first in the ranking, instead of for every start. The choice without the trap rule, which only the log uses, is worked out only when a zone is trapped.
- In the `Spawn:` log line, `hidden starts N of M` now counts the starts that were looked at (M) and those of them that are hidden and free (N). M used to be every start of the team.

**Why the start is the same:** being seen only takes points away. The ranking first supposes that no start is in sight and looks at the first one only; if it is in sight it loses its points and the ranking is made again. If it is still first, no other start can pass it. Equal scores keep the order of the list. `RIXE.Spawn.Choose` compares both ways on 2000 generated cases.

**Evidence (Unreal 5.8.4, one Windows PC, 22 and 23 December 2026):**
- `Tools/verify.ps1 -NoUBA` on `e3c8d15` (this change on the source of `main`): Development Editor and Win64 game builds, 104 of 104 automation tests with `RIXE.Spawn.Choose`, `CompileAllBlueprints` 0 errors, 0 warnings, 0 Blueprints that failed to load.
- **Measure** (Arena, 5 v 5, 1920x1080, 60 s, `Tools/perf_baseline.py`; packaged aim test builds `7b3058f`, the old choice with the same columns, and `e3c8d15`, this change; two captures of each, taken in turn; 42 frames with a respawn before, 43 after):

| In a frame with a respawn | Before | After |
|---|---|---|
| `Place`, mean of all / largest | 0.317 / 0.802 ms | 0.255 / 0.541 ms |
| `SightTraces`, mean of all / largest | 18.6 / 60 | 8.2 / 20 |
| `TimerManager` scope, mean of all / largest | 4.09 / 8.40 ms | 4.00 / 7.49 ms |

- **The gain is small and the peaks stay.** The line traces are more than halved, but the choice of the start was only about 0.3 ms. In the four captures a frame with a respawn takes on average 8.9 ms more of game thread than the other frames: 4.0 in `TimerManager`, 1.9 in `ActorSpawning`, 0.9 in `EnvQueryManager`, 0.7 in `InstanceActorComponent`. The next gain is there, not in the choice of the start.
- Whole captures, game thread mean / p95: 7.37 / 9.83 and 6.86 / 8.83 ms before, 6.83 / 8.74 and 6.99 / 9.06 ms after. The four are inside the targets (8 / 10 ms) at 5 v 5; the differences are as large between two captures of the same build, so they show no gain.
- One frame of 312 ms in the first capture of this change: 304 ms are in the engine's garbage collection, with 256 KB read from the disk in the same frame. The largest garbage collection of the three other captures is 3.0 ms. The cause was not looked for.
- `Tools/match_rules_test.py` on `e3c8d15`, all on this PC, passed in `standard` (one host, one client; 21 spawns, 2 of them of players) and in `gungame` (one host, two clients; 30 spawns, 6 of them of players): the clients' own characters appeared on the starts the server had chosen.
- `Tools/packaged_suite.py` on the same package: 20 of 22 tests passed the first time; `restart` and `colours` failed one run of three each, for the causes given in section 217.
- **Not verified:** the time of the Blueprint respawn itself, ten players against ten, Depot, two machines.

## 219. Phase 2 — Bots come back one at a time (issue 251, 23 December 2026)

Section 218 made the choice of a start cheaper and left peaks on the frames where bots come back.
Their first cause was found in the same captures: the bot director fills the missing places of both teams
in one loop, once per second, so several bots could be created in the same frame. In the four earlier
5 v 5 captures, 16 of the 24 expensive respawn frames held two bots.

**Change** (commits `c79b289` and `7b39d63`)

- `FRixeSpawnRules::BotDelay(Team, Index)`: 0.1 s between two bots of the same count, the two teams
  alternating (team 0 at 0, 0.2, 0.4 s; team 1 at 0.1, 0.3, 0.5 s), never more than 0.9 s, so that every bot is
  there before the next count.
- `URixeSpawnSelector::SpawnBotInTurn` calls the director's own `SpawnBot` at once or after that delay, and
  does nothing once a team has won.
- `BP_RixeBotDirector`, `DirectorTick`: the direct call to `SpawnBot` is replaced by `SpawnBotInTurn`. Nothing
  else changed in the asset; the count, the limits and the choice of the start stay where they were.
- New automation test `RIXE.Spawn.BotTurn` (no delay for the first bot, distinct delays, all under one second, `DirectorTick`
  uses `SpawnBotInTurn`).

**Evidence** — commit `7b39d63d`, Unreal 5.8, Windows 10, one PC (4 cores), 23 December 2026

- `verify.ps1 -NoUBA`: editor and game built, automation 105 of 105, `CompileAllBlueprints` 0 errors and
  0 warnings.
- The saved asset was read again in a second editor process: the call, its `Team` and `Index` pins and its
  execution link are there, and no direct call to `SpawnBot` is left.
- Packaged test build: `match_rules_test.py` passed for the standard match (21 spawns seen, 2 of them of
  players) and for Gun Game (24 spawns, 6 of players); `packaged_listen_restart_test.py` passed.
- Captures with `perf_baseline.py`, 1920x1080, 60 s after a warm-up of 20 s, test builds. "Before" is
  `e3c8d152`, whose `Source/`, `Content/` and `Config/` are those of `main` at `6abaa67`. Arena: two captures of
  each build, alternating. Depot: one capture of each.

Frames in which at least one bot comes back, last 60 s of each capture, game thread in ms:

| Map, teams | Build | Bots | Frames with 2 or 3 bots | Mean | 95th percentile | Worst | Frames over 20 ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Arena 10 v 10 | before | 100 | 23 of 75 | 21.38 | 27.68 | 31.04 | 40 |
| Arena 10 v 10 | after | 104 | 0 of 104 | 18.32 | 21.57 | 24.80 | 16 |
| Arena 5 v 5 | before | 53 | 7 of 45 | 15.48 | 23.80 | 26.42 | 4 |
| Arena 5 v 5 | after | 48 | 0 of 48 | 14.10 | 17.69 | 20.59 | 1 |
| Depot 10 v 10 | before | 41 | 10 of 31 | 19.43 | 23.84 | 26.61 | 9 |
| Depot 10 v 10 | after | 45 | 0 of 45 | 17.41 | 21.24 | 22.78 | 4 |
| Depot 5 v 5 | before | 22 | 4 of 18 | 14.34 | 17.84 | 18.41 | 0 |
| Depot 5 v 5 | after | 20 | 0 of 20 | 13.08 | 16.80 | 17.51 | 0 |

All frames of the captures, frame time in ms:

| Map, teams | Build | Mean | 95th percentile | 99th percentile | Frames over 20 ms |
| --- | --- | ---: | ---: | ---: | ---: |
| Arena 10 v 10 | before | 13.08 | 16.94 | 19.75 | 78 |
| Arena 10 v 10 | after | 12.65 | 16.29 | 18.66 | 29 |
| Arena 5 v 5 | before | 11.38 | 12.26 | 13.20 | 10 |
| Arena 5 v 5 | after | 11.35 | 12.17 | 13.07 | 6 |
| Depot 10 v 10 | before | 11.76 | 14.75 | 17.65 | 25 |
| Depot 10 v 10 | after | 11.16 | 14.08 | 16.66 | 6 |
| Depot 5 v 5 | before | 8.78 | 11.23 | 13.10 | 1 |
| Depot 5 v 5 | after | 8.70 | 11.35 | 12.93 | 1 |

At the start of a match the difference is the same: before, a few frames created four bots each; after, no
frame created more than one.

**Limits and not verified**

- The director creates at most two bots per team and per count, so a bot comes back 0 to 0.3 s later than before.
  0.9 s is only the upper bound in the code, for a higher limit.
- One bot still costs about 7 ms on its frame. The game thread targets (8 ms mean, 10 ms at the 95th percentile)
  are met on Arena at 5 v 5 (9.5 and 8.7 ms at the 95th percentile). They are not met at 10 v 10, nor on Depot at
  5 v 5 for the 95th percentile (10.5 ms before, 11.1 ms after).
- After the change, 15 of the 217 frames with a single bot spend about 2.6 ms more than the others in the scope
  `TimerManager`; which Blueprint timer does it is not known.
- Rare long frames that do not come from the bots are still there, over the 16 captures of 23 December:
  - three frames of 307 to 325 ms with 300 to 304 ms in `GarbageCollection`. The processor was mostly
    idle: the game thread was waiting, not collecting. What it waits for is **not known**.
  - two frames of 168 and 188 ms, in `UI` and `ProjectileMovement`, in the two captures with the slowest start
    (first frame 36 and 44 s, against about 3 s for most of the others): files not yet in the disk cache are the likely cause.
  - one frame of 394 ms during which the game had almost no processor time: another program on the PC, not known.
  None fell in the six "after" captures, which is too few to conclude anything.
  Looked for again the same night with the build of this change (`7b39d63d`) and an Unreal trace running, to name
  the scope that waits: 12 captures of 73 s (Arena 10 v 10 and 5 v 5, Depot 10 v 10, four each): 3.6 ms at most in
  `GarbageCollection`, loading included; one capture of 285 s with a collection every 10 s instead of 61: 28 collections, 9 ms at
  most. So 0 in 18 ordinary captures with this change against 3 in 10 without it. This is **not a proof** that the
  change removes it: the comparison was not planned, 12 of the 18 had the trace on, and no cause links the two.
- Below about 10 frames per second two delays can still fall in the same frame.
- One PC only: two machines, another processor and a Shipping build are **not verified**.
- One Arena capture (5 v 5, first "before") was refused by the tool although its CSV was complete; its data is
  used above. The tool is corrected in PR 401.

## 220. Phase 6 — Shipping package of `b42195e`: built, audited, played by a host and a client (issue 257, 23 December 2026)

The last Shipping package recorded was `2fab8a8` (section 173): started once, never played by two players and
never measured. This section covers a package of the current `main`. It is private: nothing was uploaded or published.

**Change** — `Tools/release/make_release.ps1`

- New option `-Config Shipping` (default `Development`, as before) and `-Repo` (the worktree to package).
- With `Shipping`, the script checks that the package holds `fps-Win64-Shipping.exe`, writes "Shipping
  configuration" in the player notice, and starts the extracted ZIP with a new profile (`-UserDir`), not the
  profile of the PC. A Shipping game has no log and ignores a map given on the command line, so the script says that the
  log check, the second map and the match are **not run** and must be played by hand.
- The script publishes nothing. Its Development path was not run again after this change.

**Evidence** — commit `b42195e99cfd09f80ec1a8d381ef488c6c2469d5`, Unreal 5.8, Windows 10, one PC (4 cores),
23 December 2026

| Check | Result |
|---|---|
| Win64 Shipping build and package | **Passed**: `BUILD SUCCESSFUL`, exit code 0 |
| Private ZIP | 400,333,657 bytes, 30 files, SHA-256 `ad846df9c771ea3ebc7f60306d1bcec3435365d97e34426b56ed8a5afc530577` |
| `check_windows_zip.py --require-shipping-layout` | **Passed**, exit code 0 |
| `audit_pak_provenance.py` | 266 project packages, 0 blocked, 0 unlisted, 0 missing notice; exit code 2 (inconclusive), its normal answer for IoStore |
| Private files, secrets, test cheats | **None found**: 1,737 pak entries (all extracted and read), 2,524 IoStore entries and 30 ZIP files, no private name, no `.pdb`, no `FabPrivate`, no `rixe.test.*` command in either program |
| Start of the extracted ZIP, new profile, development PC | **Passed**: still running after 75 s on the default map |
| Start on a clean Windows | **Not run**: Windows Sandbox and Hyper-V are off on this PC; turning them on needs the administrator and a restart |
| Host and client match, Shipping package | **Passed** on one PC (see below) |
| Match restart | **Passed** (see below) |
| `Tools/perf_baseline.py` | **Not run**: a Shipping build has no CSV capture; replaced by the benchmark of the game (see below) |
| Portable tests | **Passed**: `Tools` 162, `Tools/release` 27, `split_spec.py check` |

Match: two windows of the Shipping package, two new separate profiles, loopback, real menus, Arena, team deathmatch.

- The host created a private room, the client joined with the pasted code, and the start stayed locked until both
  players were ready.
- Both windows showed the same score at the same time from 5-5 to 86-83, then 99-94 at the last capture before the
  loading screen. The winning point and the end screen were not captured.
- Both players came back to the same room without typing the code again. The second match started with the client still
  connected, score and clock at zero, and stayed in step (28-29 on both windows). It was closed on purpose before its end.
- Saved careers after the first match: host 1 match, 1 win, 150 XP; client 1 match, 1 loss, 100 XP. These are the
  approved values. Both games closed with exit code 0 and left no crash folder.

Performance: benchmark of the game ("Tester mon PC"), one game, 1920x1080 in a window, GTX 1070, Core i5-4670K,
16 GB. Each cell gives the average images per second / the 1 % low / the longest frame in ms, over 6 s.

| Preset | Arena 1 | Arena 2 | Range 1 | Range 2 |
|---|---|---|---|---|
| Ultra performance | 128.9 / 91.3 / 23.6 | 125.4 / 85.2 / 21.1 | 155.1 / 126.6 / 19.5 | 161.0 / 136.5 / 7.9 |
| Performance | 95.4 / 83.5 / 15.1 | 94.6 / 79.6 / 15.2 | 115.2 / 101.4 / 11.6 | 118.4 / 105.0 / 10.1 |
| Balanced (default) | 86.6 / 78.9 / 13.6 | 88.3 / 81.1 / 15.0 | 112.5 / 99.5 / 10.7 | 115.4 / 101.9 / 10.5 |
| High | 27.8 / 14.9 / 1609.1 | 36.1 / 35.1 / 29.3 | 40.7 / 37.1 / 28.1 | 41.1 / 36.9 / 27.5 |
| Very high | 30.0 / 29.2 / 34.7 | 29.7 / 28.6 / 35.4 | 34.6 / 33.1 / 30.4 | 34.7 / 33.0 / 31.3 |
| Ultra | 14.5 / 13.9 / 71.8 | 14.6 / 14.2 / 70.2 | 17.7 / 17.3 / 58.4 | 17.7 / 17.2 / 58.6 |

The 1.6 s frame came the first time the "High" preset was used and did not come back in the three later runs. Its cause
was not looked for.

**Found: the package may not start on a new Windows.** `fps-Win64-Shipping.exe` needs `MSVCP140.dll`,
`VCRUNTIME140.dll` and `VCRUNTIME140_1.dll` (Visual C++ runtime). The ZIP holds neither these files nor the Unreal
prerequisite installer, because the packaging command has no `-prereqs`. This is read from the program, **not tested**.
Adding the installer changes what is distributed and its notices, so it was not done without the owner.

**Limits and not verified**

- Clean Windows, two separate machines, Internet, Depot and Gun Game with this package, other hardware.
- The benchmark uses a fixed view behind the open menu and gives no game-thread or GPU time: it cannot be compared with
  the CSV targets of section 170 and does not promise these values in a match.
- The provenance audit compares names with the manifest; it is not a licence clearance.
- The program contains 16 source paths of the build folder (`D:\...\Source\fps\Private\*.cpp`), without user
  name, address or key.
- Publication (notes, SHA-256, upload) needs the owner's explicit yes: **not done**.

## 221. Phase 6 — The Shipping package holds the Visual C++ runtime installer (issue 257, 23 December 2026)

Section 220 found that the package needs the Visual C++ runtime and does not hold its installer. The owner approved adding
it on 23 December 2026. The package is private: nothing was uploaded or published.

**Change**

- `Tools/release/make_release.ps1 -Config Shipping` packages with Unreal's option `-prereqs` and stops if
  `Engine/Extras/Redist/en-us/vc_redist.x64.exe` is not in the package. The Development command is unchanged.
- `check_windows_zip.py --require-shipping-layout` refuses a package without that file, or with an empty one.
- `PLAYER_NOTICE.txt` and `THIRD_PARTY_NOTICES.md` describe the runtime, its origin and Microsoft's terms.

**Evidence** — game code `a82fb4c51a7eb0e2d17b428cbcfc17e33249148d` (no game file changed since `b42195e`), packaged with the
script of this change, Unreal 5.8, Windows 10, one PC (4 cores), 23 December 2026

| Check | Result |
|---|---|
| Win64 Shipping build and package | **Passed**: `BUILD SUCCESSFUL`, exit code 0 |
| Private ZIP | 430,142,102 bytes, 32 files, SHA-256 `00eaff26db4d3bc4fe7bd29f5b07bac8756e209f4d645bda4ca5400598fb2d13` |
| Compared with the ZIP of section 220 | The 30 earlier files have the same size and CRC-32; the only two new files are `vc_redist.x64.exe` and `vc_redist.arm64.exe` |
| The two installers | Same SHA-256 as the files of the Unreal 5.8 installation, valid Microsoft signature, version 14.50.35719 |
| `check_windows_zip.py --require-shipping-layout` | **Passed**; the ZIP of section 220 is refused, as intended |
| `audit_pak_provenance.py` | 266 project packages, 0 blocked, 0 unlisted, 0 missing notice; exit code 2 (inconclusive), its normal answer for IoStore |
| Private files, secrets, test cheats | **None found**: 1,737 pak entries, 2,524 IoStore entries, 32 ZIP files |
| Start of the extracted ZIP, new profile, development PC | **Passed** twice: the game itself (75 s), then through the launcher `fps.exe` (50 s, the game wrote its new profile) |
| Host and client match, restart | **Not run again**: passed in section 220 with the same game files |
| Installer offered and run on a PC without the runtime | **Not run**: Windows Sandbox and Hyper-V are off on this PC |
| Portable tests | **Passed**: `Tools` 162, `Tools/release` 28, `split_spec.py check` |

**Limits and not verified**

- That `fps.exe` offers the installer when the runtime is missing is read from the program, not seen.
- Unreal adds the ARM64 installer beside the x64 one; it was kept. The ZIP is about 30 MB larger.
- This ZIP takes its player notice and licences from `a82fb4c`, so it does not hold the new notices. A package meant for
  publication must be built again after this change is merged.
- Microsoft limits the distribution of these files to licensed Visual Studio users. The PC has Visual Studio
  Community 2022; no qualified legal review was obtained.
- The Development test packages already published do not hold the installer either; they were not changed.

## 222. Phase 2 — Where the game thread spends its time at 10 v 10 (issue 251, 23 December 2026)

Section 219 met the targets with 5 v 5 on Arena, not with 10 v 10. This section measures what is left and which saving
is still possible. **No game code or asset changed.** Phase 2 stays **Non vérifiée**.

**Measurement** — Unreal 5.8, Windows 10, one PC (Core i5-4670K, GTX 1070, 16 GB), packaged Development test builds,
Balanced preset, 1920x1080, 10 v 10 bots, 60 s after a warm-up of 20 s, `perf_baseline.py --game-thread`. The code is
`7b39d63d` (section 219).

Where the time goes, Arena 10 v 10, one Unreal Insights trace of 1,223 frames, average per frame:

| Game-thread work | ms | Note |
|---|---:|---|
| Moving the bullet-collision bodies to follow the animation (`UpdateKinematicBonesToAnim`) | 2.46 | 64.8 calls per frame, own time only |
| Waiting for the worker threads (`WaitForTasks`) | 2.65 | mostly for animation and physics |
| End of the physics step, waits included | 3.61 | overlaps the line above |
| Character body meshes | 2.94 | contains part of the first line |
| First-person arm meshes | 2.08 | contains part of the first line |
| Character movement | 2.07 | |
| Blueprint code | 1.25 | |
| Bot controllers | about 1.0 | |
| Interface (Slate) | 0.79 | |

The lines overlap and do not add up. On the worker threads the physics step takes 3.97 ms, again mainly to move the
collision bodies that follow the animation. These bodies are the largest single piece of work (section 170): every character carries one set
on its body, and another one, of 22 bodies, on its first-person arms, which nobody else sees.

**Test of the arms' bodies.** A measurement-only command (commit `9dc6d88`, never merged) switches the collision of
the first-person arms off. Frame, game-thread and GPU times in ms:

| Capture | Frame avg / p95 | 1 % low | Frames > 50 ms | Game thread avg / p95 | GPU avg |
|---|---|---:|---:|---|---:|
| Target | — / 16.7 | 45 | 1 per minute | 8 / 10 | 14 |
| Arena, as it is | 13.97 / 19.68 | 34.5 | 0 | 12.71 / 18.21 | 11.72 |
| Arena, arms off, run 1 | 12.80 / 16.65 | 33.4 | 1 (233 ms) | 9.96 / 15.12 | 11.68 |
| Arena, arms off, run 2 | 13.88 / 19.80 | 33.0 | 0 | 10.90 / 17.03 | 11.88 |
| Depot, as it is | 12.28 / 15.32 | 50.3 | 0 | 12.17 / 15.42 | 5.88 |
| Depot, arms off | 11.18 / 14.75 | 53.9 | 0 | 9.95 / 14.73 | 6.04 |

- The average of the game thread falls by about 2 ms (1.8 to 2.8 ms). The 95th percentile falls by 0.7 to 3.1 ms and stays
  far above 10 ms.
- A second Arena capture "as it is" is **invalid**: the game stopped right after the capture, the tool refused the file
  and it is not counted.

**Test of one update per frame instead of two** (`bDeferKinematicBoneUpdate`, one Arena capture each): game thread
13.07 / 17.15 ms without it and 12.10 / 16.92 ms with it. The limbs that stop bullets can then be one frame late compared
with the picture. Draft [#333](https://github.com/zouavi/FRAYSHIFT/pull/333) holds the same idea with 18 captures: it
gains more there and does not reach the target either.

**Not a cause:** dead bots. The CSV actor counts include destroyed actors until the next garbage collection (section 54);
the number of characters that really tick stays at 20 or less, and the number of ticking bot controllers at 19 or less.

**Conclusion.** None of the savings measured here reaches 8 ms on average with 20 characters on this PC, even the one
that changes the rules of combat. What remains is a choice for the owner:

1. keep the 10 v 10 target and accept a change that touches combat: arms without bullet collision (section 170 left this
   to the owner: a bullet that crosses only the invisible arms would no longer hit), or limb bodies one frame late (#333);
2. keep combat as it is and give 10 v 10 its own target, 5 v 5 keeping the present one.

**Limits and not verified**

- One PC, bots only, one or two captures per case. The differences between two runs of the same case reach 1 ms on the
  average and 2 ms on the 95th percentile: small gains cannot be told apart.
- The two tests were not combined. Their gains concern the same bodies and would not simply add up.
- The effect of either change on hits was not tested: no such change is proposed for merging here.
- Depot 5 v 5 still exceeds the 95th-percentile target of the game thread (section 219).

## 223. Phase 2 — What each machine sees, on a slow network, and bullets that stopped their own shooter (23 December 2026)

Three points of the table of section 3 could still be checked on one PC with a package: the result seen by the host and by the clients with delay and a cut, the places of the characters, doors and bots seen by every machine before and after a restart, and the absence of a player's address in what another player receives.

**New packaged tests, all in `Tools/packaged_suite.py`:**
- `views`, `Tools/net_convergence_test.py`: one host and two clients, one of them behind the engine's bad network (100 to 200 ms and 5 % of loss each way). Every machine writes the place, the team, the weapon and the health of every character (`rixe.test.where`, test builds only). The script lines the clocks up and compares each client with the host, in a match, and in the next one after a restart.
- `addresses`, `Tools/net_address_privacy_test.py`: two players join the host from two different addresses of this PC, through a small relay that keeps all the traffic. They play and follow a restart; one leaves, another player comes from the same address and is banned, and the next one from that address is refused. The script then searches what each player received, at every bit position, for the address of the other one (as text and as 4 bytes) and for the name of the PC and of its Windows user. The name of the other player must be found the same way: without it the search proves nothing, and the test says so.
- `slowscore`, `Tools/match_rules_test.py --network bad`: a match won by score with a client behind the bad network. Every elimination, the deciding one included, must be on the scoreboard, and the last scoreboard of the client must be the one of the host.

**Defect found by the first one: a player who walks forward was stopped by the bullets just fired.** With a perfect network (25 ms of round trip, nothing lost), the host put the walking and shooting client back at another place 229 times in an Arena run and 264 times in a Depot run, the restart included.

**Cause:** a bullet ignores its shooter when the bullet moves, but nothing did the same when the shooter moves. The bullet appears in front of the muzzle; the shooter, who walks into it, is blocked, and the bullet is spent there. On a client the bump does not happen on the host, so the host corrects the place of the player at each shot, even with a perfect network.

**Change (C++, `URixeFrameCostSubsystem`):** the body of the shooter ignores the bullets just fired, on every machine. Everybody else is still hit, whoever of the two moves. Grenades are left as they were.

**Consequence:** the same runs now give 21 and 27 corrections, by 11 cm at most, and the bullets of a player who walks forward reach their target instead of being lost in front of the muzzle. The spec asks that projectiles bring back no indirect blocking (`spec/034`). The `views` test now fails above 100 corrections for the player with the perfect network; the two runs made before the change fail it.

New automated test `RIXE.FrameCost.Shooter`, with the real bullet class: without the rule a walking shooter is stopped by the bullet and the bullet is lost (control); with it neither happens, and another character is still stopped by it.

**Evidence (Unreal 5.8.4, one Windows PC, 23 December 2026):**
- `Tools/verify.ps1 -NoUBA` on `2ab7523`, a local test build that holds this change with the one of section 224: Development Editor and Win64 game builds, 106 of 106 automation tests, `CompileAllBlueprints` 0 errors, 0 warnings, 0 failed to load.
- `views` on the package of `0b36ddf`, one host and two clients, one restart, passed on both maps. The runs before the change are on the package of `f2f19a8`, with the same script:

| Map | Client | Round trip | Loss out / in | Put back by the host, before → after the change |
|---|---|---:|---:|---:|
| Arena | bad network | 369 ms | 4.4 / 5.6 % | 258 → 279 |
| Arena | perfect network | 26 ms | 0 | 229 → **21** |
| Depot | bad network | 367 ms | 4.6 / 5.4 % | 331 → 208 |
| Depot | perfect network | 25 ms | 0 | 264 → **27** |

- What these runs say about the views: 99 % of the places of the other characters are within 10 cm of the host's, in both matches; a player's own character is at most 81 cm away on Arena; the only longer gap is one character on Depot, for 0.6 s at most, up to 4.1 m. The doors used on Arena, the teams, the weapons and the health of the players end the same on every machine.
- `addresses` on the same package, Arena, passed: 5,700 datagrams (1.1 MB) searched for one player and 4,355 (0.8 MB) for the other. The name of the other player is found in both; no address of another client and no name of the PC or its Windows user (the clients do know the address of the host they join). The banned address was refused.
- `slowscore` on the same package, passed: median round trip 354 ms, victory 10 to 6, 16 deaths for 16 points, same final scoreboard on the host and on the slow client.
- `Tools/match_rules_test.py --case gungame --aim --require-win --ladder Shotgun,Pistol`, passed: the Shotgun of section 216 still kills after this change.
- The same command with `--ladder AR,Sniper,Pistol --network bad` on the package of `2ab7523`, passed: median round trip 369 ms, won by the client with the good network with the last weapon, one winner counted, careers right on the three machines, restart followed.
- `Tools/packaged_suite.py` on the package of `2ab7523`: 25 of 25 tests passed. `views` needed a second run: in the first one a player had walked only 10 m in the second match, too little to judge, and the test said so (inconclusive, not failed). In the second run the player with the perfect network was put back 42 times, over two matches and the start of a third.
- Its `lobby` entry covers the way back Home left open in issue 262: from the home screen, two Gun Game matches on Depot with two guests and one invitation, ended by their 40 s limit, then the host goes back Home and starts a team match, alone, without restarting the game. Section 187 recorded it first; the winning run of section 216 over the whole ladder passed the same checks. The test proves that the team match starts, not that it is played to its end.
- **Not verified:** two machines or two networks; the picture itself and where the characters look; doors on Depot, which has none; the health of the bots, which clients do not receive; bullets fired while sprinting backwards or falling were not measured apart.

**Ranked play (point 7 of the table):** no ranked mode exists. A search for its usual names (rank, classé, competitive, matchmaking, leaderboard, season) in `Source/` and `Config/`, then in the names of the 586 assets of the game and in the text of its 82 Blueprints, screens, tables and input assets at `2ab7523`, finds no mode: only the order in which the starts are chosen, two comments saying that local statistics prove no competitive result, and the engine's own word "classe".

## 224. Phase 5 — The export of the player's data, clicked in the packaged game (issue 255, 23 December 2026)

Section 202 left one point open: nobody had started the export with a click in a packaged game, only through a command that called the same function.

**Change (test builds only):** `rixe.test.datapage` can now choose the export folder and click on "Exporter (CSV et JSON)" with the mouse: it finds the button on the page, moves the pointer to its centre, checks which window is there, presses and releases. What the page then says to the player is written in the log. A button that is hidden, covered or outside the window is not clicked, and the test fails.

`Tools/packaged_kill_xp_test.py` (suite entry `xp`) does it on the host and on the client once the requested matches are in the career, and reads the files: the click must be the one that made them, the CSV file and the JSON file must hold the same values, those values must be the ones of the career shown on the page, and the XP must follow the approved formula (10 per elimination, 100 per match, 50 more for a win).

**Evidence** (23 December 2026, the development PC, Windows 10, UE 5.8.4):

- Code: `2ab7523`, a local test build made of this branch at `8be961b` joined with the network checks of section 223.
- Development Editor and Win64 game builds, 106 of 106 automation tests, `CompileAllBlueprints` with 0 errors and 0 warnings: see section 223, same build.
- Packaged test `xp` on that package, one host and one client: passed in 48 s on the map Arena. The host's files hold 1 match, 1 win, 15 eliminations, 300 XP, level 1; the client's hold 1 match, 1 defeat, 2 eliminations, 120 XP, level 1. On both, the page says the names of the two files, and the JSON file states its version, the game version, the time and that no central service checked these figures. The first full run of the packaged suite holds this test (25 of 25 passed, section 223).
- Portable tests: 212 of 212 on this branch after `main` was merged into it.

**Not verified:** the choice of the folder in the Windows folder window (the test gives the folder to the page directly), a click by a person, a Shipping package, a second PC. In the small window of this test (640 × 360) the announcement of the winning team is drawn over the first lines of the page; the page was not looked at in a normal window here.

## 225. Phase 5 — The encrypted backup restored in another profile, with the player's keys (issue 254, 23 December 2026)

The specification asks for the settings in the encrypted backup (spec sections 12 and 18). The player's keys are settings too, and they were missing: a player who restored a backup on another PC found the default keys. "Erase everything" deleted the key file, but the running game kept the changed keys until it was closed and could save them again (read in the code, not measured on the old build).

**Change:**

- The encrypted backup has a new section, `touches`, that holds only the keys that the player changed. A restore puts them in use at once, in the same game, and saves them; an action whose key was not changed gets the default key again. A backup made before this change has no such section and leaves the keys alone. The readable friend code never holds this section.
- "Erase everything" (menu and `/profil effacer confirmer`) gives the default keys back.
- `Tools/packaged_restore_test.py` (suite entry `restore`) uses two fresh user directories of the packaged game in place of two PCs. The first profile gets a pseudonym, a friend, a favourite server, a blocked name, a graphics preset, team colours, a field of view, a finished match and a changed key, then writes an encrypted backup. The second one, which has its own pseudonym and friend, is asked to restore it with a wrong password, then from a file cut short, then from the whole file with the right password. At the end it asks the second profile to erase everything, closes the game and starts it again.

**Evidence** (23 December 2026, the development PC, Windows 10, UE 5.8.4):

- Code: `79870a5`. Development Editor and Win64 game builds, 107 of 107 automation tests, `CompileAllBlueprints` with 0 errors, 0 warnings and 0 assets that failed to load.
- Packaged test `restore` on a local test build of that commit: passed three times out of three (195 to 200 s, 30 checks each). The wrong password and the cut file changed no file of the second profile. The whole file gave it the pseudonym, the friend, the statistics and the changed key of the first profile in the same game; after a restart the graphics preset and the field of view were the same too, the favourite server, the blocked name and the colours were the same files byte for byte, and the replaced profile, friends and pseudonym had been kept aside.
- "Erase everything" was then added to this packaged test (six starts, 38 checks): passed three times out of three (220 to 230 s). The second profile, erased from its running game, had the default keys at once; after a restart it had no pseudonym, friend, statistics or changed key, and the default graphics preset and field of view. No file of its user directory still held the names of either profile, except the log of the game that was still running; after the next start, none.
- The four-start version on the package made before this change (`2ab7523`): failed three times out of three, on the two checks of the keys only. The test can therefore see the defect.
- Whole packaged suite on the same test build: 25 of its 26 tests passed. The other one, `views` (the same match for the host and two players), is unstable: it failed, then was inconclusive, then passed; seven more runs failed three times and passed four times. On the package made before this change it fails too, two times out of three, for the same weapon reason: this branch did not bring it. The logs showed two defects of the Arena map, since corrected by PR 414 (section 231). (1) A player who walks on one of the five rifles left by the template got it on the host, but every other machine, and that player's own screen, kept showing the previous weapon. (2) Thirteen crates were moved by physics on each machine separately: their place was not shared, and characters stood on them.

**The same thing through the real menus** (24 December 2026, `201a583`: this branch with `main` at `b21a603` merged, so with the corrections of PRs 414 and 415):

- New packaged test `Tools/packaged_menu_backup_test.py` (suite entry `menubackup`). It gives no `/profil` command: in a real window, `rixe.test.ui` (test builds only) clicks the buttons of the menus with the mouse and types in their text boxes. A button that is hidden, covered or outside the window fails the test.
- The first profile finishes a match, then changes a key, the crosshair, a sound, the pseudonym and the friends, and saves the encrypted backup from the page "Mes données". The second one, with its own pseudonym and friend, first types a wrong passphrase: the page says "Mot de passe incorrect ou code modifie." and no file changes. With the right one, crosshair, sounds and key change in the same game. After a restart they are still those of the first profile, with the statistics, the friends and the pseudonym; the crosshair, sound, profile and pseudonym files are the same byte for byte.
- It then erases everything with the two clicks of the page. After a restart the profile is as on the first day, and no file of its user directory holds one of the names or identifiers.
- Result: passed four times out of four (25 checks each, about 90 s). `restore` passed three times out of three on the same package (38 checks each).

**Not verified:** a second physical PC (issue 254 stays open for it: here the Windows account and the disk are the same); the picture and the sound, which nobody looked at or listened to (the crosshair, sounds, graphics preset and field of view are values read in the log and in the files); the window that Windows opens to choose a folder (the page was given a typed path); typing in the chat box; a Shipping package. If only the last write of the key file fails, the restore reports that section as ignored although the keys are in use until the game closes.

## 226. Phase 6 — Rights and notices of every file of the Shipping ZIP (issue 257, 23 December 2026)

Each file of the private ZIP of section 221 was checked before any publication. **Result: not cleared.** The ZIP lacked
licence texts that must go with the binaries, and held a Microsoft debugging file that should not ship. Both are
corrected in the packaging script; the rights questions below stay open. Nothing was built again, uploaded or published.

**Inspected** — `FRAYSHIFT-shipping-a82fb4c-win64.zip`, SHA-256
`00eaff26db4d3bc4fe7bd29f5b07bac8756e209f4d645bda4ca5400598fb2d13`, 32 files, and the linker file of its game executable
(same SHA-256 as the executable in the ZIP).

| Files | Origin | Rights |
|---|---|---|
| `vc_redist.x64.exe`, `vc_redist.arm64.exe` | Same SHA-256 as Unreal 5.8, Microsoft signature | Allowed by Microsoft to licensed Visual Studio users; right to 14.50 with Visual Studio 2022 **not verified** |
| `dbghelp.dll` | Same as Unreal 5.8 | On Microsoft's Windows SDK redistributable list |
| `D3D12Core.dll`, `DirectML.dll` | Same as Unreal 5.8 | Meant to ship with a game, with terms for the player; the file list of the Agility SDK was **not found** |
| `d3d12SDKLayers.dll` | Same as Unreal 5.8 | Debug layer: Microsoft asks not to ship it. **Removed from the next packages** |
| `xaudio2_9redist.dll` | Same as Unreal 5.8 | Licence of Microsoft's package allows it; it does not name the file |
| `GFSDK_Aftermath_Lib.x64.dll` | Same as Unreal 5.8 | Older text allows it in an application; current NVIDIA terms **not read** |
| `onnxruntime.dll`, `msquic.dll`, oneTBB, ogg and vorbis DLLs | Same as Unreal 5.8 | Open source; texts **were missing** |
| `LastResort.ttf` and its `.tps` | Same as Unreal 5.8 | Allowed with its whole licence; text **was missing** |
| `fps.exe`, `fps-Win64-Shipping.exe` | Project build, not signed | Unreal EULA and RIXE licence; 54 linked third-party libraries, texts **were missing** |
| Five pak, ucas and utoc files | Project build | 266 project packages, 0 blocked, 0 unlisted (section 221, not run again) |
| `StagedBuild_fps.ini`, `TessellationTable.bin`, `invisible.cur` | Unreal and packaging tool | Unreal EULA |
| Notices and licences | This repository | Corrected by this change |

**Change**

- `collect_third_party_licences.py` puts the licence texts in `licences/third-party/` and stops the package on a linked
  library, DLL, program or font that `third_party_components.json` does not know.
- `make_release.ps1` runs it for both configurations and leaves out `d3d12SDKLayers.dll`; the ZIP preflight refuses a
  Shipping package without the texts, or with that file.
- The player notice names the third-party parts, the libwebsockets project and the limits on Microsoft and NVIDIA files.

**Evidence**

| Check | Result |
|---|---|
| Licence tool on the exact ZIP content and linker file, without the debug layer | **Passed**: 50 parts, 54 linked libraries, 17 programs, DLLs and fonts |
| Same tool, Development linker file and the file names of the package `c01a10d` | **Passed**: 54 parts, 61 libraries, 23 files |
| New preflight | Refuses the ZIP of section 221 for both reasons; accepts a local copy with the correction |
| Shipping game started without `d3d12SDKLayers.dll`, new profile, development PC | **Passed**: running after 60 s with `D3D12Core.dll` of the package loaded |
| Portable tests | **Passed**: `Tools` 212, `Tools/release` 36, `split_spec.py check` |
| Changed `make_release.ps1` on a real package | **Not run**: only its syntax and the tools it calls were checked |

**Limits and not verified, to settle before publication**

- The current Unreal EULA could not be read (HTTP 403). It must be read again for the exact candidate.
- The questions marked in the table: 14.50 with Visual Studio 2022, Agility SDK file list, XAudio, Aftermath.
- Whether Epic changed the libwebsockets sources (LGPL) is not verified.
- The parts embedded in Unreal's modules and paks are listed by hand from Epic's descriptors: the list may be incomplete.
- `fps.exe` still shows Unreal's placeholder copyright text in its properties.
- No qualified legal review; no run on a clean Windows; the final package must be built again from `main`.

## 227. Phase 5 — Radar, team pings and a clearer death summary in the HUD (spec 26, 45, 46.1 and 88, 23 December 2026)

**Goal.** Finish the HUD: radar, pings, team colours (issue 263), death summary, readable menus. Everything is C++; no
asset changed. The sizes, places, times and limits are starting values chosen by the agent, not owner decisions.

**Change**

- Radar: walls round the player, living allies and pings; never an enemy.
- Pings: a short press for "enemy seen" or "here", a wheel for the others. The server chooses the place, limits the
  rate and sends the ping to the sender's team only.
- Death summary: coloured edge and clearer lines. New page "Radar et repères", and the ping key in the keys page.

**Evidence**, game code `4087e6b6`, Unreal 5.8.4, Windows, one PC

| Check | Result |
|---|---|
| Editor and game builds, `CompileAllBlueprints` | **Succeeded**, 0 errors, 0 warnings |
| `RIXE.*` automation | **Passed**: 109 of 109 |
| `net_pings_test.py`, packaged, host and two clients | **First run failed** on a defect of the test (it waited for a renamed host, and the command only renames clients). **Passed** once the test was corrected, same package: teams 0, 1, 0; mates saw the pings, the enemy none; the flood was limited |
| `colours_test.py`, packaged, host and client | **Passed** |
| `death_recap_test.py`, packaged | **Passed** |
| Screens looked at, packaged, 1280 x 800, Arena | Radar, marker, wheel, death summary, pause, graphics and radar pages readable. The radar first covered the health bar; moved below it and looked at again |

**Limits and not verified**

- Two machines, Internet, gamepad navigation, the radar on the right side, choosing a sector of the wheel by hand,
  other screen sizes and the Shipping package: **not run**.
- The keys page shows the English engine name "Middle Mouse Button" in the French menu.
- Issue 263 stays open: gamepad navigation, map colours and two machines are not checked.

## 228. Phase 2 — Private games on one PC: the 17 packaged network tests, and a race in the late-join test (issues 250, 254 and 255, 23 December 2026)

**Goal.** Check again, on the current game, invitations, reconnection, score, moderation and lobby. No game file changed.

**Evidence**, Windows Development test package of `4087e6b6` (same `Source/`, `Content/` and `Config/` as `main`
`e57b6f0`), Unreal 5.8.4, one PC, loopback, `Tools/packaged_suite.py`

| Subject | Tests | Result |
|---|---|---|
| Invitations | `private`, `capacity`, `names`, `addresses` | **Passed**: the address alone and a revoked code are refused, a valid code is accepted, a full game refuses; names are cleaned and made unique; no player receives the address of another |
| Reconnection | `rejoin`, `quit` | **Passed**: back after a cut; gives up when the host is gone or the player was removed; stops if the player opens another map; leaving after a hit gives the kill |
| Score and time | `score`, `slowscore`, `time` | **Passed**: same board on both sides (red 10, blue 9) |
| Moderation | `moderation` | **Passed**: kick by a moderator, kick and ban by the host, ban kept after the host starts again |
| Lobby | `lobby` | **Passed**: host and two guests, two matches, home, then a new lobby and a third launch |
| Match and network | `restart`, `views`, `conditions`, `pings` | **Passed**: 2 restarts with no widget lost or doubled; same match seen by all, one player at 368 ms median and 5.13 % loss in |
| XP | `xp` | **Passed**: host 15 kills and a win = 300 XP; client 5 kills and a defeat = 150 XP; export right |
| Late join | `latejoin` | **Unstable: first run failed**, next two passed |

**The late-join failure** was in the test, not in the game. The host began one more restart just as the test stopped
the games: the logs end 0.12 s after the new map came up, too early for its first report, which the test then called
missing. The test now waits up to 45 s for a report in every round, and checks the logs as they were at that moment. A
round that never reports still fails.

| Check | Result |
|---|---|
| `test_packaged_late_join.py`, three new cases (restart just before the end, restart while stopping, no report at all) | **Passed**: 8 of 8 |
| `latejoin`, corrected, packaged, three runs | **Passed**: 3 of 3. None met the race again (2 restarts each), so only the portable cases prove that part |
| `validate_project.py` | **Passed**; the generator smoke tests were skipped here (no numpy) and run in CI |

**Limits and not verified**

- Two PCs, two networks, the restore on a second PC and XP on two machines: **not run**. The owner set them aside on
  23 December 2026 until further notice. Issues 250, 254 and 255 stay open.
- Shipping package: **not run** (it has no test commands).

## 229. Phase 6 — Rights of every file in the Windows package: the audit of section 226 completed (issue 257, 23 December 2026)

**Goal.** Answer the open points of section 226. **Result**: one table, `docs/THIRD_PARTY_FILE_RIGHTS.md`, gives file,
version, origin, conditions, evidence and state (settled or open) for the 32 files of the package, the 54 linked
libraries, the code inside engine modules and the content. The Unreal EULA is still **not read** (HTTP 403).

| Open point of section 226 | Answer |
|---|---|
| Visual C++ 14.50 with Visual Studio 2022 | Allowed for a licensed Visual Studio user: the v14 runtime is common to 2017 to 2026. The owner must confirm that the Community licence covers them |
| Agility SDK, DirectML | DirectML: distribution in games is written in its licence. Agility: the NuGet page calls it a "redistributable runtime"; the separate file list was not found |
| XAudio | Redistribution allowed; the Microsoft guide names the file |
| NVIDIA Aftermath | Allowed for the `.dll` by the Aftermath supplement, under conditions |
| libwebsockets | Epic **did** change the sources and publishes them. The library is very probably not in the Shipping program; notice and link kept |
| Embedded code list | Parts were missing: see the change below |
| Content | 588 files, 586 in the manifest, no missing file, no different SHA; the two others are Epic text files. Package: 0 blocked, 0 unlisted |

**Change**, `Tools/release/third_party_components.json` only (and its test): texts added for SMAA, ShaderFastLibs, the
Open Image Denoise weights, ufbx, Geometric Tools functions, FAAArrayQueue and webgl-noise; the notice of libwebsockets
says that Epic modified it and where; the notice of Eigen says where its source is (MPL 2.0); exact sources for
Visual C++, XAudio and Aftermath.

**Evidence**

| Check | Result |
|---|---|
| `collect_third_party_licences.py`, file names of the Shipping package `a82fb4c` and its linker file | **Passed**: 54 components, 54 libraries, 17 files |
| Same, names of a Development package and a Development linker file | **Passed**: 58 components, 61 libraries, 23 files |
| Portable tests, `Tools/release` and `Tools` | **Passed**: 37 and 222 |

**Limits and not verified**

- Unreal EULA, terms inside the x64 Visual C++ installer, licence file inside the Aftermath download: **not read**.
  The questions for the owner are in section 5 of the document.
- The list of code inside engine modules cannot be proven complete.
- The changed list was **not run** by `make_release.ps1` on a real package. The package `a82fb4c` is older than PRs
  404, 407, 408 and 410: the final package must be made from `main` and audited again.
- `fps.exe` still shows the placeholder copyright of Unreal. No legal review.

## 230. Phase 6 — The licence questions of section 229 answered (issue 257, 23 December 2026)

**Goal.** The owner asked for the unread licences to be read for them, and for the project to follow them. **Result**:
the Unreal EULA (editions 22 and 23) and the Visual Studio 2022 Community terms were **read** in a browser. The answers,
the conditions and the facts only the owner can confirm are in section 5 of `docs/THIRD_PARTY_FILE_RIGHTS.md`.

| Question | Answer |
|---|---|
| Free, noncommercial distribution with Epic's code and examples | Allowed under conditions; no royalty while there is no income |
| PolyForm Noncommercial, CC BY-NC, libwebsockets | Compatible |
| Visual C++ installers | Allowed for an individual or a small organisation |
| MPL files changed by Epic | The package now carries the four source files, in `licences/third-party/eigen.txt` |

**Change**: `PLAYER_NOTICE.txt` and `TERMS_OF_USE.md` state the user terms that the EULA requires (use only inside the
game, no warranty and no liability about Epic's technology); `third_party_components.json` adds the four MPL files.

**Evidence**

| Check | Result |
|---|---|
| `collect_third_party_licences.py`, names of the Shipping package `a82fb4c` and its linker file | **Passed**: 54 components, 54 libraries, 17 files; the four files are in the text |
| Same, Development names and linker file | **Passed**: 58 components, 61 libraries, 23 files |
| Linker file of the Shipping program, engine modules | No module of `Engine/Source/Developer` or `Engine/Source/Editor` |
| Portable tests, `Tools/release` and `Tools` | **Passed**: 37 and 222 |

**Still open and not verified**

- **Six plugin modules** from `Plugins/Developer` and `Plugins/Editor` are linked in the Shipping program. The EULA
  forbids distributing code of Developer and Editor folders and does not exclude plugins. Before any publication: turn
  them off if nothing needs them, build, and check the linker file again.
- The EULA edition accepted for 5.8 on this PC was not checked. The terms inside the x64 Visual C++ installer were not
  read. No legal review.
- `make_release.ps1` was **not run** with these changes: the final package must be made from `main` and audited again.

## 231. Phase 2 — Weapons and crates of Arena are the same for the host and every player (issue 250, 23 December 2026)

**Goal.** In Arena, the host and the players did not agree on three things: the weapon in the hands of a character that
took one from the map, the place of the 13 crates, and which weapons of the map were still there.

| Cause | Correction (C++ only, no asset changed, no new RPC) |
|---|---|
| Taking a weapon left the replicated weapon index on the old one | `ARixeCharacter::RixeShareTakenWeapon`: the server sends the index of the weapon it just gave |
| Each machine moved the crates with its own physics | `URixeSharedProps`: every machine lets the crates down and holds them still |
| Each machine decided alone which weapons of the map were taken | `URixeSharedPickups`: the host decides and replicates it (at most 10 updates a second); the players' games only show it |

**Visible change for the owner to judge: the crates of Arena do not move any more when they are pushed or shot.**

**Test.** `Tools/net_convergence_test.py` now plays Arena too: a host, a player with a bad network, one with a perfect
network, one with an average network who joins during a match, bots, and restarts. The host puts the players on the
weapons of the map, one every 3 s.

**Evidence** (Unreal 5.8.4, one Windows 10 PC; game code `5cc0baa`; later commits change only the test and documents)

| Check | Result |
|---|---|
| `Tools/verify.ps1` | **Passed**: both builds, 112/112 `RIXE.*`, `CompileAllBlueprints` 0 error and 0 warning |
| Packaged suite: gungame, latejoin, views, restart | **Passed**: 4 of 4 |
| Arena, 10 normal packaged runs: weapons in hand, crates, weapons of the map | **The host and the players agreed in all 10**, with 33 to 41 weapons taken in each; late joiner and restarts included |
| Same 10 runs, result of the whole test | First 6: 4 passed, 2 failed on the place of the player's own character (98 and 120 cm, 84 wanted). Last 4: 3 passed and 1 failed with the limit below, 2 passed with the old one |
| Correction of the crates off (`-RixeLooseProps`) | **Fails** as wanted: crates elsewhere |
| Correction of the weapons of the map off (`-RixeLoosePickups`) | **Fails** as wanted: weapons shown that the host had taken away |
| Correction of the weapon index off (`-RixeOldTakenIndex`), 5 runs | **Fails** as wanted, 5 of 5: wrong weapon in hand; the player with the perfect network is put back 283 to 484 times instead of 57 to 78 in the 4 normal runs played beside them |

**The limit that changed.** The host moves a player who is still walking. What they walk during one round trip, plus up to
0.1 s between two lines of the host, is never in the host's trace. The test forgot the 0.1 s. Its limit is now 84 cm or
600 cm/s x (round trip + 0.1 s); it stays 84 cm on a perfect network. It is not an effect of the correction: in 4 pairs of
runs, the largest gap of the average player was 121 cm with it and 136 cm without it. The last 4 runs were judged again
from their logs with the new limit; the first 6 were not.

**Limits and not verified**

- One of the 10 runs still fails: the game of the player with the perfect network wrote nothing for 3.2 s, just after the
  third player's game started on the same PC (4 games, 4 cores). The host and the other games went on. The start of that
  game is the likely cause, **not proven**.
- With an older version of this change, one player had no character of their own during a whole match, once. It did not
  come back in the later packaged runs. The cause is **unknown**.
- With an older version, a lost packet left a taken weapon visible for 1.1 s. The update rate went from 2 to 10 a second;
  it was not seen again.
- Crates are held in every map that has loose ones; only Arena was compared.
- **Not run**: two PCs, a real Internet connection, a Shipping package, 20 players. No cost was measured.

---

## 232. Phase 6 — Developer and Editor plugins kept out of the game program (issue 257, 24 December 2026)

**Goal:** settle the last licence point of section 230. The Unreal EULA forbids distributing Developer or Editor code,
and the Shipping program linked six modules of `Plugins/Developer` and `Plugins/Editor`.

**Changes.** `fps.uproject` keeps 13 plugins in the editor only: the ones that hold the six modules, and the ones that
bring them back. `DefaultGame.ini` no longer cooks `/Interchange/Pipelines`, import presets of the editor: without this
the cook stopped with 12 errors. `collect_third_party_licences.py` now stops a Shipping package that links a module of a
Developer or Editor folder.

**Evidence** (code `fe2c13c`, UE 5.8.4, one Windows 10 PC, not published):

| Check | Result |
|---|---|
| Shipping package | **Passed**: cook 0 error and 0 warning; 750 MB instead of 780 MB for `a82fb4c` |
| Linker file of the Shipping program | **No module** of a Developer or Editor folder; the six are gone |
| Licence tool on that package, without `d3d12SDKLayers.dll` as `make_release.ps1` does | **Passed**: 53 components, 53 libraries, 17 files. Draco is the one that went away |
| Shipping game started with a new profile | Main menu shown, still answering after 75 s, closed with code 0 |
| `Tools/verify.ps1` | **Passed**: both builds, 112/112 `RIXE.*`, `CompileAllBlueprints` 0 error and 0 warning |
| Packaged suite | 25 of 26 passed. `xp` failed 1 run of 3 |

**The `xp` test.** It was run 8 more times on this build and 8 times on the build before the change (`5cc0baa`), in turn:
5 failures with the change, 2 without. The XP and the exported files were right in the runs that failed on the export
message. Two causes, both seen without the change too:

- Export message not read (4 runs with, 1 without): the test reads it about 2 s after the click, and the host of the match
  sometimes needs longer to write the files (up to 3.7 s with the change, 3.8 s without).
- Too few eliminations by the second player (1 of the 3 suite runs, 1 run with, 1 without): their character does not walk,
  and the match can end before they hit an enemy, or before one counts on the page.

Sixteen runs are too few to exclude a small slowdown from the change. The test itself was not corrected here.

**Limits and not verified**

- The final package must be checked again with the same tool.
- In Shipping, only the main menu was looked at; matches were played on the Development test package.
- A Development program still links 19 Developer and Editor modules of the engine and four debugging plugins. The public
  pre-releases v0.1.0-test.1 to test.9 are Development builds; their own linker files were not read. **Owner decision.**
- **Not run**: two PCs, a real Internet connection.

## 233. Phase 6 — Shipping pre-release test.10 replaces the nine Development ones (issue 257, 24 December 2026)

**Goal:** apply the owner's decision of 24 December 2026 ("replace by Shipping"): the public pre-releases v0.1.0-test.1 to
test.9 were Development builds, a configuration that links engine code which the Unreal EULA forbids distributing.

**Published:** [v0.1.0-test.10](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.10), Shipping, commit `b21a603`,
422,405,991 bytes, SHA-256 `4bf4c798672b33c43d9c3ab927c1602bedc91bda688ce49de429167e2d065765`. The nine older
pre-releases are now drafts: hidden from the public, not deleted, tags kept.

**Evidence** (code `b21a603`, UE 5.8.4, one Windows 10 PC):

| Check | Result |
|---|---|
| `make_release.ps1 -Config Shipping` | **Passed**: build, licence tool (53 components, 53 libraries, 17 files; no linked Developer or Editor module), private-file check, start of the extracted copy with a new profile |
| `check_windows_zip.py --require-shipping-layout` on the ZIP | **Passed** |
| `audit_pak_provenance.py` | 266 project packages, 0 blocked, 0 unlisted. Overall result **inconclusive** (exit code 2), as expected with IoStore |
| Two copies of the extracted ZIP, separate profiles | Both processes still running after 35 s; their screens were not looked at |
| Public download without an account | ZIP downloaded in full, **same SHA-256** |
| Withdrawal | The public list shows only test.10; the old test.9 ZIP link answers 404 |

`Source`, `Content`, `Config`, `Plugins` and `fps.uproject` are identical to `fe2c13c`: the tests of section 232
(112/112 `RIXE.*`, packaged Development suite 25 of 26, `xp` unstable) cover the same game code.

**Limits and not verified**

- **Not run**: a match played by hand in this Shipping package. Screen control of the game was requested and got no answer.
  The last Shipping match played by hand is the one of `b42195e` (section 220), on older code.
- **Not run**: two PCs, a real Internet connection, a clean Windows.
- The package data holds no Developer or Editor code, but it does hold descriptor files of such plugins, one `.ini`, and
  12 cooked content packages of `Plugins/Editor/SpeedTreeImporter` (materials and textures). The EULA rule speaks of code
  and modules, so they were not treated as blocking. **Open**: find what brings the 12 packages in and leave them out.
- Known defect [#296](https://github.com/zouavi/FRAYSHIFT/issues/296) is still open.
- Copies downloaded before the withdrawal cannot be recalled.

## 234. Phase 5 — The packaged test suite made more stable (24 December 2026)

**Goal:** remove the causes of the two unstable tests of the packaged suite, `xp` (section 232) and `views` (section 225),
without loosening a limit.

**Causes and corrections** (test code only, except the two Arena defects):

- `xp`, export message not read: the page writes the files in the background, and the test read its message after a fixed
  delay. `rixe.test.datapage` now waits, 60 s at most, until the page no longer says "Export en cours...". What the test
  then demands of the message and of the files is unchanged.
- `xp`, too few eliminations: the test players do not walk, so one of them could wait a whole match for an enemy to come.
  New host command `rixe.test.meet S` (only in builds with `RIXE_TEST_AIM=1`): every S seconds, a living player who sees no
  enemy is put in front of one. The shots, damage, eliminations and XP still come from the normal path.
- `views`: the failures came from two real defects of Arena, corrected by PR 414 (section 231).

**Evidence** (code `201a583`: PR 409 with `main` at `b21a603` merged; UE 5.8.4, one Windows 10 PC; the later merge of
`main`, `a791f73`, brings documents only):

| Check | Result |
|---|---|
| `Tools/verify.ps1` | **Passed**: both builds, 113/113 `RIXE.*`, `CompileAllBlueprints` 0 error and 0 warning |
| `xp` | 5 runs of 5 passed (43 to 62 s). The second player had 4 to 12 eliminations |
| `views` | 5 runs of 5 passed (110 to 143 s) |
| `menubackup`, `restore` | 3 runs of 3 passed each |
| Whole packaged suite, 28 tests, once | **27 passed at the first run, `conditions` UNSTABLE**: 1 of its 3 runs failed (tools of `a791f73`, package of `201a583`) |

**`conditions`, the failed run** (cause of the messages found, defect **not corrected**): every network check of that run
was normal. It failed on six `Accessed None` lines in the log of player A2.

1. 04.12.10:013 the host accepts A2's login; 04.12.10:117, 0.1 s later, it starts its match restart (seamless travel).
2. 04.12.10:747 A2 joins, and the host answers "Client joined but was sent to another level": A2 travels a second time.
3. 04.12.11:835 `BP_ShooterPlayerController`, still in A2's game, builds its HUD while it "has no Player attached":
   `CreateWidget` fails and the Blueprint reads empty values. `BP_FirstPersonPlayerController` does the same 11 ms later.

So a player who joins at the very moment of a match restart can meet this. The run does not show whether A2 had a
character and a complete HUD afterwards; its connection went on. The two other runs did not fail. The changes of PR 409 do
not touch the network, the travel or a Blueprint. The test was not made to accept these lines. Left for the network work of issue #296.

**Limits and not verified**

- The suite is **not fully stable**: `conditions` can fail as described above.
- Five runs without a failure do not prove that `xp` or `views` can never fail.
- A small slowdown of the export from PR 415 is neither proven nor excluded: the test now waits, it does not measure.
- Two events of section 231 were not seen again in these runs, and their causes are still unknown: one game that wrote
  nothing for 3.2 s just after another one started, and one player without a character for a whole match.
- **Not run**: a Shipping package (it has no test commands), two PCs, a real Internet connection.

---

## 235. Phase 5 — A player who joins just before a match restart (issue 296, 24 December 2026)

**Goal:** the `conditions` failure of section 234, and the other rare events left open under issue 296.

**Cause** (engine source and logs, then measured). The host accepts a login and restarts the match before the client has
received the game state of that match. The client's controller therefore never began play. In the next match the host
gives the player a new controller, and the client keeps the old one, without a player, for about a round trip. When the
new game state arrives meanwhile, the engine begins play on both, and the old one's Blueprint builds a HUD for nobody:
the six `Accessed None` lines.

**Change** (`Source/fps/Private/RixeLocalPlayer.cpp`): when a client receives a new controller, it removes the replaced one
if that one never began play. The host destroys it anyway. `rixe.net.DropUnplayedController 0` gives the engine's behaviour
back, for comparisons on one package. No asset and no game rule changed.

**New test** `Tools/packaged_join_restart_test.py` (suite entry `joinrestart`): the host restarts the match 0.1 to 0.9 s
after a login (`rixe.test.restartonjoin`, test builds only) while one client joins ten times. It is inconclusive when the
race did not happen. The first and the last join, without a restart, are the controls for the HUD.

**Evidence** (development PC, Windows 10, UE 5.8.4, test package of `32dc9dc`, host and clients on one PC):

| Check | Correction off | Correction on |
|---|---|---|
| Bad network, 3 series of 10 joins each | **Failed 3 of 3**: 24 races, script errors in 21 joins | **Passed 3 of 3**: 24 races, 0 error |
| Good network, 1 series of 10 joins each | **Failed**: 2 races, errors in 2 joins | **Passed**: 2 races, 0 error |
| `conditions` | failed 1 of 3 (section 234, older package) | 3 of 3 passed |

In all 80 joins, both ways, the player ended with one controller, a character and the same HUD as the control joins. So the
visible effect of this defect was the errors in the log; no broken HUD or missing character was measured.

Verification of `fc7385f` (`verify.ps1`): editor and game builds succeeded, 113 of 113 RIXE automation tests passed,
`CompileAllBlueprints` 0 error, 0 warning, 0 Blueprint that failed to load. Portable tests of the suite and of the new test: 11 of 11.

**The other events of issue 296**

- **Player without a character for a whole match** (once, `f82eee5`): **not reproduced** in 80 joins, 52 of them in the race
  above. That race does not explain it. Cause unknown.
- **Game frozen for 3.2 s after another one started** (once): **not reproduced** in 24 starts of another game beside 2,
  then 3 running games, without rendering. Longest silence 0.32 s; it hit all the games at the same moment while they used
  little processor time, which points to the PC rather than to one game. The cause of the 3.2 s is **not proven**.
- **Client that closes by itself** (15 and 16 December): **not reproduced** in 6 runs (3 Arena, 3 Depot, 2 restarts each,
  runner of PR 351 merged with `main`). Section 181 and the earlier 24 joins found none either. Cause **not proven**, nothing
  corrected.
- **Hitches:** the issue describes none that can be reproduced. Frame times belong to issue 251.
- PR 351 was reviewed: it stops waiting when a game exits and records its first exit code. Its 5 portable tests pass and it
  merges with `main` without a conflict. It changes a workflow, so the owner merges it.

**Limits and not verified:** issue 296 stays open. One PC and loopback only; two PCs, a real Internet connection and a
Shipping package were **not run**. `conditions` passing 3 times does not alone prove the correction, the forced race does.

---

## 236. Phase 5 — Frame cost of both maps at every quality level (issue 251, 24 December 2026)

**Goal:** measure Arena and Depot with bots at the six quality levels, find where the time goes, and keep only the
corrections whose gain is larger than the noise. No gameplay change; Ultra stays at the highest level everywhere.

**Method:** packaged Development build, 1920x1080, listen host with 20 pawns (10 v 10), 60 s per run, 2 runs per case.
GTX 1070, i5-4670K, 16 GB, Windows 10. A correction is judged on **one package**, switched on and off several times inside
the same match, because two matches differ by more than the gains looked for. Mean difference ± standard error.

**Corrections**

| Change | Arena | Depot |
|---|---|---|
| Shown weapon meshes that have no animation tick every 0.2 s instead of every frame (`rixe.perf.WeaponMeshInterval`, 0 = as before), Balanced | frame -0.22 ± 0.04 ms, game thread -0.20 ± 0.04, GPU -0.19 ± 0.06 | game thread -0.24 ± 0.03, GPU -0.24 ± 0.04, frame -0.09 ± 0.08 (within noise), render thread **+0.54 ± 0.28** |
| High preset: anti-aliasing group 3 to 2 | frame -2.01 ± 0.19 ms, GPU -2.00 ± 0.17 | frame -1.70 ± 0.07 ms, GPU -1.69 ± 0.07 |

High changes the picture settings, so before/after pictures of both maps were compared from a fixed view, also magnified:
no visible difference. Lower shadows (3 to 2) also saved 0.55 to 0.84 ms but drew saw-tooth shadow edges: **rejected**. The
other five presets are unchanged.

**Result, mean of 2 runs, before / after** (before: package of `32dc9dc`, same game content as `main` `0641072`; after:
package of `711f19d`, High run with anti-aliasing group 2). The two columns are different matches: they show the state against
the budget, the table above shows the gains.

| Map, quality | FPS | 1% low | Frame p95 ms | Game thread avg ms | Game thread p95 ms | GPU avg ms |
|---|---|---|---|---|---|---|
| Arena, Ultra Performance | 87.5 / 93.1 | 50.5 / 59.2 | 14.3 / 13.1 | 11.3 / 10.7 | 14.2 / 13.2 | 6.4 / 6.1 |
| Arena, Performance | 76.2 / 79.6 | 43.2 / 42.3 | 17.6 / 16.6 | 12.5 / 12.0 | 17.3 / 16.7 | 11.0 / 10.7 |
| Arena, **Balanced** | 78.4 / 80.2 | 47.4 / 49.8 | 16.8 / 16.2 | 12.0 / 11.9 | 16.8 / 16.5 | 11.8 / 11.4 |
| Arena, High | 36.6 / 39.6 | 34.5 / 36.9 | 28.1 / 26.2 | 11.1 / 11.0 | 13.5 / 13.2 | 26.5 / 24.5 |
| Arena, Very High | 30.0 / 30.2 | 28.1 / 28.7 | 34.3 / 34.0 | 11.5 / 12.2 | 14.2 / 14.7 | 32.6 / 32.3 |
| Arena, Ultra | 15.2 / 15.2 | 14.6 / 14.4 | 67.2 / 67.6 | 12.8 / 13.0 | 16.4 / 16.9 | 64.9 / 65.1 |
| Depot, Ultra Performance | 95.5 / 98.3 | 55.5 / 61.4 | 12.7 / 12.1 | 10.4 / 10.2 | 12.7 / 12.3 | 3.5 / 3.3 |
| Depot, Performance | 87.6 / 89.5 | 53.3 / 55.5 | 14.4 / 14.1 | 11.2 / 11.0 | 14.5 / 14.2 | 5.6 / 5.3 |
| Depot, **Balanced** | 87.4 / 90.2 | 50.8 / 56.5 | 14.6 / 13.9 | 11.3 / 11.0 | 14.7 / 14.1 | 6.0 / 5.7 |
| Depot, High | 54.5 / 62.1 | 46.2 / 45.4 | 19.6 / 17.5 | 10.6 / 10.9 | 13.1 / 13.6 | 17.7 / 15.4 |
| Depot, Very High | 42.6 / 42.6 | 38.3 / 38.5 | 24.5 / 24.6 | 10.8 / 10.2 | 13.0 / 12.3 | 22.8 / 22.8 |
| Depot, Ultra | 17.4 / 17.4 | 16.4 / 16.5 | 58.8 / 59.1 | 11.9 / 11.4 | 15.0 / 14.4 | 56.6 / 56.7 |

**Against the budget** (`docs/PHASE2_BENCHMARK.md`, written for Balanced only: frame p95 16.7 ms, 1% low 45 FPS, game thread
8 ms avg and 10 ms p95, GPU 14 ms avg, one frame over 50 ms per minute), both runs after the change:

- **Reached on both maps:** frame p95, 1% low, GPU, long frames.
- **Not reached on either map: game thread**, about 11.9 / 16.5 ms on Arena and 11.0 / 14.1 ms on Depot.
- The other levels have no approved budget. On this GTX 1070, High, Very High and Ultra are limited by the GPU; Ultra gives
  about 15 to 17 FPS.

**Causes**

- **Proven, game thread:** the bodies that follow each character's limbs for bullet hits. Without them (measurement only, it
  breaks combat) the game thread falls by 3.83 ± 0.18 ms, to about 8.2 ms, but the frame by only 0.25 ± 0.07 ms, because the
  render thread and the GPU then limit it. Reducing their cost touches combat: owner decision, see issue 251 and draft PR 333.
- **Measured, GPU:** global light and its rays take 33 ms of the Arena frame at Ultra; anti-aliasing 6 ms at High and Ultra.
- **Partly known:** Arena, Performance, run 1 after the change had 3 frames over 50 ms (106, 73 and 57 ms); run 2 had none. The
  first shows its time in projectile movement, the second in the wait for physics. Six more
  runs on the same package: no such frame in 3 runs with the change, one in 3 runs without it. Why is **not known**.
- Thirteen other engine settings (physics, clouds, interface, animation) gave nothing beyond the noise or were worse: not kept.

**Verification** of `ce0d920` (`verify.ps1`): editor and game builds succeeded, 113 of 113 RIXE automation tests passed,
`CompileAllBlueprints` 0 error, 0 warning, 0 Blueprint that failed to load. Packaged suite on the package of
`711f19d`, host and clients on one PC: 9 of 9 passed (`gungame`, `respawn`, `recap`, `sprint`, `motion`, `display`, `latejoin`,
`views`, `restart`).

**Limits and not verified:** issue 251 stays open. One PC. The High preset was measured by setting the same engine group on
the package, not with a package that contains the new preset. Still pictures do not show stability in motion. One Arena
Ultra run after the change was refused by the measuring tool (a frame over 50 ms at the edge of the window, usual at Ultra) and
run again. No Shipping package, no other hardware.

## 237. Phase 5 — Owner decision on the game-thread target at 10 v 10 (issue 251, 24 December 2026)

**Decision.** Asked to choose between a change that touches bullet hits and a higher target, the owner chose on 24 December 2026
to keep the hits exactly as they are and to raise the target: game thread average with 20 characters at most **13 ms on Arena**
and **12 ms on Depot**, Balanced, instead of 8 ms. The target with 10 characters (8 ms) does not change.

**Against the measurements of section 236** (worse of the two runs after the change; nothing was measured again):

| 10 v 10, Balanced | Average | Target | p95 | Limit |
|---|---|---|---|---|
| Arena | 11.99 ms | 13 ms, reached | 16.65 ms | 10 ms, **not reached** |
| Depot | 11.05 ms | 12 ms, reached | 14.18 ms | 10 ms, **not reached** |

**Still open:** the p95 limit of 10 ms was not part of the question, so it is unchanged and missed on both maps. Issue 251 stays
open until the owner sets it or it is reached.

**Changed:** `docs/PHASE2_BENCHMARK.md`, `docs/PC_COMPLETION_PLAN.md`, and the targets of `Tools/perf_compare.py` with their tests.
No game code, asset or setting. Draft PR 333, which changes how the bodies used for hits are updated, is not needed for the
average target; it was not modified.

## 238. Phase 5 — Owner decision on the game-thread p95 at 10 v 10 (issue 251, 24 December 2026)

**Decision.** The owner set the p95 limit of the game thread with 20 characters, Balanced: **17 ms on Arena** and **15 ms on
Depot**, instead of 10 ms. It completes the averages of section 237. The targets with 10 characters (8 / 10 ms) do not change.

**Against the measurements of section 236** (Balanced, 1920x1080, 10 v 10, worse of the two runs after the change):

| | Arena | Depot |
|---|---|---|
| Game thread average | 11.99 ms, limit 13 | 11.05 ms, limit 12 |
| Game thread p95 | 16.65 ms, limit 17 | 14.18 ms, limit 15 |
| Frame p95 | 16.43 ms, limit 16.7 | 13.99 ms, limit 16.7 |
| 1% low | 48.7 FPS, at least 45 | 56.3 FPS, at least 45 |
| GPU average | 11.42 ms, limit 14 | 5.73 ms, limit 14 |
| Frames over 50 ms | 0, limit 1 per minute | 0, limit 1 per minute |

**Result:** every target is reached on both maps and the causes are recorded (sections 218, 219, 222 and 236): issue 251 can be
closed. This comes from higher limits, not from a faster game. The margin is small on Arena (0.35 ms on the game-thread p95,
0.27 ms on the frame p95).

**Limits:** two runs per map on one PC (i5-4670K, GTX 1070), Development package; nothing was measured again. Not a sign-off of
Phase 2. **Changed:** the same two documents, `Tools/perf_compare.py` and its tests; no game code, asset or setting.

## 239. Phase 5 — HUD with a gamepad, at several sizes and with the chosen colours (issue 263, 24 December 2026)

**Goal:** the open points of issue 263 after section 214: gamepad, map colours, resolutions, menus. The radar, the
pings and the death summary (PR #410) are not redone.

**Found in a package of `main` (`15eceb2`) and corrected:**

| Defect | Correction |
|---|---|
| The pause menu and the lobby could not be used with a gamepad | `FRixePadMenu` (new): Start opens and closes the menu, B closes it, the D-pad, the left stick or A takes the focus |
| The focus was almost invisible | A frame is drawn around the button that has the focus |
| The D-pad could leave a panel for the menu behind it | The focus enters the panel that opens and stays in it |
| B did not close the Graphics, Connect and Friends panels | It closes them |
| The left column of the lobby (ready, start, leave) was out of reach of the D-pad | CLASSES (down) and the preview button (left, down) lead to "ready" |
| No gamepad button for the live scoreboard | View button |
| The team name was drawn over the match clock | One line each, checked by the automation test |
| The red frame shown when hit was drawn over the radar, the death summary and the sound indicator | They are drawn above it |
| The notes under the scoreboard had no background | Dark box |

**Looked at in packages, one PC** (GTX 1070, 1920x1080 desktop), pictures read one by one:

- **Colours:** the official colours and the three colour-blind presets on Arena and Depot, in bright and dark places, also through
  a simulation of each colour blindness (Machado 2009): allies and enemies stay apart. Weakest case: orange or yellow enemies
  next to the orange crates of Arena. No enemy bar is seen through a wall.
- **Sizes:** 1280x720, 1680x1050 (16:10), 1920x1080, 2560x1080 (ultrawide) and 2560x1440, one map and one preset each: HUD,
  scoreboard, menu and end summary, and the ping wheel in most of them; nothing cut, nothing hidden. Left as it is: at 1680x1050 in
  Gun Game the title of the scoreboard touches the line "ENSUITE".
- **Gamepad, simulated input only:** ping wheel (D-pad up, right stick), scoreboard, pause menu, all its panels, sliders, end
  summary. Lobby: top bar, CLASSES page, friends drawer, code buttons, ready on and off, and the match started
  with A, without the test driver of the lobby.
- **`Tools/colours_test.py`** on `0a5b139`: passed; the choice is kept after a restart and is the player's own (host and client).
- **High preset in motion** (anti-aliasing 2 since section 236), both maps, 1920x1080: no saw-tooth edge, no added shimmer; short
  streaks where a surface has just been uncovered, the same at level 3. Successive pictures about 0.1 s apart, not a video.

**Build:** code `c57872a`, UE 5.8.4: `fpsEditor` and `fps` built, automation 114/114, `CompileAllBlueprints` 0 errors and 0 warnings,
256 portable tests, test package made (never published: it contains test commands). The panels and the sizes were looked at on the
earlier commits of this branch (`0a5b139`, `88d0b3d`); the lobby, the red frame, the scoreboard and the home page on `c57872a`.

**Limits:** no real gamepad was connected; two physical PCs set aside by the owner. The bigger sizes are windows larger than the
desktop, not real screens. No gamepad button exists for the chat, voice, interaction or a direct weapon choice, and text
fields need a keyboard (spec/073 asks for all of it). In Gun Game the HUD still shows the red and blue scores.
**Changed:** `RixePadMenu`, `RixeMenuButtons`, the lobby, Connect, Friends and Graphics panels, the scoreboard, the layers of the HUD,
`rixe.test.tap` (axes), automation test `RIXE.Menu.Gamepad`. No gameplay value, asset or setting.

## 240. Phase 5 — Gun Game HUD without team scores (issue 263, 24 December 2026)

**Owner decision (24 December 2026):** in Gun Game the HUD must not show the red and blue scores nor the name of a team, because
everyone plays alone. Section 239 had left this open.

**Done:** in Gun Game the score box and the team name are hidden and the match clock takes their place at the top, above the step
panel. The rule follows the replicated `bGunGame` of `ARixeGameState`, so host and clients apply it, also when the HUD is created
before the value arrives. C++ only: `WBP_RixeHUD` is not changed.

**Checked on code `0c1fefb`, UE 5.8.4, one PC:** `fpsEditor` and `fps` built; automation 115/115 with the new `RIXE.GunGameHud` (real
`WBP_RixeHUD`, both modes); `CompileAllBlueprints` 0 errors and 0 warnings; 256 portable tests; test package made (never published: it
contains test commands). In that package, host and client in 1280x720 windows on loopback:

- Gun Game on Arena, six pictures (first match on both, and after a restart on both): no team score, no team name, clock at the top.
- Team deathmatch on Depot, one picture of the host and one of the client read: scores, team name and clock as before.
- `Tools/match_rules_test.py --case gungame`: passed (host and clients, victory, draw, boards, careers).

**Limits:** loopback on one PC; the other window sizes were not looked at again in Gun Game after this change.
**Other owner answers of the same day:** an on-screen keyboard for text fields with a gamepad is wanted **after 1.0**; the gamepad buttons
for chat, voice, interaction and direct weapon choice wait for the approval of a proposed layout, nothing is coded.
**Changed:** `RixeMatchClock`, `RixePresentation`, `RixeGunGameDirector`, `RixeMenuButtonsTests`. No gameplay value, asset or setting.

## 241. Phase 5 — Team colours, ammunition in digits, own health bar and detailed mini-map (issue 263, 24 December 2026)

**Owner decisions (24 December 2026):** in the team match, allies are green and enemies red on the map and on the overhead health bars;
the ammunition is written in white digits at the bottom right (left in the magazine / size of the magazine) instead of bars; the player's
own health bar is at the bottom centre, green, orange at half health and red when little is left; the mini-map must be detailed, in the
style of Call of Duty. The gamepad layout for chat, voice, interaction and direct weapon choice was approved, then **set aside for much
later**: nothing is coded and it must not be started without a new request.

**Done:** official markers green and red (the player's own choice of colours still wins); new HUD layer `RixeVitals` (health bar and digits;
red from 25 %, a value chosen here); mini-map drawn from a grid of 128 x 128 cells of 50 cm read from the level collision, 64 cells per
frame: walls, cover, floors, view cone, north, direction of each ally. Body colours, team names and scores keep red team and blue team.
**Unchanged rule:** an enemy is on the map only through a ping. C++ only: no asset, gameplay value or network change.

**Checked on code `d57a407`, UE 5.8.4, one PC:** `Tools/verify.ps1`: `fpsEditor` and `fps` built, automation 117/117,
`CompileAllBlueprints` 0 errors and 0 warnings; 256 portable tests; test package made (never published: it contains test commands). In it:

- `Tools/colours_test.py`: passed (official colours, three palettes, own pair, restart, host and client each with their own choice).
- Host and client, 1280x720 windows, loopback, pictures of the team match on Arena and Depot and of Gun Game on Depot: green allies, red
  enemy bar over a blue enemy, own bar green at 80 to 100, orange at 45 and 30, red at 22; digits 30, 26, 13 and 0 of 30; walls and cover on
  both maps; enemy on the map only as a ping. Health, digits and map are hidden during death and come back after the respawn.
- Cost of the whole mini-map, switched off and on four times inside one 5 v 5 match on Arena: 0.10 ms of UI time on the game thread; no
  measurable change of the frame time (0.07 ms, spread 0.06) nor of the GPU time.

**Limits:** loopback on one PC; only the assault rifle and one window size were looked at in the pictures; the player stood still during the
cost measurement; the map reads the level around the player's height, so another floor appears only by the triangles of its players.
**Changed:** `RixeTeamColours`, `RixeTeamColourPanel`, `RixeVitals` (new), `RixeRadar`, `RixePresentation`, their tests, `Tools/colours_test.py`,
`spec/` sections 045 and 088, `UNREAL.md`.

## 242. Phase 5 — Movement, keys, respawn, doors and sounds checked in a package (issue 258, 24 December 2026)

**One defect confirmed and corrected: a sound of the player could be dropped when the sounds of the others filled the 32 voices.** Checks on the test
package of code `d57a407` (same `Source/`, `Content/` and `Config/` as `main` `55f6015`; never
published: it contains test commands), UE 5.8.4, one PC. Keys were pressed by the test commands, not by a hand. Already proven and not run
again: sections 188, 201 (safer spawns), 193 (field of view), 206 to 209 (sprint choice, key conflicts, weapon movement, weapon in hand),
223 (corrections on a slow network), 231 and 235.

- **Movement (Arena, Depot):** walk 570 cm/s in 0.3 s, sprint 855, aim 399, crouched 300 (each 5 % under its set value, as already known). Ramp of
  Depot climbed at a constant 570. Slide on the flat and on a slope, its early end and its cooldown; mantle of a 110 cm crate, walking and sprinting.
- **Keys:** the default keys react, W/Z and A/Q included, and the wheel. Forward, interact, jump, sprint, aim and reload moved to T, F, G, H, J, K: after
  a restart of the game the new keys work and the old ones do nothing (interact: the new key was saved, not pressed on a door).
- **Pause menu:** Escape and M open and close it; the player does not walk while it is open.
- **Respawn after a real death by bots:** 3.01 s, at another start, view exactly along the start, rifle in hand with a full magazine of 30
  (16 shots had been fired before the death).
- **Doors of Arena, no bots:** both leaves open away from the player from both sides, close with E, and open under an oblique aim (8 of 8).
- **Sounds, host and client on loopback (about 50 ms):** slide, jump, landing, weapon change, shots and the end of a reload play as "own" for the one who acts
  and "in the world" for the other 20 to 100 ms later; a door is heard by both; damage only by the victim; an empty magazine clicks. 
  The end of a lost match starts its sound (`MatchLose`).
- **Defect, voices:** in a match with bots, 2853 sounds started a voice and one did not: the player's own `DamageTaken`, in a burst of shots and footsteps
  (limit of 32 voices, the same for all sounds). Rare: none lost in two matches of 10 v 10 (about 40 s each, Arena and Depot). **Correction (`ca1b090`,
  `RixeAudio.cpp`):** the 32 voices limit the sounds of the world only, 8 more are kept for the player's own sounds, which also get a higher priority
  in the engine's own limit. Test aid: `rixe.audio.WorldVoices` (32). **Evidence, package of `ca1b090`, Arena, 10 v 10, about 40 s:** with 1 world voice, 2228 sounds of
  the world were refused and all 100 own sounds started (9 `DamageTaken`); with 32, nothing was refused (2496 and 101 started). Unit test
  `RIXE.Audio.OwnVoicesKeptFree`; `verify.ps1`: both builds, 118/118 RIXE tests, CompileAllBlueprints 0 errors, 0 warnings. The priority was not measured apart.
- **Volumes by kind of sound:** set with the keyboard in the menu; Explosions at 0 % silences explosions only, the other kinds still play.
- **Position corrections, client on loopback, no loss:** six sprints with a slide 5 corrections, six without 5: slides add none. Largest 16 cm on the
  client, 19 cm in the host's lines.

**Limits:** loopback on one PC. Nobody listened to the sounds or held the mouse: issue 258 stays open for that. Not checked: typing in the chat (the test
key does not reach text boxes), the sounds of a won and of a drawn match, the reload start of another player (heard only at its end). A door refuses to open only when the player
stands on the exact middle of the closed leaves, within about 0.2 cm, which was reached only by a test teleport: left as it is.
**Open question for the owner:** jump does nothing during a slide or while crouched (engine default); no approved text says otherwise.
**Prone:** no approved document mentions it (spec 43.3 lists sprint, slide, jump and mantle): not added.

## 243. Phase 5 — Interface: choices kept, French names, larger panels, softer damage frame (issue 263, 24 December 2026)

**Result: each screen was compared with the approved texts, and the gaps found were corrected in the existing screens and seen in a package.** Code `8fd705e`; the pictures were taken in the packages of `bc5a0c7`, `9b51b16`, `96fc6aa` and `8fd705e`, as said below.

- **Choices kept after a restart (gap corrected):** the map, the mode and the weapon models of the menu were lost when the game closed; they now have their own local
  save (`RixeChoixMenu`). Seen after a restart of the packaged game: Depot, Gun Game, AR DUET and PM VAPEUR selected again. Already kept, checked too: main weapon,
  second weapon, accessories (red dot, laser) and skin.
- "Erase my data" also deletes this save and puts the choices back at once, and they stay so after a restart (seen in the packages of `96fc6aa` and `8fd705e`). `PRIVACY_RULES.md` lists it.
- **French only (gap corrected):** the names of the keys in Settings and in the hints were the English names of the engine; the class table had English weapon names. No approved text
  names the languages of the interface (spec 31.1): French is the only one, English is a question for the owner.
- **Accents (gap corrected):** about 40 messages about the data, the blocked players, the backup and the crosshair had no accents ("donnees effacees"). Corrected; the message after
  erasing the data was seen in the package of `8fd705e` and fits its page. The other messages were corrected in the code and not looked at one by one.
  Both packaged backup tests passed again on this package (`packaged_restore_test.py`; `packaged_menu_backup_test.py` on its second run: the first one still waited for the old text
  "Restaure depuis", corrected in the test).
- **Panels (gap corrected):** the private match, friends, data and bug pages were drawn small at 1280x720; they are now 1.4 times larger and stay inside the window at
  1280x720 with the interface at 100 % and at 120 %.
- **Accessibility, spec 22.3 (gap corrected):** the approved text asks for flashes to be reduced or turned off. The choice of weapon movement "reduced" now also
  softens the red damage frame, live and without another setting. Packaged client, 48 hits from a host: strongest frame at the edge of the pictures +194 (red against
  the two other colours, 0 to 255) normally, +68 reduced, so 35 % as set. The frame stays visible: the player still knows that he is hit.
- **Classes page:** the weapon table touched the bottom buttons at 1280x720. A first correction made it worse (3 pixels over the buttons, package of `bc5a0c7`); the rows of the page are now
  closer together. Package of `9b51b16`: about 32 pixels free between the table and the
  buttons at 1280x720, in the home menu and in the lobby; also free at 1280x720 and 1680x1050 with the interface at 120 %.
- **Private match panel after its enlargement:** with a simulated gamepad every control row, `Ajouter` and `Fermer` are reached and pressed, and B closes it; with the keyboard Tab
  moves and Escape closes. From the field `Nom`, down does nothing (nothing is under it): go right first.
- **Already correct, seen again:** Gun Game at 1680x1050, "ENSUITE" does not touch the scoreboard title (section 240). Home, lobby, profile, statistics, graphics, controls and sound pages at
  1280x720 or 1680x1050: French, nothing cut.
- **Not run again, proven before:** simulated gamepad in all menus and in the lobby at five window sizes (section 239 and pull request 423), HUD (240, 241), statistics export (202, 224), colours (214, 239), menu and HUD
  size (204), display confirmation (203), bug report (205), encrypted backup (225), keys kept (207, 242).
- `verify.ps1` on `8fd705e`: builds of `fpsEditor` and `fps` succeeded, 119/119 RIXE tests, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load.

**Limits:** the menu choices are not part of the encrypted backup. One PC, simulated input, pictures looked at by the assistant; nobody used a physical gamepad. The accessory buttons are greyed after a second weapon is chosen,
because accessories belong to the main weapon: choose the main weapon again to change them. Nothing on the page says so. The three-dimensional weapon preview in the lobby stays
planned (spec 45). Chat translation and the stream mode come after 1.0 (PC scope of 12 December).

## 244. Phase 5 — Career: match history, contribution, sound output check (issue 255, 25 December 2026)

**Result: the approved parts of the statistics that were missing are in the existing screens, and their numbers were compared with the scoreboard in packaged matches.** Code `c6f4968`,
package `dev-c6f49689-aim`, one PC, a host and a client.

- **Match history (spec 36.4, 46.3; was missing):** "Historique des parties" in "Mes données": totals per map, mode and side, then the newest matches. The number of matches is always written; no
  percentage under 10 matches. Period filter, switch on or off, delete. At most 500 matches, on the PC only (`Saved/RixeLocal/Matches.txt`, listed in `PRIVACY_RULES.md`): no name and no address of anybody.
- **Career (spec 3, 55.5; was on the scoreboard only):** assists and contribution are now summed. Old saves load. XP values unchanged (10, 100, +50, 1000 per level).
- **Export (spec 65):** the period now applies to the matches; a third file lists them. The encrypted backup holds the history; the short `RIXE1;` code does not; the full erase deletes it.
- **Sound output check (spec 67.2; was missing):** choice of the device, test on the left, on the right and on both, in the sound panel. The device choice lasts for the session.
- **Defect found by the packaged matches and corrected:** the death that ends a match was on the scoreboard but not in the career of the player who died (Gun Game: 5 against 4). The bots of a
  match were always written as 0, and the dates of the history followed the language of the engine.
- **Packaged matches (`packaged_match_history_test.py`):** two complete runs, each with 2 Arena, 1 Depot and 1 Gun Game match, then a match left early and a restart of both games. In every match the stored line equals the scoreboard on the host and on the client (kills, deaths, assists, contribution, result), 18 bots on both; XP = 10 x kills + 100 x matches + 50 x wins; the career survives the restarts; the match left early is not in the history; Gun Game stays apart without XP; three export files; the page lists every match. First run 67 of 68: the test expected the sound tests in another order than its own clicks (test corrected, same package). Second run 68 of 68: host 107 kills, 14 deaths, XP 1520; client 40 kills, 9 deaths, XP 700.
- **Other packaged tests on the same package:** `score`, `gungame`, `xp`, `restore`, `menubackup`: 5 of 5 passed.
- `verify.ps1` on `c6f4968`: fpsEditor and fps built, 125/125 `RIXE.*` tests, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load. The later commits change only the Python test and the documents.

**Limits:** one PC, bots and aim made by test commands. A match left before its end is not in the history; its kills and XP stay in the career. The number of bots is the highest one seen in the last ten seconds.
The sound tests prove that the game played them on the chosen side, not what a person hears. Not done, no approved values or later than 1.0: types of matches (official, private, community, training),
comparison with one's own recent matches, the extra graphics options of spec 30.3 to 30.7, microphone check (67.1). Issue 255 stays open: real matches between several PCs were not played.

## 245. Phase 5 — Arena and firing range at player eye level (issue 293, 25 December 2026)

**Result: Arena has recognizable landmarks, varied near surfaces and finished dummies; the firing range has target stands and readable distance boards. No measurable frame-time cost.** Code `e1928f3`,
package `dev-e1928f3e-aim`, UE 5.8.4, one PC (GTX 1070, i5-4670K, 1920x1080). Depot is not part of this change.

- **Arena:** one landmark per side (south: hangar gate and brick-red fuel tower; north: pressure door and spherical tank; east: travelling crane and turbine intakes; west: dark control tower), a ring of
  light over the centre, sector numbers; edge trims, ribs and pipes on the walls; the white dummies have an orange band and a belt; dark pads with an orange edge.
- **Firing range:** ribs, pipes and plinth on the walls, dark back wall, title board, distance boards on both sides (10, 20, 35, 50, 70 m), rings on the targets, low posts beside them. The first posts were 3 m high and
  cut the 35 m boards from the firing line (seen in the package of `267a7ba`): lowered to 1.2 m, boards free in the package of `e1928f3`.
- **Nothing changes in play:** the pieces are created at map load, without collision, overlap, navigation or shadow; the map files, cover, starts and paths are untouched. Test `RIXE.SceneDetail.Passive`.
  `rixe.art.Detail 0` hides them for a comparison.
- **Pictures:** same fixed cameras before and after, Balanced and High, in the editor (`Tools/rixe_map_shots.py`: 7 cameras on Arena, 6 on the range); in the package, from the start points with the detail on and off.
- **Cost, detail switched on and off inside one match (3 cycles):** Arena 10 v 10 Balanced frame -0.06 ms (spread 0.68), GPU +0.10 (0.15); Arena 10 v 10 High frame -0.01 ms (0.35): inside the noise (package of
  `267a7ba`, same Arena code). Range Balanced 7.91 ms with the detail and 0.43 more without it; High 19.67 and 0.70 more without it: the boards and walls hide a part of the clouds. The switch does not cover the
  finishes chosen at map load (same material).
- **Arena 10 v 10 compared with the work of issue 251 (sections 236 to 238), another match, 90 s:** Balanced 79.0 FPS (80.2 before), 1% low 49.9 (49.8), frame p95 16.2 ms (16.2), game thread 12.0 / p95 16.5 (11.9 / 16.5),
  GPU 11.8 (11.4), no frame over 50 ms: inside every agreed limit. High 38.6 FPS (39.6), GPU 25.1 ms (24.5). Two matches can differ by 1 ms.
- `verify.ps1` on `e1928f3`: fpsEditor and fps built, 126/126 `RIXE.*` tests, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load. Packaged tests `score`, `gungame`, `respawn`, `latejoin`, `views`: 5 of 5 passed.

**Limits:** pictures looked at by the assistant, not by players. The player mannequins stay white. The passive test uses empty worlds: the trims, boards and stands of the real maps were only seen in pictures. Only one PC and one graphics
card. Depot (entrances, eye-level materials, players between sun and shadow) is a separate change: issue 293 stays open.

## 246. Phase 5 — Depot railway hall at player eye level (issue 293, 25 December 2026)

**Result: Depot is a railway hall (brick, stone, steel, glass roof, locomotive) placed over the existing level without any change to its gameplay parts. Balanced stays inside every agreed limit; High costs about 2.4 ms of GPU time more.**
Code `7001a33`, package `dev-7001a335-aim`, UE 5.8.4, one PC (GTX 1070, i5-4670K, 1920x1080). Pull request open for the owner: it changes the provenance manifest.

- **Origin:** models, textures and tools taken over from the local rail work of 16 and 17 December (that worktree was only read). 64 new assets (56 MB) made by the scripts `rixe_hall_models.py`, `rixe_hall_textures.py`
  (calculated noise, no imported image) and `rixe_hall_import.py`. No outside asset. The owner confirmed on 25 December 2026 that the hall is an original RIXE work: the 65 manifest entries are classified as such, CC BY-NC 4.0.
- **Gameplay unchanged:** the 230 parts, 12 starts and the navigation volume are the same (hash in `test_depot_hall.py`); 138 visual pieces added, none solid. The old runtime dressing is no longer drawn on Depot.
- **Interior entrances, eye-level materials, players:** 10 lamps, brighter shade and lower exposure; brick, stone, wood, metal and concrete vary at eye level; entrances can be read from the yard, and the mannequins stay visible in sun and in shade.
- **Pictures:** 7 fixed cameras before and after, Balanced and High, in the editor; Balanced and High from a start point in the package.
- **Frame times, Depot 10 v 10, 90 s, package with the hall against the package before it (order new, old, old, new for Balanced):**

| Preset | Depot | FPS | 1% low | Frame p95 | Game thread avg / p95 | GPU avg | Frames over 50 ms |
|---|---|---|---|---|---|---|---|
| Balanced | hall | 87.6 / 88.1 | 54.6 / 54.2 | 14.5 / 14.5 ms | 11.2 / 14.8, 11.1 / 14.7 ms | 6.5 / 6.5 ms | 0 / 0 |
| Balanced | before | 84.8 / 90.3 | 42.7 / 53.6 | 14.5 / 13.8 ms | 11.7 / 14.7, 11.0 / 14.0 ms | 5.7 / 5.8 ms | 4 / 0 |
| High | hall | 54.6 | 45.8 | 19.6 ms | 10.6 / 13.2 ms | 17.6 ms | 0 |
| High | before | 62.8 | 49.4 | 17.4 ms | 10.6 / 12.9 ms | 15.2 ms | 1 |

- **Limits agreed in the work of issue 251 (Balanced 10 v 10):** all held (game thread 12 / 15 ms, frame p95 16.7 ms, 1% low 45, GPU 14 ms, one frame over 50 ms per minute). No limit was agreed for High.
- **Correction after the first measure:** volumetric fog cost 1.85 ms in High (GPU time per pass) for little to see: switched off on this map. Floors, tracks, drains and the distant town no longer cast a shadow: no measurable gain, but the
  warning "[VSM] Marking Job Queue overflow" is gone from the four packaged logs (it was in each one before).
- `verify.ps1` on `7001a33`: fpsEditor and fps built, 126/126 `RIXE.*` tests, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load. Portable tests: 268, the generator smoke tests run in the CI only (no numpy here).
- **Packaged tests, same package:** `score`, `gungame`, `respawn`, `latejoin` passed. `views` is **unstable, not passed**: on this package 3 runs of 6 failed on Arena and 1 of 3 on Depot; on the package before the hall 1 of 3 failed on Arena and 1 was inconclusive. The failures differ each time
  (a character seen up to 2 s too long, a player off the path of the host, a gap of 2 s) and several come with a stall of the connection of 0.5 to 1 s. This branch changes neither Arena nor network code, and the test failed before it, but
  so few runs cannot prove that the rates are equal. The cause was not found.

**Limits:** pictures looked at by the assistant, not by players. One PC and one graphics card. One measured run per version in High. Cover, starts and sightlines are proven by the unchanged solid parts, not by a played comparison: the visual
pieces have no collision, and nobody searched every angle for one that hides a player. Issue 293 stays open until the owner has looked at the maps.

## 247. Phase 5 — Weapon on the screen: framing, sprint pose, landing, breath (task 11, 25 December 2026)

**Result: the weapon takes less of the screen at the hip, is lowered while sprinting, dips at a landing and breathes at rest. No damage, rate, spread, delay or speed changes.**
Code `947a1f1` (view code `cb9bad6`; the later commit only changes the test command and `UNREAL.md`), UE 5.8.4, one PC (GTX 1070, i5-4670K).

- **Framing:** the lens of the first-person model at the hip is 82 degrees; it goes back to the lens of the weapon's sight while aiming. This is a lens for the drawing only: bullets do not use it. From 88 degrees the end of the sniper's stock shows at the bottom right.
- **Sprint pose:** the weapon comes down in 0.22 s and is back in 0.12 s, before the shortest sprint-out delay (150 ms), so no shot starts from the low pose.
- **Landing and breath:** up to 1.6 cm and 1.2 degrees after a fall, nothing for a stair step; 0.1 cm and 0.15 degrees of breath, gone while aiming or running.
- **Reduced movement (spec 75.3):** no breath, landing or walk sway; the sprint pose keeps the same reduced share as the draw and the reload.
- **Known effect:** on the host, a bullet starts at the socket of the drawn weapon, so a shot in the third of a second after a landing starts up to 1.6 cm lower, and up to 0.1 cm with the breath. The walk sway already did this. For that reason the constant rest offset of the
  local weapon work of December was **not** taken over.
- **Test corrected:** `motion_test.py` failed on the package of `cb9bad6` (0.44 cm, limit 0.05). The first sample after a switch still held the breath of the previous choice; 0.15 degrees at the distance of the pivot gives that figure. The command now starts to measure once the
  new choice is drawn. The limit is unchanged.
- `verify.ps1` on `947a1f1`: fpsEditor and fps built, 126/126 `RIXE.*` tests, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load.
- **Packaged tests on `dev-cb9bad63-aim`:** `score`, `gungame`, `respawn`, `latejoin` passed. `views`, known to be unstable (section 246): 2 invocations of 3 passed, the third had one failed and one inconclusive run.
- **`motion_test.py` on `dev-947a1f17-aim`:** 2 runs of 2 passed. Normal 2.49 and 2.44 cm while walking, reduced 0.00 cm and 0.00 degrees, camera never moved. The other packaged tests were not run again on this package: only a test command differs.

**Limits:** pictures looked at by the assistant, not by players. The pistol's sprint pose turned to the left comes from Epic's animation and was the same before. No new reload or inspection animation. One PC.

## 249. Phase 5 — Estuaire: finished surfaces, light, shadows, complete matches (task 12, 25 December 2026)

**Result: Estuaire keeps its layout and its late-afternoon lock, with finished surfaces, readable shade and no overexposed hall. It stays outside the rotation.**
Code `1370368`, package `dev-estuaire2-aim` (private), UE 5.8.4, one PC (GTX 1070, i5-4670K, 1920x1080). Section 248 belongs to the open PR 432.

- **Look:** added when the map starts, on a host and on a joining client; the level file and all assets are unchanged. Panelled concrete and plates, sea and horizon without the gap line, lamps, pipes, gate and machinery detail. The parts have no collision, no effect on navigation, no shadow.
- **Light:** low warm sun, shadow distance 90 m with finer near cascades, exposure -0.35, more sky light in the shade.
- **Defect found in the first version (`c1e59b7`) and corrected:** in High the shade of the camps was darker than on the original map (mean luminance 23 instead of 53, on 255). Now 55; the lit wall is 163 instead of 215.
- **Reference:** started with `-dpcvars=rixe.art.Detail=0`, the map is exactly its file. 16 pictures before and 16 after from the same eight cameras, Balanced and High.
- **Balance:** the layout is mirrored and was not changed. Three complete bot matches of 10 v 10: original map 94-100, `c1e59b7` 89-100, final code 100-96 (5 min 42 s, 214 spawns, 7 hit within 3 s, 0 killed within 5 s), then a seamless restart. No bot stuck, no fatal error or ensure. Bots mostly
  cross by the hall (final: 89 of 101 crossings); this comes from the roam query shared by all maps, not changed here. Figures: `Estuaire-Bilan-Equilibre.md`.
- **Rotation:** version 1.0 is approved with Arena and Depot only (`DECISIONS_PC_SCOPE_2026-12-12.md`), so menus, lobby and rotation are untouched. A question for the owner is recorded.

| Preset | Estuaire | FPS | 1% low | Frame p95 | Game thread avg / p95 | GPU avg | Frames over 50 ms |
|---|---|---|---|---|---|---|---|
| Balanced | finished | 93.0 / 91.3 | 57.4 / 47.9 | 13.32 / 13.74 | 10.67 / 13.43 and 10.83 / 13.73 | 6.28 / 6.30 | 0 / 0 |
| Balanced | original | 94.0 / 93.7 | 59.3 / 57.1 | 13.20 / 13.25 | 10.59 / 13.34 and 10.61 / 13.45 | 6.26 / 6.24 | 0 / 0 |
| High | finished | 59.0 / 58.9 | 50.6 / 50.8 | 17.88 / 17.80 | 10.11 / 12.36 and 10.21 / 12.44 | 16.26 / 16.30 | 0 / 0 |
| High | original | 60.8 / 60.8 | 50.6 / 51.0 | 17.29 / 17.26 | 10.23 / 12.46 and 10.25 / 12.60 | 15.79 / 15.79 | 0 / 0 |

Order finished, original, original, finished; 10 v 10, 90 s each; times in ms. Balanced is inside the limits agreed for issue 251 in the four runs. High costs about 0.5 ms of GPU time more than the original map; no limit was agreed for High.

- `verify.ps1` on `1370368`: fpsEditor and fps built, 126/126 `RIXE.*` tests, CompileAllBlueprints 0 errors, 0 warnings, 0 failed to load.
- **Packaged tests on `dev-estuaire2-aim`:** `score`, `gungame`, `respawn`, `latejoin` passed. `views`, known to be unstable (section 246): 3 invocations, 1 passed, 2 had one failed run of 3. Not counted as passed.
- **Host plus joining client on Estuaire (package, same PC):** both ended with exit 0, the client sees the finished map, no fatal error or ensure.

**Limits:** pictures looked at by the assistant, not by players. Balance seen with bots only. One PC, two frame-time runs per case; other presets and frame times on a joining client not measured.

## 250. Phase 5 — Repair and connection check tools (task 14, 25 December 2026)

**Result: both tools work on Windows on one PC. They are outside the game and outside the 1.0 package; the owner approved merging them as separate programs on 25 December 2026. Shipping them still needs approval.** No game source, asset or setting changed, so no Unreal build was run. Section 248 belongs to the open PR 432.

- **Scope:** spec 44.1, 61 and 66 are approved features, but `DECISIONS_PC_SCOPE_2026-12-12.md` does not name them for 1.0. Dedicated server not started. Details and open choices: `docs/REPAIR_AND_CONNECTION_TOOLS.md`.
- **`rixe-integrity repair`:** replaces only damaged files from a local copy, checked by SHA-256 before and after the copy. Added here: rollback manifest and printed command, lock against two repairs at once, disk space reserved first, `--apply` refused without a pinned hash.
- **Defect found on Windows and corrected:** a read-only damaged file could not be repaired.
- **`rixe-netcheck`:** loss, delay and jitter to a responder on a second UDP port. Now listens on this PC only unless the host chooses otherwise; no network or an unknown name gives "test unavailable" instead of an error; same delay limit as the in-game warning.
- **Tests on Windows:** repair 32 unit and 3 command-line tests, connection check 18 tests (12 runs of 12), clippy without warnings.
- **Copy of a real package** (`pub-d17cfb7`, 48 files, 1.1 GB): changed byte in a 329 MB file, truncated file, deleted file; process killed during the copy, original intact, next run completed; rollback restored the exact previous bytes; player file and unknown file untouched; the original package still matches its manifest.

**Limits:** connection check on loopback only. No download, signature, quarantine or launcher. Game not started after a repair. Power loss, antivirus locks and other PCs not tested. The required CI check does not run the tests of these tools.

## 251. Phase 6 — Private Shipping ZIP of `9bd404c`: built and checked, match by hand not played (task 15, 26 December 2026)

**Result: the exact ZIP is complete, clean and starts on this PC. No match was played with it: the screen access needed to use its menus was not answered. The matches are proven only with a Development package that has the same game files.** The ZIP is private: nothing was uploaded or published.

**Changes**

- `Config/DefaultGame.ini` (PR 437, `9bd404c`): the template materials of Unreal's SpeedTree importer are no longer cooked. The importer plugin is on by default and loads them in the cooker. The ZIP holds no SpeedTree asset, only the 547-byte plugin descriptor.
- `Tools/packaged_suite.py`: `joinrestart` was called without its required `--logs` folder since PR 418, so it stopped at once and never ran in the suite. Each run now gets a new folder. Two tests added.

**Evidence** — ZIP from `9bd404ccf386946b64a4492e83d2f31202347f0e`, Unreal 5.8.4, Windows 10, one PC (4 cores), 25 and 26 December 2026

| Check of the exact ZIP | Result |
|---|---|
| Win64 Shipping build, `make_release.ps1 -Config Shipping` | **Passed**, exit code 0 |
| ZIP | 447,305,777 bytes, 85 files, SHA-256 `458e2775ee70c347038b37e135c369d00f565ad147fc49189698162f30b023a4`, equal to the `.sha256` file, which was written after the ZIP |
| `check_windows_zip.py --require-shipping-layout` | **Passed**, exit code 0 |
| Licences | **Passed**: 53 components, 53 linked libraries, 17 programs, DLLs and fonts; licence files identical to the commit |
| Visual C++ installers | Same SHA-256 as the Unreal installation, valid signatures, version 14.50.35719 |
| `audit_pak_provenance.py` | 330 project packages, 0 blocked, 0 unlisted, 0 missing notice; exit code 2 (inconclusive), its normal answer for IoStore: not a pass |
| Private files, secrets, test commands | **None found** in the 85 files, the pak and IoStore lists and the programs |
| Content | No Estuaire map, no `FabPrivate`, no `RixeIntegrity` or `RixeNetCheck`, none of the six modules removed by PR 415. The weapon models of PR 432 are not in it (PR open) |
| Compared with test.10 (`b21a603`) | About 25 MB larger: the Depot hall. Only the SpeedTree files are gone |
| Start, new profile (script) | **Passed**: still running after 75 s |
| Start through `fps.exe`, two copies at once, two new profiles | **Passed**: both open for 2 h 06 min without input, answering, then closed normally with exit code 0, no crash folder. Their screen was not looked at |
| Host and client match, Arena and Depot, restart, menus | **Not run**: no answer to the screen access request |
| Clean Windows, second PC, Internet | **Not run** (set aside by the owner) |

| Development package of `9c34390` (same game files as `9bd404c`) | Result |
|---|---|
| Local build, `RIXE.*` tests, `CompileAllBlueprints` | **Passed**: 126 of 126 tests, 0 error, 0 warning |
| Packaged suite | 28 tests passed; `joinrestart` passed after the correction above (10 joins, 8 during a restart) |
| `colours` | Passed, with one inconclusive run |
| `views` | **Unstable, not counted as passed**: 2 runs passed; in the third, 1 of 3 attempts showed a map weapon differently from the host. Older packages do the same |

**Limits**

- A Shipping game accepts no map, address or test command, so its matches can only be played through the menus.
- The launcher `fps.exe` is Epic's prebuilt program and shows a placeholder copyright text in its properties. It was not altered; the game program shows the right owner.
- The game program contains source paths of the build folder, without user name, and the word "Estuaire" in code strings.
- The PC stopped abruptly twice on 25 December, once with no game running. Cause not known; the interrupted suite was run again in full.

## 252. Phases 2 to 7 — Final one-PC regression and requirements table (task 16, 26 December 2026)

**Result: every Windows 1.0 requirement now has a state in [docs/WINDOWS_1_0_REQUIREMENTS.md](docs/WINDOWS_1_0_REQUIREMENTS.md). The tests that were missing on Depot passed, except one: a player who joins during a match restart could keep a HUD drawn twice for the whole match. That defect is corrected. No phase is validated by this entry: only phases 0 and 1 are.**

**The defect**

- Seen in 5 of the 24 joins made during a restart on Depot, in each of the three runs of `joinrestart`: two bullet counters and two HUD widgets until the end of the match. The runs of §§235 and 251 on Arena had not shown it.
- Cause: the client's old controller still has its player in the new world. If the game state arrives first, that controller begins play and builds its HUD. The controller sent by the host then replaces it and builds its own. The first HUD stays on the screen, because the correction of §235 only covered an old controller that had not begun play.

**Changes** ([#439](https://github.com/zouavi/FRAYSHIFT/pull/439))

- `RixeLocalPlayer.cpp`: when the host's controller replaces another one on a client, the HUD widgets already on the screen are removed before the new controller builds its own. The switch of §235, `rixe.net.DropUnplayedController 0`, turns both corrections off for tests.
- `Tools/packaged_join_restart_test.py`: names the extra widgets, counts the old HUDs removed, and answers "inconclusive" when the case did not happen (`--min-old-huds`). Portable tests added.

**Evidence** — Unreal 5.8.4, Windows 10, one PC (4 cores), Development packages with test commands

| Package of `9c34390c`, the game code of `main` at `a8a39b0` | Result |
|---|---|
| Standard rules (100 points, 600 s) and a match of 60 s | **Passed** |
| `joinrestart`, Depot, 3 runs of 10 joins | **Failed 3 times**: HUD drawn twice in 2, 2 and 1 of 8 joins during a restart |
| Two players who join late, Depot | **Passed** |
| `conditions` (delay, loss, lost connection), Depot | **Passed** |
| Two match restarts, Depot | **Passed** |
| Moderation, ban kept after a restart, Depot | **Passed** |
| No client receives another client's address, Depot | **Passed** |
| XP, career and export, Depot | **Passed** |
| Gun Game, full ladder of eight weapons, host and two clients | **Passed** |

| Package of `5c11d651`, the same code with the correction | Result |
|---|---|
| `Tools/verify.ps1`: build of `fpsEditor` and `fps`, automation, Blueprints | **Passed**: 126 of 126 `RIXE.*` tests; `CompileAllBlueprints` 0 errors, 0 warnings |
| `joinrestart`, Depot, correction off, 5 runs, 40 joins during a restart | **Failed as expected**: an old HUD in 4 joins, drawn twice in all 4 |
| `joinrestart`, Depot, correction on, 6 runs, 48 joins during a restart | An old HUD in 4 joins, removed in all 4; never drawn twice. 4 runs **passed**, 2 **inconclusive** (no old HUD in those runs) |
| `joinrestart`, Arena, correction on, 8 joins during a restart | **Passed**; no old HUD appeared in this run |
| Two players who join late, Depot | **Passed** |
| Two match restarts, Depot | **Passed** |

**Limits**

- One PC: no second machine, no other network, no clean Windows, no real gamepad, no match played by hand.
- The private Shipping ZIP of §251 was built before this correction. A new one is needed from the final commit.
- The packaged suite of §251 was not run again in full on the corrected package.
- `views` stays unstable (§251). The early client exit ([#296](https://github.com/zouavi/FRAYSHIFT/issues/296)) was not seen in this regression; it is neither explained nor closed.

## 253. Phases 2 to 7 — Final search for defects and inconsistencies (task 17, 26 December 2026)

**Result: the game code merged from #404 to #440 was read again, the documents and the open issues were compared with it, and every open point of the task reports was followed up. One game defect and three tool defects are corrected. The whole packaged suite passed, 30 of 30, on the corrected code. No phase is validated by this entry.**

**Defects corrected**

- The match history file was read whole, whatever its size. It is now limited to 64 KB, like the career file, with the same reader. A larger file counts as damaged: it is kept under another name and the backup is used. A larger file of a newer version is left alone.
- `views` was unstable (§251) because of a test command, not because of the game. `rixe.test.aim` wrote the career in the log every 5 s, and reading the career waits for the write to the hard disk: the game thread stopped for 0.9 to 2.4 s in the failed runs whose logs were kept, except one (see the limits). The command now skips that line while the write is running. In the game itself only menu pages and the export read the career.
- The suite lost the raw logs of `moderation`, `addresses` and `views`: they now stay in the folder of the run. A portable test checks it for every script of this kind.
- The checksum file beside a release ZIP had a Windows line ending, which `sha256sum -c` takes for a part of the file name. It is now written with a line feed only.
- Two comments gave the wrong order of the HUD layers.

**Explained, not changed**

- One of two idle Shipping games used about 3 processor cores (§251). Measured again, five times 15 s: the game in front used 2.2 to 3.2 cores, the one behind 0.3 to 0.8. The game draws as many frames as it can. Spec 30 lists a frame limit and vertical synchronisation among the custom graphics settings; the game has neither. Adding them is a decision of the owner.
- Dependabot alert on Pillow (`Tools/requirements.txt`): the affected module, `ImageMath`, is not used by the tools, and no corrected version was offered on 26 December.
- The tests of the Rust tools are not in the required check. [#441](https://github.com/zouavi/FRAYSHIFT/pull/441) adds them; it changes a workflow file, so it waits for the owner.

**Evidence** — commit `be3aff5`, Unreal 5.8.4, Windows 10, one PC (4 cores)

| Check | Result |
|---|---|
| `Tools/verify.ps1`: build of `fpsEditor` and `fps`, automation, Blueprints | **Passed**: 126 of 126 `RIXE.*` tests; `CompileAllBlueprints` 0 errors, 0 warnings |
| `RIXE.Matches.File`: oversized file, valid backup, save over an oversized file, oversized newer file | **Passed** |
| Portable Python tests, `split_spec.py check` | **Passed**. The new test of the suite fails with the former suite file, as expected |
| Rust tools, `cargo test` | **Passed**: 82 tests on Windows |
| Packaged suite, Development package with test commands | **30 of 30 passed**, each at its first run |
| `views`, two more runs | **Passed** twice, 3 of 3 in total; no pause above 0.5 s in the logs of the host and of the three clients |

**Limits**

- One earlier failure of `views` is not explained: a client's own character was 428 cm from its path on the host for a moment, and no pause was found in the logs of that run. It did not come back in the three runs above.
- Three runs do not prove that a rare failure is gone.
- An import that starts exactly while the match history is written reads one flag before it waits for the write. This was found by reading the code and was never seen; it is not changed.
- The Python packaged tests and the scripts that generate the maps were run or used, not read again line by line.
- Several other local files (settings, bug report, block list) are still read without a size limit. Only the player's own computer writes them.
- One PC: no second machine, no other network, no clean Windows, no real gamepad, no match played by hand.

## 254. Phase 6 — Private Shipping ZIP of `721ac62`: built and checked, match by hand not played (task 17, 26 December 2026)

**Result: the ZIP of the final code is complete, clean and starts on this PC. No match was played in it. It replaces the ZIP of `9bd404c` (§251), which does not hold the HUD correction of §252. It is private: nothing was uploaded or published.**

**Evidence** — ZIP from `721ac62034a8a6d21b75f6c34d5bd24684fdd320`, Unreal 5.8.4, Windows 10, one PC (4 cores)

| Check of the exact ZIP | Result |
|---|---|
| Win64 Shipping build, `make_release.ps1 -Config Shipping` | **Passed**, exit code 0 |
| ZIP | 447,306,624 bytes, 85 files, SHA-256 `5711bfbce90c78099fa0a406d64b0a501301a9a7b9b49bae0e224505dc5f8310`; `sha256sum -c` accepts the `.sha256` file (corrected in §253) |
| `check_windows_zip.py --require-shipping-layout` | **Passed**, exit code 0 |
| Compared with the ZIP of `9bd404c` | Same 85 file names; the checksum of 84 files is the same; only `fps-Win64-Shipping.exe` differs. The content findings of §251 therefore still hold |
| Licences | **Passed**: 53 components, 53 linked libraries, 17 programs, DLLs and fonts |
| Private files, secrets, removed modules | **None found**; no new search result compared with §251 |
| `audit_pak_provenance.py` | 330 project packages, 0 blocked, 0 unlisted, 0 missing notice; exit code 2 (inconclusive), its normal answer for IoStore: not a pass |
| Start, new profile (script) | **Passed**: still running after 75 s |
| Start through `fps.exe`, two copies at once, two new profiles | **Passed**: both answering after more than 90 s, closed normally with exit code 0, no crash folder. Their screen was not looked at |
| Host and client match, Arena and Depot, restart, menus | **Not run**: nobody was at the PC to give access to the screen |
| Clean Windows, second PC, Internet | **Not run** (set aside by the owner) |

The regression of §253 ran on a Development package of `be3aff5`, which has the same `Source/`, `Content/` and `Config/` as `721ac62`.


## 255. Phases 6/7 - Tiered presentation for Arena, Depot, Estuaire and explicit frame pacing (26 December 2026)

Owner request: improve the three maps visually without changing their gameplay, and preserve the actual selected graphics quality. Source code e17215d (base c913e74). See [map quality finish](docs/MAP_QUALITY_FINISH.md).

- Additional High and Ultra architectural finish layers follow the applied shading group; original PBR material variants and an Estuaire cloud sky are reused from existing resources. An explicit lightweight Estuaire material path is selected only at shading 0; existing quality and capability policies are unchanged.
- Frame limit and VSync controls were added as explicit saved choices independent of presets (spec 30.8).
- Final code: both Win64 Development targets succeeded, all 129 RIXE automation tests passed, CompileAllBlueprints 0 errors/0 warnings/0 failed to load; 272 portable tests and spec consistency passed. One-PC only. A game-only Nanite API compatibility issue was found and corrected before these final results.
- No Content, layout, collision, navmesh, rotation or rights changes. No new packaged ZIP or phase acceptance. 24 real editor captures and three exploratory 6-preset sweeps completed. Ultra retains all 11 groups at 4 and 100% resolution; hardware ray tracing fallback is explicit on this GTX 1070. The differences are visible, but Estuaire Balanced shadow readability was not improved in the sampled patch; AAA/owner visual acceptance, packaged A/B cost, and full-match testing remain open. See map quality report for exact sweep values and limitations.

## 256. Windows map surfaces and visibility (26 December 2026)

Code e017a9b on PR #444. See [visual review and measurements](docs/MAP_QUALITY_FINISH.md). No change to map selection, gameplay or Content. Estuaire remains outside the Windows rotation on this branch.

- Win64 Development editor and game built. RIXE 129/129, Blueprints 0 errors, 0 warnings, 0 load failures, 272 portable tests and spec check passed. Generator smoke tests skipped locally.
- One PC, 24 matched image pairs and three additional angles, 54 short PIE samples across all six presets. Applied groups and scale match the reference, including Ultra at 4 and 100%. Estuaire Balanced shadow sample rose from 67.73 to 79.89. This is a local luminance reading only.
- Ultra peaks above 50 ms reproduced on Arena and Depot. No packaged comparison, full-match sign-off, human acceptance or phase validation. Prior package results still describe the earlier build.

## 257. PC image controls and private Windows comparison (26 December 2026)

PR #444, game code 1cf7f69. See [measurements and remaining integration work](docs/MAP_QUALITY_FINISH.md) and spec 30.9. No rotation or collision change. Estuaire is privately cooked for comparison.

- Win64 game and editor, RIXE 130/130, Blueprints 0/0/0, 272 portable and 18 additional tests, OBJ / PNG generation and specification checks passed. Verified Custom, undo, all shadow tiers, old-format profiles, restart, FOV, display, motion and local backup / restore (commands and menus). 24 matched image pairs and four rail shots. The editor capture warnings are detailed in the report.
- Two private packages and 18 matched preset pairs on a GTX 1070. Ultra kept 100% and group levels 4, without DXR. 546/546 measured frames over 50 ms on Arena, 555/559 on Depot, 0/645 on Estuaire. One pass each, no established performance gain. Human visibility, other hardware, cross-PC validation and distribution remain open. No phase sign-off.

## 258. Intégration privée Windows sur un PC (28 décembre 2026)

Candidat local `codex/integration08`, jeu `335ba73e50e63b801d8c745e77d15e66653dac9d`. GitHub au contrôle du 28 décembre, `main` à `d9d1692`, PR #432 et #444 ouvertes. La base inclut #445 et #447 à #449. La branche locale `main` à `3422605` reste intacte. Aucune fusion distante ni publication.

- 01–04 regroupées dans `2343e41`, avec #444 à `bd825b8`, correctifs et finitions Estuaire, Dépôt, Arène et stand. La décision PC du 12 décembre reste applicable. IoStore contient Arène, Dépôt et le stand d’entraînement, sans Estuaire.
- 05 radar `f8b56be` sur mesures `323157d`. Les 96 mesures précédentes et le gain sur Arène en Ultra performance ne préjugent pas des performances Shipping. Ultra reste coûteux.
- 06 GPU `606f9cf`. Plugins facultatifs FSR et XeSS absents de ce ZIP. Essais précédents avec plugins en Development seulement. Pas de DLSS ni de validation RTX.
- 07 arsenal repris sélectivement de #432 dans `49d01cd`, puis inspection séparée et inclinaison du chargeur. Le SHA de #432 `4c98159` ne figure pas dans l’historique du candidat.
- 08 sur UE 5.8.4, Win64 Development éditeur et jeu réussis, RIXE 137/137 dont 13 graphiques, Blueprints sans erreur, avertissement ni chargement manqué. 273 tests portables, 56 de livraison et 98 Rust réussis (51 Integrity, 29 BugReport, 18 NetCheck). Les tailles et empreintes des 650 assets concordent. 20 messages « Condition failed » au démarrage avant les tests et API obsolète dans RixeAudio.cpp à suivre.
- ZIP privé `FRAYSHIFT-shipping-335ba73-win64.zip`, 444 220 232 octets, SHA-256 `c8ecf36c642be08e0383bb12390ef0a1115495a174bcacef77c1d118836ae978`. Copie locale du script de livraison limitée au SHA candidat et à la base vérifiée. Le script de publication reste inchangé. Structure Shipping, prérequis x64 sans ARM64, notices de 53 composants, 330 paquets projet et 2 758 chemins contrôlés. Un PAK et deux conteneurs IoStore reliés au ZIP, aucune origine inconnue, entrée bloquée ou notice manquante. Les restrictions non commerciales et les conditions propres aux tiers demeurent.
- Lancement par fps.exe extrait avec profil isolé, 1280 × 720, GTX 1070. Menu Graphismes, six préréglages et réglages personnalisés visibles. Passage Équilibré → Ultra 100 % avec message de repli vers Lumen logiciel → Performance. Pendant le match, Arsenal affiche la fiche 2D du RX-7 LANCE. Première vue vide après « Regarder l’arme », modèle visible en cliquant sur « Inspecter », puis retour 2D et seconde ouverture 3D correcte. À reproduire à froid.
- Depuis l’accueil, Multijoueur → Dépôt → Créer un salon privé → Je suis prêt → Lancer la partie. Hôte seul avec bots, manche enregistrée dans Matches.txt sur Lvl_RixeDepot (273 s), retour automatique au même salon, état « Pas prêt », nouvelle confirmation puis seconde manche à 0–0 et 9 min 57 s. Fermeture volontaire après relance, sortie 0. Le raccourci « Jouer en local » associé à l’entraînement Arène n’a pas servi à lancer Dépôt. L’écart signalé à l’étape 03 reste à clarifier. La sauvegarde Ultra contient les onze groupes à 4 et la résolution à 100 %.
- Paquet Development distinct avec commandes de test, jamais à diffuser. Suite Windows sur un PC, 29/30, code de sortie 1. Seul `respawn` est instable (échec puis deux réussites). Le client a vu le fusil du personnage 36758 quatre relevés de suite, puis arme masquée malgré des PV positifs à 06:37:06.961 UTC, mort au relevé suivant. Aucun diagnostic causal établi. Conserver le seuil actuel et reproduire avec traces synchronisées de mort et de réplication. Score, temps, Jeu d’armes, reconnexion, arrivée tardive, relance, modération, cohérence des vues, historique, sauvegarde et restauration passent.
- Preuves locales du 28 décembre sous `frayshift-08-integration-validation/outputs/preuves` et journaux détaillés sous `work`. Seules les phases 0–1 sont acceptées. Phase 2 en cours, phases 3–7 non vérifiées et 8–9 différées. Restent notamment deux PC et réseaux, VM propre, autres GPU, manette, dédié, performances, lisibilité humaine et accords visuel et juridique. Aucun feu vert de diffusion ni validation AAA.

## 259. Candidat Windows 11B du 28 décembre 2026

- Base GitHub vérifiée à la reprise `70e5a81`, intégration locale `cddcac2`. Les travaux de #444, les 37 fichiers d’armes de #432 (dont les six finitions de #319) et la reprise documentaire de #347 sont inclus. Le prototype #356 reste distinct. Ce relevé local ne vaut ni fusion ni autorisation de distribuer une archive.
- Sur `475d5f1`, le premier essai de départ avant la fin échoue. À 16 h 11 min 11 s 602 UTC, le serveur signale une collision de BP_ShooterCharacter_C puis accepte le joueur. Le client sans personnage ne déclenche jamais sa commande après 30 s de possession. L’hôte quitte à 16 h 12 min 47 s 589 UTC. Historique complet 3/4, départ ciblé 5/5. Conserver cet échec séparément de #296, sans modifier les seuils. La nouvelle tentative vise seulement une arrivée distante inactive, avec les règles normales du mode.
- Sur `2361010`, RIXE.MenuButtons contrôle les huit cartes existantes en anglais, chinois simplifié et français. La vérification inclut les valeurs des profils. Le choix de langue reste local. La relecture linguistique, la lisibilité et la validation humaine des cartes restent ouvertes.
- Seules les phases 0 et 1 sont validées. Phase 2 en cours. Estuaire hors rotation. Deux PC et deux réseaux, VM propre, dédié, autres GPU dont RTX, manette et performances restent à vérifier.

## 260. Windows — intégration GitHub et stabilité sur un PC (28 décembre 2026)

La [PR #454](https://github.com/zouavi/FRAYSHIFT/pull/454) a intégré les changements de 11B dans `main` à `4fa6c81e3bee9d69efda082c3b27893727adea3b`. La [PR #455](https://github.com/zouavi/FRAYSHIFT/pull/455) a ensuite centralisé la découverte des tests de livraison, sans changement du jeu, à `e873ace90a70bc642b4b09c9fe74fada242dff00`. Les branches ont été conservées. #444, #432 et #319 sont clôturées par remplacement, pas par abandon des contenus repris. #347 et #356 restent ouvertes pour examen séparé.

- Le **SHA testé en jeu** est `8987d09af2de8b56e08d76b67d11f1a8bb457de3`. Win64 Development éditeur et jeu, 139/139 RIXE et 366 Blueprints sans erreur, avertissement ni échec de chargement, cinq parcours historiques/réseau ciblés réussis. Les changements jusqu'à `e873ace` se limitent aux métadonnées PO, à l'inventaire des traductions, aux tests/outils, à la documentation et aux empreintes Gitleaks. Les quatre ressources de langue cuites ont été vérifiées par empreinte. Les sources jeu, configuration, plugins, autres contenus et scripts de campagne sont identiques. Ce n'est pas une nouvelle compilation des SHA de fusion.
- Campagne Development privée sur ce même paquet, sur un PC : **29/30** verdicts initiaux verts, Jeu d'armes instable (une égalité simultanée prévue par les règles sur trois essais). Retest strict distinct : victoire à la dernière arme et absence d'erreur, sortie 0, 36 secondes. Les 30 scénarios ont donc chacun une preuve réussie, mais on conserve l'instabilité du lot initial. Deux essais Dépôt supplémentaires verts. #296 non reproduit sur les trois parcours (Dépôt à froid, Arène, Dépôt après Arène), six transitions ; aucun départ anticipé ni dump. Cause inconnue, ticket non clôturé.
- Shipping privé du **SHA `8987d09`**, sans commandes de test : 458 117 318 octets, SHA-256 `0f6f8f293617f01735ca96b9aa1339781a1b6e2b3d48f1d055071561e7fb21c1`. Structure, notices de 53 composants, 330 paquets projet et 3 221 chemins contrôlés, aucune origine inconnue, entrée bloquée, non répertoriée ou portrait manquant. Les restrictions non commerciales restent applicables. Trois démarrages du ZIP extrait sur le PC de développement : anglais par défaut, français et chinois simplifié persistants, huit fiches avec valeurs traduites. Salon Dépôt et début de partie avec bots, retour volontaire à l'accueil. Pas de fin de manche Shipping validée ; ni Windows propre ni second PC. Écart de libellé ARSENAL/CLASSES en français à vérifier.
- [#455](https://github.com/zouavi/FRAYSHIFT/pull/455) : 293 tests Python portables + 58 de livraison, génération OBJ/PNG et comparaison des 58 noms de tests, tous réussis sur le candidat ; contrôles GitHub Rust Windows, Linux et Gitleaks réussis avant fusion.
- Prototype Rust [#356](https://github.com/zouavi/FRAYSHIFT/pull/356) testé isolément sous Windows : 12/12 tests, format et Clippy strict réussis ; quatre sauvegardes synthétiques produites par Unreal acceptées, quatre copies mutées rejetées, fichiers originaux inchangés. Parité avec la récupération C++ actuelle et intégration dans le jeu non établies. Ne pas traiter ce prototype comme un correctif intégré.

Seules les phases 0 et 1 restent formellement acceptées. Tests sur deux PC/réseaux, Windows propre/VM, GPU tiers, manette et serveur dédié restent différés. Estuaire hors rotation 1.0, les deux cartes retenues et les deux modes ne changent pas. Finitions visuelles/sonores, mesures de performance, ergonomie et approbations humaines demeurent ouvertes. Aucun ZIP n'est publié et aucun droit commercial n'est accordé par ce bilan.

## 261. Windows P6

Le 29 décembre 2026, sur un PC Windows, les changements de menu, de stand et de sauvegarde graphique ont été réunis sur la base de `dae275b` (#458 et #459 incluses). Le premier contrôle a repéré deux références de traduction décalées. Le candidat Development testé après régénération est `a2a8f7d9689edd534ebf8599659c4d6839c66c8f`. Les preuves précédentes sur `1b0a091` portaient sur 142 tests Unreal et trois scénarios, puis `f046297` a actualisé l’inventaire.

- Éditeur et jeu Win64 compilés, 143/143 tests RIXE réussis. Le journal contient encore 20 erreurs « Condition failed » avant la suite. 366 Blueprints sans erreur, avertissement ni échec de chargement. 293 tests portables et 58 de livraison, cahier fractionné et génération OBJ/PNG réussis. Les chemins, tailles et empreintes Git des 650 paquets source concordent avec le manifeste.
- Paquet privé avec commandes de test, FSR 4.1.2 et XeSS 3.2.2 locaux. L’onglet affiche LOADOUTS, CLASSES et 装备配置 après changement de langue et relance. Au stand, les PV restent sous les panneaux de distance de face et de biais. Impact, chute et réarmement observés avec le HUD. Pas d’acceptation artistique.
- Sur GTX 1070 à 1080p, un balayage Arène des six préréglages donne 97,4 / 81,1 / 74,0 / 35,9 / 28,3 / 14,3 FPS moyens, sans interpolation. Ombres désactivées en personnalisé après relance. Contrôle GPU en sept étapes avec plugins et en repli, transitions FSR, XeSS, Reflex et interpolation AMD. Aucune conclusion sur la latence. Principal et secours graphiques intacts sous verrou puis sauvegarde réussie après déverrouillage.
- Campagne Development sur ce même paquet, **29/30 stables**. Pour éviter le démarrage de FSR sans vue de rendu, 16 lanceurs Python en copie locale ajoutaient aussi `-DisablePlugins=FSR` aux seuls processus `-nullrhi`. Critères inchangés. Fenêtres avec plugins sauf essai explicite de repli. Sur Arène, `views` a mesuré deux intervalles sans relevé de personnage de 2,4 et 3,3 s (seuil 2 s), puis un essai non concluant et un succès. Contrôle indépendant réussi (maximum 0,2 s). Ces intervalles ne démontrent ni disparition visible ni fermeture du client. Deux transitions supplémentaires sur Dépôt sans reproduire #296, qui reste ouverte.
- Restauration par menus et commandes, historique, XP et salon réussis sur profils synthétiques. Gun Game réussi sur trois armes, puis victoire et redémarrage sur les huit armes dans un essai distinct. Dans ce dernier essai automatisé, 154 des 239 apparitions ont subi un impact sous trois secondes. La règle 7 reste injouable sans attaque et animation de mêlée (#262).
- #356 reste un validateur Rust strict isolé. Quatre copies de carrière et de secours du scénario XP acceptées, empreintes intactes. Comparaison antérieure sur 23 cas synthétiques, huit divergences avec le lecteur C++ (encodages, fins de ligne, espace après empreinte, version 01 et deux cas de version future). Conserver le lecteur historique et les protections de récupération. #347 et #360 closes par remplacement, les trois fichiers de RixeBugReport de #360 sont identiques à la base et la CI Rust relève de #452.

Seules les phases 0 et 1 sont acceptées. Restent à juger les visuels (#293), les couleurs en situation (#263), le son et les sensations (#258) et un match humain sur le ZIP exact. Deux PC et réseaux, Windows propre ou VM, dédié, autres GPU et manette sont reportés. Estuaire reste hors rotation. Ces essais Development ne valident ni un nouveau ZIP Shipping, ni sa diffusion, ni des droits commerciaux.

## 262. Shipping Windows

Le 29 décembre 2026, la PR #460 a été fusionnée après validation Linux, Windows et Gitleaks. Les contrôles de main et du miroir jeu-unreal ont réussi au même SHA `f10f6a413f4b03d5361dd1c1b2da04a6d8173645`. Le ZIP privé Shipping de cette révision contient 586 768 446 octets, SHA-256 `7e60055c226caa2de96a7fd6a79b613d20f1571199c10749a96ad685ec8a2a57`. Aucun paquet ni SDK publié.

- Contrôle des fichiers privés, structure et notices réussis pour 55 composants. Le premier audit de provenance a rendu 2 pour les deux descripteurs de plugins et trois fichiers de localisation XeSS. Les cinq fichiers extraits et sept DLL correspondent aux fichiers des plugins locaux. Reprise de la vérification sur le même ZIP avec contrôle des empreintes des cinq métadonnées et des notices AMD et Intel. Résultat 0, 330 paquets projet et 3 226 chemins, aucune origine inconnue, entrée bloquée, non recensée ou portrait manquant. Les restrictions non commerciales demeurent.
- Les 93 entrées ont été contrôlées après extraction. Premier démarrage de contrôle de 75 s, puis vérifications interactives en fenêtre sur un profil synthétique distinct, sans son. Arène par le bouton local. Dépôt depuis le salon privé avec bots, fiche 2D et inspection 3D sur demande. CLASSES à l’accueil en français, ARSENAL en partie.
- Trois lancements interactifs du même profil. Anglais par défaut, français puis chinois simplifié conservés après fermeture. Dépôt a atteint 100–96 pour les rouges. Le bandeau de victoire annonce le retour au salon, le même hôte revient non prêt, puis quitte le salon pour l’accueil. Les bots ont joué la manche, le test n’est pas une validation humaine. Début de match avec bots également observé en chinois sur Arène depuis le salon privé.
- Arène a atteint 100–98 pour les rouges, puis retour automatique au salon et sortie volontaire vers l’accueil. Regroupement des bots sous la passerelle observé en début de manche, puis dispersion. Ce contrôle avec un seul hôte ne remplace ni un client distant ni une partie jouée par le propriétaire. Les validations de §261 restent ouvertes.

## 263. Diagnostic views

Le 29 décembre, sur les journaux des quatre campagnes de §261 (paquet Development `a2a8f7d`, mêmes critères), l'analyse de 35 groupes client/manche relève un intervalle interne maximum de 0,283 s. Les deux intervalles signalés de 2,380 et 3,300 s sont uniquement des queues : le dernier relevé de Quetzal est à 1798523903,243, celui d'Ocelot à 1798523902,323 et le dernier client Axolotl à 1798523905,623. L'analyseur utilisait le dernier relevé de tous les clients comme fin commune alors que les processus étaient arrêtés séquentiellement. Cela explique probablement les deux faux positifs de terminaison. Sans horodatage d'arrêt intentionnel dans ces anciens journaux, conserver leur résultat initial.

- Correction du seul outil `net_convergence_test.py` : enregistrer l'heure commune d'arrêt intentionnel après contrôle des processus, avant le nettoyage, borner la comparaison à cette heure. Les anciens journaux sans marqueur ou avec échec restent conservateurs. Tous les seuils et contrôles du jeu restent inchangés. Six nouveaux cas synthétiques exercent notamment l'arrêt décalé, la perte d'échantillons avant la fin (y compris tous les clients), les anciens journaux et la validité du marqueur ; les 39 tests historiques restent verts.
- Premier nouvel essai du même paquet, après vérification des empreintes : démarrages, deux redémarrages et arrivée tardive réalisés sur un PC, profils synthétiques, rendu et FSR coupés pour NullRHI seulement. Les deux lectures du même journal sont rouges. L'ancien outil ajoutait une queue Ocelot de 4,7 s ; le nouvel outil ne la compte pas, mais conserve les sept autres problèmes Axolotl, dont un vrai intervalle interne de 3,046 s et des écarts de présence, santé et arme. Les autres processus ont 27–28 relevés dans cet intervalle ; aucune cause établie, aucune fermeture reproduite.
- Deuxième essai sans autre commande PC simultanée : plus grand intervalle interne 0,485 s, transitions et arrivée tardive réussies, mais 107 corrections de position pour Quetzal contre 100 attendues (environ 103 avant la fin d'observation). L'ancien et le nouvel outil échouent à ce critère. Ne pas modifier le seuil. Distinguer corrections du test, déplacements imposés par le scénario, charge locale et réseau simulé avant une correction de gameplay.

Ces deux essais échoués sont distincts des 29 scénarios stables de la campagne initiale. Aucun exécutable ni ressource du jeu n'a été changé. #296 reste ouverte. Le correctif de l'outil ne vaut pas validation multijoueur ni validation propriétaire. Le ZIP privé `f10f6a4` de §262 est distinct et inchangé.

## 264. Contrôle réseau et comptage des transitions

Le 29 décembre, PR #463 fusionnée à `0fecdb5460408860424066ef164e318e76b55dc0` après validation Linux, Windows et Gitleaks ; main et jeu-unreal synchronisés, contrôles après fusion verts. Deux fichiers Python seulement ; aucune modification du runtime ni des seuils.

- Sur le paquet Development exact `a2a8f7d`, un premier contrôle à quatre processus est rouge : Ocelot 3,504 s sans relevé intérieur, hôte 1,664 s à un autre instant. Sur Axolotl, un marqueur puis des personnages de l'ancienne manche et deux relevés vides entraînaient un double comptage de transition. Le correctif conserve le marqueur tant que seuls les anciens identifiants sont vus et restaure le secours du monde vide dès le premier nouvel identifiant.
- 40/41 tests avant (échec de la régression attendue), 41/41 après. Relecture du même journal : 264 et 280 relevés des manches comparés au lieu de zéro ; onze erreurs initiales conservées, quatre divergences supplémentaires détectées. Les deux relectures des essais de §263 restent rouges.
- Deuxième contrôle instrumenté réussi, Quetzal 72 corrections, aucun trou brut WHERE supérieur à 0,6 s. 13/14 puis 10/10 grandes corrections sont proches d'un déplacement imposé du même personnage, sans preuve de la cause du nombre total. Les pauses de plusieurs secondes restent inexpliquées ; ne pas assimiler un succès ponctuel à une stabilité globale. #296 reste ouverte. Pas de nouveau test Dépôt, deux PC, Windows propre ou GPU.

## 265. Réapparitions Arène

Sur le code 8855d59327e18cbf32cea7aff71bef49982083a8, huit points supplémentaires du sélecteur serveur (quatre par équipe, six PlayerStart du niveau conservés), avec vérifications d'espace capsule et de navigation. Aucun asset ni aucun seuil modifié.

- UE 5.8.4 : builds Editor et jeu Development réussis, 144/144 RIXE, 0 erreur/avertissement/échec de chargement Blueprint, 301/301 portables et 60/60 livraison, générateurs verts. Copie Development vérifiée fichier par fichier, seuls fps.exe et fps.pdb diffèrent du témoin a2a8f7d. Pas de Shipping ni binaire public.
- Jeu d'armes complet : le témoin rouge d'avant intervention (52 apparitions joueurs, 40 touchées sous 3 s, 25 morts sous 5 s, 49 visibles) est conservé. Candidat : toutes assertions de partie et redémarrage vertes, 65 apparitions joueurs, 29 touchées sous 3 s (44,6 % contre 76,9 %), 17 mortes sous 5 s, 54 visibles, 43 choix de nouvelle destination. Bots : 311/578 touchés, 195 morts, 500 visibles. 257 pièges évités. Ces mesures sur joueurs synthétiques et bots ne sont pas un playtest humain.
- TDM : trois essais candidats et trois témoins, tous verts. Joueurs 0/12 impacts précoces, 0/12 morts précoces, 0/12 visibles dans les deux groupes. Bots candidats : 41/151 impacts précoces (27,2 %), 5/151 morts (3,3 %), 24/151 visibles (15,9 %). Témoins : 35/156 impacts (22,4 %), 10/156 morts (6,4 %), 40/156 visibles (25,6 %). Cette petite série démontre des contrôles fonctionnels verts, pas une amélioration uniforme des impacts TDM. Un contrôle d'infrastructure a été relancé après ajout de la copie exacte de DefaultGame.ini au dossier du lanceur, sans modifier les critères.
- Un seul PC, sessions et profils synthétiques isolés, FSR OFF uniquement pour NullRHI, critères conservés. Les validations de réseau réel, Windows propre, feeling et acceptation propriétaire demeurent ouvertes. Les tests de §264 ne prouvent pas que les pauses réseau ont disparu.

## 266. Protection de graphics.json et de sa copie de secours

Le 29 décembre, revue locale : FRixeGraphicsState chargeait le JSON principal et son secours sans limite, et ne vérifiait pas le champ Version. Risque de lecture trop volumineuse et d'écrasement d'un schéma futur. Le candidat testé 3f838a78d87c3af1163881596f16c6a8f88f5102 borne les lectures et la taille des écritures à 256 Kio ; version 1 ou absence de champ pour compatibilité historique, autre version explicite protégée. Lecture bornée avec octets exacts de sauvegarde (y compris encodage/BOM) ; fichier illisible, trop volumineux ou format non pris en charge non remplacé, y compris si Save est appelé sans Load. Fichier syntaxiquement endommagé borné conservé par renommage. Le lecteur strict Rust #356 reste isolé, sans migration ni couplage runtime.

- Nouveau test RIXE.GraphicsPresets.BoundedReadAndFormat : version courante, ancienne sans version, future/null, principal/secours/secours seul conservés, limite et +1 octet, absence d'octets complets sur dépassement, UTF-16/BOM et rotation exacte du secours. Tests sur dossiers transitoires synthétiques uniquement, aucune ouverture de profils réels.
- Deux essais de compilation UBA (défaut et NoUBA multiprocessus) interrompus par forte lenteur, logs préservés. Reprise séquentielle sans detour et lecture séquentielle des PCH, builds Editor et jeu Development réussis ; warning C4996 audio historique. 145/145 RIXE (nouveau test et secours existant verts), 301/301 portables, 60/60 livraison, générateurs verts. L'inventaire localisation a uniquement ses références de lignes actualisées. Pas de nouveau Blueprint ou contenu ; le contrôle Blueprint de §265 couvre la même interface et les mêmes assets.
- Ceci n'est pas une preuve de coordination entre deux processus indépendants sur un même fichier ni de toutes les situations d'arrêt brutal. Ne pas traiter des fichiers de joueur réels ni déclarer l'acceptation utilisateur, Windows propre ou distribution commerciales.

## 267. Protection de la copie de carrière et diagnostic de compatibilité

Le 29 décembre, revue de Save : si le principal de version 1 est valide, l'ancien code pouvait écraser Career.bak sans examiner sa version, y compris si un autre lecteur avait laissé un backup plus récent. Reproduction sur huit cas synthétiques : futur avant/après Load, sans marqueur v1, en-tête seul, version au-delà d'int32, UTF-16, futur surdimensionné et format inconnu surdimensionné. Build Editor réussi, test CareerFutureBackup rouge (24 assertions : refus absent, octets principal et secours modifiés ; données exclusivement synthétiques). Échec préservé.

- Correctif 561abeb56755bd3826bdff36bf6910ad9181332f : contrôle borné à la rotation de Career.bak avant toute copie du principal. Refuse les sauvegardes illisibles/surdimensionnées ou dont l'en-tête numérique indique une version future, y compris sans marqueur v1. Un secours ordinaire corrompu et borné peut toujours être remplacé par le principal valide. Pas de changement de Load/Parse, de Rust strict ou de bReadOnly permanent ; XP en mémoire conservée, retry possible après préservation explicite du secours. Ce contrôle ne prouve pas une coordination atomique entre processus concurrents.
- Sur la correction exacte : Editor et jeu Development compilés, 146/146 RIXE Unreal dont CareerFutureBackup et CareerBackupFailure ; huit protections vertes (octets intacts et XP 85 conservée), retry après mise à l'écart synthétique des octets protégés, cas de secours corrompu ordinaire vert. 301/301 portables, 60/60 livraison, générateurs verts. Pas de nouveau Blueprint ou contenu. Aucun profil de joueur réel, aucun binaire public.
- Diagnostic Rust distinct (#356) : 69 cas synthétiques du lecteur natif C++ (23 historiques, 35 frontières, 11 paires principal/secours), 75 fichiers intacts par SHA-256, lecture seule et Save refusée ; première comparaison avec diagnostic isolé 28 divergences sur 16 cas. Adaptation du module diagnostique sur comportements observés (encodage, casse, espaces, CR, version), strict validate et CLI inchangés. 22/22 tests Rust offline, fmt/clippy -D warnings verts ; nouvelle comparaison : 0 divergence signalée sur ces 69 cas, SHA intacts. Les paires vérifient le choix et les compteurs du lecteur natif, pas une récupération Rust. Oracle et module d'adaptation sont des copies locales non intégrées ; ce n'est pas une preuve de parité universelle ni une autorisation de migration.

## 268. Vérification du récapitulatif et du build Development courant

Le récapitulatif de mort n'est plus dépourvu de zone touchée dans le code : le correctif bc90442, intégré dans 17adee6 (#454), transporte le résultat tête/corps et l'identité de la victime à partir du projectile vers le serveur, sans inventer une zone pour les dommages de zone ou inconnus. Le test RIXE.Scoreboard.DeathRecap couvre les données et la séparation des lignes. Relecture des quatre journaux Development a2a8f7d de §264, SHA correspondant aux manifestes de la passe : 28 récapitulatifs avec lignes corps, dont 5 comportent également tête ; titre 27 corps et 1 tête. Le test réseau de cette campagne restait rouge pour d'autres critères ; ces journaux texte ne prouvent pas l'acceptation visuelle du HUD en situation. Documents corrigés, aucun changement de gameplay.

- Après §267, paquet Development local issu de 561abeb56755bd3826bdff36bf6910ad9181332f : 53 fichiers contrôlés contre le paquet §265, contenus et plugins identiques, seuls fps.exe et fps.pdb diffèrent. SHA-256 fps.exe 0aef966dc82018291942170b4ae4bc63289679608a7bd4523b66186dd0d59343 ; aucun paquet publié.
- Test packaged_kill_xp_test.py sur Arène, deux fenêtres, un PC, profils synthétiques frais, vrai tir simulé. Exit 0, toutes assertions vertes, aucun bad_line. Hôte 15 éliminations carrière finales, 1 victoire, 300 XP (290 sur page et export avant élimination suivante) ; client 3 éliminations, 1 match, 130 XP. Écrans de données et exports CSV/JSON concordants avec les compteurs à l'instant de l'export, capture et sortie contrôlées. Ni réseau réel distant, ni validation humaine, ni Shipping nouveau.
- Le candidat radar f8b56be a déjà ses trois fichiers source/tests intégrés exactement dans le code courant ; ne pas réappliquer ni annoncer son gain historique de FPS comme un nouveau gain. Restent l'optimisation GPU/CPU/frame pacing sur les trois maps sans dégradation masquée, l'acceptation propriétaire, les tests différés et l'autorisation de diffusion.

## 269. Mesures de performance et contrôle réseau du Development courant

Le 29 décembre, paquet Development 561abeb5-aim de §268, GTX 1070 DX12 1080p, même balayage de six presets que §261, dix secondes par niveau, profils synthétiques. Aucun changement de preset ou contenu, pas de promesse de FPS minima, ni benchmark Shipping. Résultats moyens :

| Carte / paquet | Ultra performance | Performance | Équilibré | Élevé | Très élevé | Ultra |
|---|---:|---:|---:|---:|---:|---:|
| Arène actuel essai 1 | 72,4 | 64,1 | 61,2 | 35,9 | 27,7 | 13,5 |
| Arène P6 référence retestée aujourd'hui | 75,3 | 62,4 | 64,3 | 35,7 | 27,5 | 13,2 |
| Arène actuel répété | 72,0 | 64,8 | 65,5 | 35,8 | 27,7 | 13,5 |
| Dépôt actuel | 81,0 | 68,8 | 65,8 | 47,6 | 32,6 | 13,6 |

L'ancien résultat P6 de §261 aux niveaux bas ne se reproduit pas non plus sur le paquet P6 retesté dans ces conditions. Pas de régression causale démontrée ni de gain uniforme. En Ultra actuel GPU ~73 ms sur Arène/Dépôt contre game thread ~14–15 ms ; en Ultra performance Arène GPU 6,1–6,5 ms et game thread ~13 ms. Estuaire en source mais non cuite dans ce paquet 1.0, hors rotation ; le vrai chemin échoue à charger (aucune mesure), les deux essais mauvais chemins également exclus. Ne pas inventer FPS d'Estuaire.

- Profil écoute locale Arène Ultra Performance 30 s après 25 s : deux pions 155,8 FPS, GameThread 3,41 ms, GPU 4,82 ms ; 8–10 pions 127,4 FPS, GameThread 6,99 ms, GPU 5,79, aucun pic >50 ms. Sur les trames CPU lentes, Animation 3,633 ms, CharacterMovement 1,610, TickActors 1,541. Les scènes/commandes diffèrent du balayage ci-dessus, ne pas comparer leur FPS directement. Prioriser animation/mouvement et GPU en conservant effectifs, gameplay et qualité choisie.
- Profil 90 s à 8–10 pions, score limit de test 1000 : 120,3 FPS, GameThread 7,19 ms, GPU 5,81, p99 16,4 ms, aucun pic >50 ms. Le compteur CSV AIController augmente 15→30 avant GC puis retombe jusqu'à 8 vers 64,74 s, personnage 31→10, mouvements 8–10. L'ancien correctif de durée de vie du contrôleur 0e8dc77 reste présent, le blueprint concerné est identique. Le compteur compte des objets jusqu'à BeginDestroy, cette hausse n'est pas une fuite démontrée. Aucun changement de durée de vie ni fréquence de GC.
- Contrôle réseau instrumenté distinct sur le même paquet actuel 561abeb5 (outil §264, quatre processus sur un PC, NullRHI, profils synthétiques, FSR OFF uniquement pour NullRHI, CPU/frame/bookmark/file et p.NetShowCorrections) : sortie 0, toutes assertions vertes, deux redémarrages et arrivées réalisées, huit groupes client/manche comparés avec intervalle max 0,3 s. Quetzal 98 corrections (<100 mais proche), Axolotl réseau mauvais RTT médian393,5 ms, perte ~5 %, Ocelot réseau moyen RTT médian174,3 ms, perte ~1 %. Traces conservées localement. Un succès ne résout pas les échecs intermittents de §263/264 ni le crash Dépôt #296 non reproduit ; aucun seuil modifié ni prétention de validation sur deux PC. Pas de binaire publié.

Contrôle de confidentialité local (spec 69, outil Rust séparé) : build offline/locked réussi, CLI new/preview/list sur une file et un journal synthétiques dédiés, aucune donnée réelle ni envoi. 13 marqueurs fictifs (e-mail, IPv4/IPv6, profil, valeurs secrètes, chat/voix, nom du journal) absents des trois fichiers du rapport ; ligne informative normale conservée. Ce n'est pas une revue d'un rapport réel, de toutes les formes de secrets, des pièces jointes ni une intégration dans le jeu. Les champs libres restent à relire avant partage.

## 270. Audit cloud et fiabilisation des outils Windows (29 décembre 2026)

Le PC Windows était hors ligne. Audit GitHub à `8fd4f9dd` : 10 tickets et PR #356 en brouillon, main/jeu-unreal identiques. Les bilans locaux §§265–269 restent les dernières mesures réelles ; aucun jeu ni profil local n'a été exécuté dans le cloud. Les trois corrections suivantes portent exclusivement sur les outils et leurs tests.

- [#470](https://github.com/zouavi/FRAYSHIFT/pull/470), candidat `9fbda4c`, fusion `2b7049af` : faux succès de `views` sans statistiques client ou comptage de corrections Quetzal reproduits puis corrigés. Donnée manquante/invalide = INCONCLUSIVE (3), 101 corrections ou trou de 3 s = FAILED (1), mêmes seuils. 24/24 dossiers synthétiques relus via CLI, 46/46 convergence, 6/6 arrêt, 306/306 portables et 60/60 livraison. CI et miroir verts. Les anciennes instabilités réseau ne sont pas déclarées résolues.
- [#471](https://github.com/zouavi/FRAYSHIFT/pull/471), candidat `bc661203`, fusion `64635b9` : 16 lanceurs de la suite empaquetée ont reçu le correctif FSR auparavant local (§261), mutualisé avec le lanceur restauration déjà protégé. Désactivation limitée aux processus NullRHI, chemins avec rendu inchangés. Rouge 22 assertions, vert 5/5 nouveaux tests (inventaire, choix des fenêtres et commande simulée), 311/311 tests portables et 60/60 livraison, contrôle du cahier fractionné. Source/outils seulement, aucun lancement UE dans le cloud. CI verte et miroir synchronisé.
- [#472](https://github.com/zouavi/FRAYSHIFT/pull/472), candidat `5f892e3`, fusion `bb66345` : comparateur six presets fixes et libellés FR/EN/zh, mêmes paramètres exigés et cibles Équilibré inchangées. Inclusion de la trame frontière si dépassement limité (50 ms ou médiane des trames, la valeur la plus grande), rejet des grands stalls à la frontière sans les masquer. Rouge 3 assertions/22 erreurs de sous-tests, vert 35/35 tests de performance, 316/316 portables, 60/60 livraison, cahier fractionné. Six CSV synthétiques 72/73/74/75/96/123 ms relus via CLI sur 60 s ; toutes trames lentes comptées. CI de la PR verte. Aucune nouvelle mesure FPS du jeu : les données synthétiques ne sont pas des benchmarks matériels.
- Vitrine publique vérifiée en lecture seule : réponse HTTP 200 le 29 décembre, page affichant encore test.8 ; son ancien ZIP direct répond HTTP 404. La page de publication test.10 et son ZIP direct répondent HTTP 200 (en-têtes seulement, intégrité du téléchargement non recontrôlée). Le contenu de `main` est à jour sur test.10, la branche gh-pages est ancienne. Le propriétaire a approuvé la correction de la vitrine à 16h56 ; gh-pages avance à `ca7fb700` en intégrant uniquement le fichier index.html test.10 déjà préparé sur main. Contrôle HTTP 200 depuis le PC Windows : vitrine affiche test.10, page de publication, ZIP et fichier SHA-256 répondent 200 (en-têtes seulement). Aucun nouveau binaire publié ni téléchargement intégral vérifié.

**Reprise sur Windows :** commencer par exploiter les traces privées des anomalies réseau §§263–264, sans répéter les tests verts à l'aveugle. Puis optimisation CPU/GPU ciblée par le protocole de §269 et du comparateur corrigé. Les coûts animation/physique déjà étudiés aux §§222 et 236 incluent les corps de collision des bras invisibles, qui participent au gameplay ; ne pas supprimer ces collisions ni retarder les mises à jour des os pour grappiller des FPS, choix propriétaire §§237–238. Les 13 réglages antérieurs non bénéfiques et la baisse d'ombres rejetée (§236) ne sont pas de nouveaux gains à réclamer. Tester à qualité, nombre de pions, commandes et scène égaux, avec captures et timings réels ; cibler uniquement le travail redondant, puis réévaluer les performances. Le protocole multi-configurations (#469) sépare optimisation universelle et essais matériels ultérieurs. Aucun nouveau Shipping, ni acceptation de phase ni test deux PC/VM/dédié.

## 271. Relecture réseau et profils CPU/GPU reproductibles sous Windows (29 décembre 2026)

Le PC est reconnecté. Relecture des cinq anciennes campagnes par #470 : trois FAILED conservés, deux PASSED conservés, 25 fichiers d'origine SHA256 intacts. Nouveau contrôle réel `j4y3aso9` sur le Development privé `561abeb5-aim`, exe empreinte 0AEF966DC82018291942170B4AE4BC63289679608A7BD4523B66186DD0D59343, quatre processus sur un PC, NullRHI, désactivation FSR intégrée #471 exactement une fois, profils synthétiques, traces CPU/frame/bookmark/file. Sortie 0, huit groupes clients/manches, deux redémarrages et arrivées, max 0,3 s sans personnage ; RTT mauvais 401,1 ms, moyen 201,4 ms, Quetzal 91 corrections (seuil 100), aucun LOST. 90/90 corrections Quetzal encadrées appariées, 11/12 >84 cm proches d'un fetch du même acteur (<0,25 s selon les bornes), 17/90 toutes tailles proches. La corrélation ne prouve pas la cause du nombre total. Aucune pause intermittente reproduite sous trace ; conserver les anciennes erreurs et #296, ne pas refaire à l'aveugle. Journaux/traces privés.

Mesures réelles distinctes sur le même package et PC GTX1070, Arène 1080p, 20 pions en mouvement médians, préréglages actifs confirmés par #472, 25 s warmup, fenêtre 60 s de trames entières, score max de test 1000, une mesure par niveau. Ce ne sont ni une comparaison A/B ni des gains de FPS :

| Preset | FPS | 1% low | p95 ms | p99 ms | Game thread moyen (ms) | GPU moyen (ms) | Trames >50 ms |
|---|---:|---:|---:|---:|---:|---:|---:|
| Ultra performance | 91,77 | 58,67 | 13,21 | 15,43 | 10,88 | 5,87 | 0 / 5507 |
| Ultra | 14,60 | 13,90 | 70,51 | 71,52 | 13,45 | 67,71 | 877 / 877 |

Le comparateur accepte les captures lentes sans les masquer (60,006 s et 60,066 s). Sur Ultra, LumenScreenProbeGather 34,710 ms, TSR 6,856, Lights 6,426, RenderDeferredLighting 2,785, ShadowDepths 2,705, LumenSceneLighting 2,295 ; les catégories peuvent se chevaucher, pas de somme. Sur Ultra performance, motion/animation (CharacterMovement moyen 1,801, Animation 2,316, TickActors 1,653 ms ; sur frames CPU lentes 3,091/2,877/1,861 ms). Le goulot Ultra provient surtout du calcul de l'éclairage indirect, sans changement de réglage. Ces mesures identifient les prochaines pistes, pas une amélioration du jeu.

L'outil de diagnostic a été étendu : `--gpu-passes` et rapport de passes GPU par capture dans perf_compare, fenêtres alignées, moyennes/p95/nombre de trames actives, valeurs manquantes/non finies/négatives déclarées indisponibles, aucune somme des scopes. Test initial en échec (flag absent), 37 tests PERF, 318 portables et 60 de livraison verts ; `validate_project.py`, génération OBJ/PNG, cahier fractionné et git diff check réussis. Relecture CLI des deux CSV réels : mêmes nombres de trames et temps GPU, détail des passes confirmé. Aucun changement C++, Content, Config, gameplay ou qualité. Ni test d'autres matériels, ni nouveau Shipping, ni acceptation de phase.

## 272. Dépôt, mesures complémentaires et répétition du retour arrière Windows (29 décembre 2026)

Paquet Development privé `561abeb5-aim`, même PC, 1080p Dépôt, 20 pions en mouvement médians, préréglages confirmés, 25 s warmup, 60 s entières, score max1000, une capture par niveau avec l'outil #474. Ultra performance 94,11 FPS, 1% low60,64, p95/p99 12,70/15,32 ms, GameThread10,61 ms, GPU3,47 ms, 0/5647 trames >50 ms. Ultra14,98 FPS, 1% low14,26, p95/p99 68,38/69,54ms, GameThread12,28ms, GPU66,01ms, 899/899 >50ms. LumenScreenProbeGather41,603ms (p95 42,678 ; 897/899 actives), TSR6,384, LumenReflections3,991. Catégories potentiellement chevauchantes, pas de somme ni comparaison causale entre cartes. Profil Ultra 100% résolution, groupes4, Lumen GI/reflets actifs, RT matériel non disponible GTX1070. Le comparateur publié fonctionne sur Dépôt également ; aucun gain FPS, changement de gameplay ou de qualité revendiqué. La priorité GPU des deux cartes est l'éclairage indirect, CPU animation/mouvement ; ne pas refaire les optimisations rejetées §§222/236–238.

**Retour arrière privé** ([procédure](docs/WINDOWS_ROLLBACK.md)) : ZIP Shipping `8987d09` et `f10f6a4`, SHA et préflight actuels verts, extractions distinctes 84 et 93 fichiers. Sur un PC, profils synthétiques uniquement, les trois démarrages ancien → candidat → ancien sont vivants à 75 s chacun. Huit fichiers générés du profil ancien copiés, backup conservé et égal au SHA après candidat et restauration, copie restaurée vérifiée avant ancien lancement. Les 177 fichiers des deux versions et les deux SHA des archives inchangés. Profil modifié du candidat conservé séparément. Pas de partie ni progression XP réelle ni lecture directe des sauvegardes candidates par ancienne version testée. Aucun profil réel touché et aucun nouveau binaire publié. L'ancien ZIP public `b21a603` a son SHA exact mais le préflight actuel refuse son installeur Visual C++ ARM64 supplémentaire ; essai arrêté sans extraction ni lancement. Ne pas altérer ce ZIP ni promettre une compatibilité de retour arrière avec la test.10 sans décision. Nouvelle publication non autorisée. #257 reste ouverte, Windows propre et deux PC reportés, même périmètre et phases.

## 273. Mise à jour différentielle Rust : démarrage réel privé

Le 29 décembre, outil RixeIntegrity compilé en release Windows Rust 1.100.1, dépendances verrouillées et hors ligne. Copie séparée de Shipping privé `8987d09` (84 fichiers) vers `f10f6a4` (93 fichiers), archive cible 586 768 446 octets : patch de 74 031 547 octets (−87,4 %), 77 fichiers inchangés, 16 reconstruits. Diff 29,28 s, expand 5,32 s, repair 27,36 s, verify 1,94 s, tous codes 0 sur un essai. Après expand, les 84 empreintes de l'installation sont inchangées ; après repair et verify, 93/93 fichiers identiques au paquet cible par comparaison SHA-256 indépendante, zéro anomalie ni inconnu. Marqueur Saved synthétique préservé. Le véritable processus Shipping mis à jour reste vivant 75 s, avec profil synthétique distinct, et les 93 fichiers restent identiques après arrêt ; les deux répertoires sources (177 fichiers) restent intacts. Pas de partie jouée, de profil réel, de téléchargement, de signature ou de distribution publique. L'outil reste séparé du paquet 1.0 ; aucun code runtime ni licence modifié.

## 274. Profil CPU détaillé et suppression d'une dépendance Python

Le 29 décembre, nouvelle trace Unreal Insights du paquet Development privé `561abeb5-aim` (Arène 1080p Ultra Performance, TeamSize 10, hôte local, match 1000/600 confirmé). Région RixeCPU30 après 25 s : 29,998 s, 1909 ticks moteur, export GameThread 1159 timers ; jeu et Insights exit 0. Une alerte métadonnées CPU sans interruption. Moyennes par tick : attente des tâches 3,75 ms, UpdateKinematicBonesToAnim (126701 appels) 2,66 ms exclusives, CharacterMesh0 3,12 ms inclusives, FirstPersonMesh 2,29 ms inclusives, mouvement 2,15 ms inclusives, Blueprint 1,28 ms inclusives, contrôleurs IA 1,11 ms inclusives, bounds squelettes 0,32 ms exclusives. Les scopes peuvent se chevaucher ; ne pas sommer. Les événements nommés ajoutent un surcoût, pas de nouveau FPS comparable ou de gain démontré. Confirme les coûts historiques §222 ; conserver les collisions et la précision d'animation demandées par le propriétaire. Le cache local des bounds et les optimisations ISPC d'animation sont déjà activés par défaut dans UE 5.8. L'async compute Lumen dépend des capacités déclarées par le RHI, ne pas forcer sur Pascal. Aucun changement de preset, gameplay ou moteur.

Audit via [OSV querybatch](https://google.github.io/osv.dev/post-v1-querybatch/) : 72 couples écosystème/nom/version distincts de Tools/requirements.txt et des trois Cargo.lock, une correspondance (Pillow 13.0.0, [GHSA-rr9w-vmjp-9cg9](https://github.com/python-pillow/Pillow/security/advisories/GHSA-rr9w-vmjp-9cg9), modérée, module ImageMath non utilisé par le projet). Pas de version publiée corrigée sur PyPI au contrôle. Remplacement des deux usages Pillow (générateur PNG et validation) par un codec stdlib strict pour PNG RGBA généré, lecture bornée, CRC vérifiées ; aucun asset Unreal régénéré ou modifié. Comparaison indépendante ancienne/nouvelle image avec le décodeur Pillow isolé : 4096×1024, 16 777 216 octets RGBA identiques, SHA-256 des pixels 0a25a24a8c980525b6f72a3e045a7080ad30a5098d8dfdf9542d163cec8c6d1f (conteneurs PNG 88109 et 236012 octets, différence de compression seulement). Six nouveaux tests codec, suite complète dans un environnement Python sans Pillow : 324 tests portables, 60 tests de livraison, exports OBJ et PNG réussis. Requête OSV après retrait : 71 versions, zéro correspondance ou pagination ; ce n'est pas une garantie de sécurité complète ni une vérification privée de l'alerte Dependabot. Aucun changement de licence du jeu, de fichier de joueur, de runtime ni de distribution.

## 275. Couleurs des équipes : preuve des deux cartes

Le 29 décembre, extension du test `colours_test.py` pour sélectionner Arène ou Dépôt, exiger un rapport de carte avec pion réel pour chacun des trois rôles (seul, hôte, client) et isoler les traces et profils synthétiques dans un nouveau dossier. La suite `packaged_suite.py` conserve le cas Arène et ajoute `colours_depot` (31 cas au lieu de 30 par défaut ; anciennes campagnes inchangées). Tests de régression des règles de couleurs et de la suite : 8 + 8 verts. Sur le même paquet Development privé `561abeb5-aim`, Dépôt puis Arène réussissent chacun 14/14 critères : palette officielle, trois palettes, personnalisée, refus des couleurs proches, retour à l'officielle, sauvegarde après redémarrage, client uniquement, hôte inchangé, barres visibles des deux équipes, preuve de carte des trois rôles. Les deux sorties sont 0 ; NullRHI, une seule machine, profils isolés. Aucun changement de couleur, de gameplay ou de contenu. Ce test n'établit pas à lui seul la visibilité humaine en situation de jeu, le test sur une personne daltonienne, les vraies manettes ou deux PC ; #263 reste ouvert.

Contrôle visuel complémentaire sur le même paquet, hors NullRHI : huit captures PNG réelles 1920×1080 (palettes officielle, deutéranopie, protanopie, tritanopie, chacune sur Arène et Dépôt depuis un point de départ fixe), profils synthétiques, deux sorties 0. Le moteur confirme Ultra, tous groupes4, échelle100%, remplacement logiciel du ray tracing matériel non disponible sur GTX1070. Libellés HUD et marqueurs teints visibles, personnages dans plusieurs vues ; l'éclairage et les marquages de décor rouges/bleus restent fixes. Cela ne couvre ni toutes les zones, ni toute variation de lumière ou une simulation/perception humaine du daltonisme ; ne pas assimiler à l'acceptation visuelle de #293/#263. Une barre visible devant un pilier dans la capture Dépôt n'établit pas à elle seule une visibilité hors règles : vérifier la ligne de vue et l'état de dommage avant tout changement.

## 276. Candidat Shipping privé actualisé sur main

Le 29 décembre, nouveau Windows Shipping privé à partir du checkout main exact `765e261118adff5ae688f27f0aeac1e4be8443b2`, sans modification de Source, Content, Config depuis `561abeb5`. Les deux premières tentatives ont été interrompues localement avec les compilateurs en attente et les journaux conservés ; la troisième, configuration de processus sans detour UBA, a abouti. Le cache PCH de 1,88 Go sur HDD a été lu séquentiellement (277,82 s), puis les compilateurs ont repris leur activité. BuildCookRun 888,67 s, compilation 575,01 s (ancien avertissement de dépréciation de Virtual_Accept dans RixeAudio ; pas de correction dans ce binaire), cook 233,42 s, 825/825 paquets, 0 erreur/avertissement cook, stage/archive réussis. Aucun fichier du jeu ou profil réel modifié pour ces essais.

ZIP `FRAYSHIFT-shipping-765e261-win64.zip` 586 770 753 octets, SHA-256 `b3bd296f301dae43bf85a55edc1b41d2d0d08d76cf881abe4675a04242867a24` ; exécutable Shipping SHA-256 `18437d2ac9bc58f233b189799dc8db1fc4861f876f31a04439a0ddfb413aa872` (différent de `f10f6a4`). 93 fichiers dans le contenu et l'extraction, préflight SHA et layout vert ; notices de 55 composants, 56 bibliothèques liées, 23 programmes/DLL/polices ; inventaire 330 paquets projet et 3226 chemins dans les listes, zéro origine inconnue, blocage ou notice manquante. Démarrage réel depuis extraction avec profil neuf isolé : processus vivant 75 s, script exit 0 et checksum écrit après contrôle. Pas de test humain du match, de second PC, de Windows propre, de garantie visuelle/performance ou d'approbation commerciale ; Estuaire reste hors rotation. Binaire privé uniquement, la version publique test.10 n'a pas été changée. La signature et les autorisations de redistribution restent distinctes de cet audit.

Contrôle Rust séparé : manifeste local de la copie zip-content, 93 entrées, SHA-256 `10bbdefea93ca8d127082dad251d01d04e5ce97b0b8443fddaaae4e650d8f69e`. `verify-zip` et `verify` de l’extraction avec empreinte épinglée : 93/93 fichiers, zéro anomalie, codes 0. Le manifeste reste local et non signé, ne constitue pas un manifeste officiel de distribution.

Test différentiel Rust spécifique à ce ZIP : copie isolée de Shipping privé `f10f6a4` (93 fichiers) vers `765e261` (93 fichiers), 91 inchangés, deux reconstruits (exécutable et notices). Patch 14 451 258 octets contre 586 770 753 (−97,5 %), diff 23,56 s, expand 4,56 s, repair 9,67 s, verify 1,65 s, tous codes 0 sur un essai. Même empreinte manifeste que ci-dessus. 93/93 SHA identiques au nouveau paquet avant et après démarrage réel 75 s, marqueur Saved synthétique conservé, 186 fichiers des deux sources intacts. Pas de vrai profil, match, téléchargement ni publication ; comparaison de deux candidats privés, pas de mise à jour officielle.

## 277. #296 : nouvel essai Dépôt et anciens dumps relus

Le 29 décembre, `Tools/packaged_listen_restart_test.py --map depot` sur le paquet Development `561abeb5` (exécutable SHA-256 `0aef966d…`), dossiers utilisateur neufs pour l'hôte et le client, journaux écrits immédiatement (`-forcelogflush`) : réussi en 225 s, deux changements de match, deux joueurs avec leur personnage après chacun, aucun dump, aucune ligne d'erreur fatale. Les deux processus étaient encore vivants quand le test les a arrêtés. La sortie prématurée du client n'est donc pas reproduite.

Trois dumps locaux de Dépôt, encore jamais décrits ici, ont été examinés : un assert `Array.h:1339` au démarrage avec le réglage expérimental `p.Chaos.AccelerationStructureIsolateQueryOnlyObjects 1` (16 décembre), et deux `ensure` de `MTAccessDetector.h` pendant une mesure à un seul processus (14 décembre), sans sortie du jeu. Aucun ne correspond à #296, qui concerne un client connecté, sans dump.

Indice déjà connu (§181) : un arrêt forcé par le test laisse le même code 1 et aucun dump. Cela reste compatible avec l'arrêt externe envisagé dans #296 le 17 décembre, sans l'établir. Aucun code du jeu n'a été changé ; #296 reste ouvert, preuves conservées. Limites : un PC, un seul essai, Windows non redémarré juste avant (caches système possibles), pas de second PC.

## 278. Lecteur de carrière Rust : anciennes formes et récupération comparées au C++ (PR 356, ouverte)

Le 29 décembre, au commit `86fbe6f` de la branche `dot/rust-career-validator-pilot` (non fusionnée), l'outil Rust séparé lit aussi les formes anciennes ou non canoniques que le C++ accepte et reproduit son choix entre fichier principal et secours. Compilation éditeur et jeu réussie, `RIXE.Save` 12/12, `CompileAllBlueprints` 0 erreur et 0 avertissement, 26 tests Rust réussis. Les fichiers écrits et relus par le vrai code C++ donnent les mêmes verdicts et compteurs : 5 cas canoniques et 23 dossiers principal/secours. Les 8 divergences notées le 28 décembre sont traitées par le lecteur compatible.

Mesure indicative, cache chaud : lecture et analyse 130,8 µs (C++) contre 103,3 µs (Rust), soit environ 0,03 ms par chargement, imperceptible. Le lecteur C++ reste le seul utilisé par le jeu. Profils fictifs uniquement. Non vérifié : mémoire, pont Rust/Unreal, deux processus simultanés, parité au-delà de ces cas. La PR ajoute un workflow : sa fusion revient au propriétaire.

## 279. CPU et RAM : relevés du 29 décembre, aucun changement retenu

Même paquet Development `561abeb5` (Source, Content et Config identiques à main `ff7e3de`), Arène, 10 contre 10, un PC. Aucun code modifié, donc aucun gain annoncé.

**RAM**, `memreport -full` 60 s puis 380 s après le départ : mémoire physique 1305,5 puis 1309,0 Mo (pic 1341,3), allocateur 408,3 puis 413,3 Mo, 29 451 puis 29 460 UObjects, ressources 115,8 Mo aux deux relevés. Pas de croissance notable sur 5 min 20 s ; cela n'exclut pas une fuite lente sur plusieurs heures ou plusieurs matchs. Les gros postes sont des maillages (48,7 Mo), textures (28,5 Mo), corps de collision (23,4 Mo) et tampons de rendu : hors du périmètre autorisé. Cette session a servi à la mémoire, ses images par seconde ne sont pas une référence.

**CPU**, trace Insights existante de 30 s (1909 images), relue : os cinématiques vers la physique 2,66 ms par image, déplacement des personnages 2,07 ms, contrôleurs des bots 1,11 ms dont StateTree 1,07 ms, ticks de maillages animés 0,86 ms, perception visuelle 0,11 ms, radar 0,09 ms. Les postes importants touchent aux collisions, à la précision des animations ou à la logique des bots contenue dans les assets : déjà mesurés et écartés aux §222 et §236 à 238. La seule piste C++ restante (limites des armes cachées héritées du parent) est estimée à 0,05 ms, au niveau du bruit de la meilleure méthode appariée (±0,03 à 0,1 ms) : non réalisée.

**Réseau** : relevés déjà acquis, 3,7 à 4,3 Ko/s par client pour un budget de 32, `ServerReplicateActors` 0,5 à 0,66 ms pour un budget de 2 ms ; portes et objets déjà à 10 Hz. Pas de réduction utile identifiée.

Non vérifié : autre processeur, Dépôt en mémoire, session de plusieurs heures, paquet Shipping.

## 280. Lobby et multijoueur sur un PC : huit contrôles repassés le 29 décembre

Paquet Development `561abeb5` (Source, Content et Config identiques à main `d098736`), plusieurs processus sur le même PC. Dernière série complète sur un paquet antérieur (§261) ; depuis, les apparitions d'Arène et la protection des sauvegardes ont changé. **8 contrôles sur 8 réussis du premier coup**, 1047 s, aucun code modifié.

- `private` : adresse seule refusée, code d'invitation accepté, code révoqué refusé.
- `lobby` : salon avec invités, passage en Gun Game, fermeture par l'hôte signalée aux invités.
- `rejoin` : retour automatique après coupure ; pas d'insistance après une expulsion ni si le joueur ouvre une autre carte.
- `latejoin` : arrivées 37,9 s et 18,8 s après le début, l'hôte reste debout après l'arrêt forcé.
- `joinrestart` : 10 arrivées dont 8 pendant le changement de partie, un seul pion, un seul contrôleur, 0 erreur.
- `quit` : départ volontaire et coupure muette crédités au dernier tireur.
- `moderation` : expulsion et bannissement par un modérateur, bannissement conservé après redémarrage de l'hôte.
- `capacity` : hôte limité à 2 places, client en trop refusé ; limite par défaut, 3 clients acceptés.

Non vérifié : deux PC, box et pare-feu réels, serveur dédié (reportés par le propriétaire), paquet Shipping (sans commandes de test).

## 281. Progression et modes : contrôles du 29 décembre, un test corrigé

Paquet Development `561abeb5` (Source, Content et Config identiques à main `8ef5b9a`), un PC. Aucun code du jeu modifié.

- Réussis du premier coup : `score`, `time`, `gungame`, `recap`, `restart` et `restore`.
- `history` : 1 échec sur 3 passages, `host_depot_career_grew_by_the_rows` (13 éliminations ajoutées à la carrière, 12 dans la partie enregistrée).
- Cause, lue dans le journal de l'hôte : la partie suivante avait déjà commencé quand le test a fermé le client ; l'hôte venait de le toucher, donc « Quit of Joueur11 credited to Joueur43 ». Ce crédit est la règle voulue. La carrière était juste, la comparaison du test trop stricte.
- Correction du test seul : les éliminations et morts que l'hôte journalise après le départ vers la partie suivante sont admises, pas une de plus. Appliquée aux journaux gardés, elle trouve 1 élimination pour l'hôte dans le passage en échec et 0 ailleurs. Rejoué en entier avec le test corrigé : réussi (365 s), 1 passage ; la course elle-même ne s'y est pas reproduite, elle est couverte par le test unitaire et le journal gardé.
- XP : non rejouée, déjà validée sur ce même paquet (§268).
- Règles du Gun Game relues en entier : suicide, bots, égalité au dernier palier ; aucun défaut trouvé. La mêlée n'est pas ajoutée, elle attend une décision du propriétaire.

Non vérifié : deux PC, paquet Shipping.

## 282. Sécurité et confidentialité : nom de compte dans les rapports de bug

Contrôles du 29 décembre, code `f3e5fb2`, un PC.

- Défaut trouvé à la lecture : `FPlatformProcess::UserName()` rend le compte Windows sans espaces, points ni tirets. « Jean Dupont » n'était donc pas reconnu dans un texte, et restait dans le rapport. Corrigé : le nom tel qu'il est écrit, sa forme courte et le nom du dossier du profil sont tous masqués.
- Second défaut : une ligne longue était coupée avant le nettoyage ; un nom ou un code de connexion à cheval sur la limite gardait un morceau. Le nettoyage passe maintenant avant la coupe.
- Trois lignes `Error` du Gun Game, reprises par les rapports, n'écrivent plus le pseudonyme du joueur.
- Nouveau test `RIXE.BugReport.AccountName`, avec 60 positions de coupe.
- Relu sans défaut : codes de connexion absents des journaux, bannissements journalisés sans adresse, rapport borné et montré avant envoi. Dépendances : §274.
- `Tools/verify.ps1` : éditeur et jeu compilés, 147 tests `RIXE` sur 147, CompileAllBlueprints 0 erreur et 0 avertissement.

Limite connue : un nom de compte inconnu du jeu et contenant des espaces, dans un chemin, laisse sa partie centrale. Non vérifié : paquet reconstruit avec ce code, compte Windows réel avec espaces.

## 283. Rust et réparation : interruption à tout moment

Contrôles du 29 décembre, `Tools/RixeIntegrity`, un PC, dossiers fictifs seulement. Aucun changement du programme lui-même.

- Nouveau test : une réparation de 12 fichiers est tuée après 0, 1, 2… 11 fichiers remplacés, puis relancée. À chaque arrêt, chaque fichier est entier (ancien ou nouveau) ; la relance termine tout, ne laisse aucun fichier temporaire et ne touche pas `Saved`. Le test échoue si moins de 4 arrêts tombent vraiment au milieu.
- `cargo test` : 46 tests unitaires et 6 tests de commande réussis ; les tests de commande ont passé 3 fois de suite. `clippy` et `fmt` sans remarque.
- README complété avec la mise à jour `f10f6a4` vers `765e261` (§276).

Non fait : le téléchargement (reprise, limite de débit) et les manifestes signés. Ils attendent trois décisions du propriétaire : qui garde la clé de signature, la page des versions GitHub est-elle la source officielle, et quelle bibliothèque réseau et de signature accepter. Non vérifié : coupure de courant, disque plein pendant une réparation, autre PC.

## 284. Audit intégré Windows du 29 décembre 2026

**Sources publiées.** Du 20 au 29 décembre, 129 commits suivis par leur premier parent sur `main`, 27 bilans locaux et les sept bilans de la suite du 29. Contrôle de 23 révisions sur GitHub Actions, dont les sept fusions #480–486 à `d73e8dae0f7361807ab37e03189dfc791aa5e1f4` (21 exécutions réussies). Les branches distantes main et jeu-unreal pointaient toutes deux sur cette révision. Les intégrations #454 et #460 reprennent les travaux antérieurs, #463 corrige le comptage des transitions et #464 reprend les apparitions d’Arène. Le résultat 8/8 du §280 et le 6/7 suivi du succès séparé de history au §281 concernent l’ancien paquet. Le dernier essai #296 (§277) n’a pas reproduit la fermeture. Cause inconnue, aucun nouvel essai ciblé.

**Candidat local** `cb45e955b876e6c98a6f20dfe69b63b45ce05009`. Arsenal `a33e51c` et salon, HUD et radar `62d5cab` conservés. Le port des deux changements de `8c90e08` reprend la clé de traduction existante pour le renommage impossible et vérifie le texte retourné par CustomConfigs. Aucune modification de réglage, de combat ou de contenu. Les 52 et 30 captures précédentes en mode jeu et leurs 5 et 23 tests restent attachés aux deux révisions d’origine.

**Contrôles communs.** Win64 Development, éditeur et jeu. 327 tests portables et 60 de livraison réussis, génération OBJ et PNG comprise après accès aux dépendances locales. Inventaire de 911 clés et 929 références. Les traductions restent à approuver. 12/12 ciblés puis 147/147 RIXE en NullRHI, sorties 0. Les deux lancements ont aussi signalé 20 erreurs de condition avant la file de tests. Avertissement de compilation C4996 dans RixeAudio.

**Paquet Development privé.** SHA-256 du binaire interne identique à la compilation, `05e6914b29c73cbb64db00a7a40d23458fb04802f3f138bc7c46b20e4e29eb02`. Cook 825/825, zéro erreur ou avertissement au cook. Trois profils isolés, D3D12 en fenêtre 1440 × 900, sans son. Pilote intégré rixe.test.ui, un hôte avec bots depuis l’accueil, salon privé, prêt, lancement et Arsenal 2D → 3D → 2D. Sorties 0, 19 captures locales. Dépôt en français, match en équipe avec alliés sur le radar en secteur L14. Dépôt en anglais, Gun Game à huit paliers terminé au temps (45 s pour le test), retour effectif au salon avec disponibilité réinitialisée. Arène en chinois simplifié, Gun Game et récapitulatif après décès. Les parcours français et chinois s’arrêtent après l’inspection. Aucune victoire au dernier palier démontrée ici. Avertissements SpawnActor lors des transitions à examiner. Aucun second joueur humain, marqueurs réseau et qualité visuelle à confirmer.

**Contrôle du paquet.** 3 233 chemins listés, 330 paquets projet, aucun bloqué ou absent du manifeste. Les 18 portraits sont présents et les cinq métadonnées des plugins concordent par empreinte. La collecte brute signale d3d12SDKLayers.dll dans Development. Cette couche de débogage est exclue par make_release.ps1 et absente du ZIP précédent. Sur la sélection filtrée en mémoire, 59 composants, 63 bibliothèques liées et 30 exécutables, DLL ou polices couverts, textes de notices générables. Ne pas redistribuer le répertoire brut.

**Provenance.** Concordance des tailles et références Git des 650 paquets du manifeste (471 Epic, 179 RIXE) et des SHA-256 des 18 portraits. Contenu, plugins et notices inchangés depuis le dernier Shipping. Empreinte du ZIP privé `765e261` du §276 revérifiée. Les 75 secondes prouvent le démarrage seul. Les restrictions non commerciales demeurent. Aucun nouveau Shipping ni accord de redistribution.

**Décisions et limites.** Le lecteur compatible #356 à `86fbe6f` traite les huit écarts historiques. Comparatif relu, zéro différence sur 69 cas et 75 fichiers intacts. Les 26 tests Rust et les contrôles du §278 restent propres au prototype. Trois workflows PR verts, brouillon en attente du propriétaire, seul le lecteur C++ est utilisé en jeu. #258 et #263 ont été clos comme reportés sans validation humaine. Restent ouverts #250, #253, #254, #255, #257, #262, #293 et #296. Mêlée absente, tests sur deux PC, Windows propre ou VM, serveur dédié et autres configurations reportés. GPU suspendu. Aucune nouvelle phase acceptée.


## 285. Japonais : quatrième langue, validation locale du 30 décembre 2026

Le candidat `d1241a2400b9761fd44064d2b0a9b00d62f4e1ef` ajoute le japonais à EN (défaut), FR (source et secours) et zh-Hans. Catalogue de 1 083 entrées japonaises, 911 identifiants source C++ et 929 références conservés ; noms de touches dynamiques, paramètres de format et ressources compilées contrôlés. Les neuf fichiers PO, archive et locres FR/EN/zh-Hans sont identiques octet pour octet aux ressources de départ. Le cycle de sélection et la préférence locale ont été vérifiés avec des profils isolés. Aucune modification du contenu des cartes, des règles de jeu, du rendu GPU ni des sauvegardes réelles.

- Deux compilations Win64 Development réussies (éditeur et jeu), 147/147 tests RIXE, chargement/compilation Blueprints 0 erreur, 0 avertissement, 0 échec. 12/12 tests localisation, 327 tests portables et 60 contrôles de livraison réussis, génération OBJ/PNG incluse.
- BuildCookRun Development privé : 825 paquets traités, sortie 0. SHA-256 du binaire interne identique à la compilation : `4fef793f7d64a43cdf67ecae43a421a6fba481df3d30997a7179847786324fe9`.
- Sept parcours de menus réels et un parcours de match en équipe sur Dépôt, avec bots, réussis sur un PC (60 captures au total). Anglais au premier lancement, cycle EN → FR → zh-Hans → JA, préférence `Language=ja` après redémarrage, rendu japonais à 960 × 600 et 1920 × 1080, autres langues à 1920 × 1080. Accueil, paramètres, touches, arsenal, profil, statistiques, salon, HUD et inspection 2D → 3D → 2D vérifiés sur le paquet Development. Les trois libellés japonais trop longs observés lors du premier parcours ont été raccourcis ; captures de l'arsenal et retour 2D revérifiés sans chevauchement ni dernier caractère coupé.
- Limites : relecture par locuteur japonais, IME, couverture des chaînes dynamiques non parcourues, match complet, Shipping quatre langues et autre PC non validés. Le ZIP privé précédent reste celui du code `fc2b3e7` : trois langues, 586 781 109 octets, SHA-256 `ec9600c374fdfdb0c4f99f387a2143b7c6b71f2786ef04212ff625c224e44a98`, contrôle provenance et démarrage 75 s réussis, sans match Shipping. Ne pas redistribuer le paquet brut ni le ZIP privé. Aucune acceptation humaine des cartes ni reprise GPU suspendue.

## 286. Map and range finishes - 30 December 2026

Candidate `f3273b1853609bf910f38594bafa609bbf6827f7` from `0a8a534` adjusts Arena wall conduits and bridge inserts, Depot crane emblem and wood tint, range panels and moving dummy trim, and Estuaire berth numbers and graduations. Three C++ files only; no new assets, collision, nav, spawns, rotation, presets or gameplay changes. Estuaire remains outside 1.0 rotation.

- Win64 Development editor compiled before and after. 24 reference and 24 after captures at 1920x1080, matched cameras, Balanced and Ultra; both runs exited 0. FSR disabled only for offscreen capture after a ViewportRHI assertion on the initial attempt; no global FSR change.
- RIXE.SceneDetail: initial 3/4, two strict floating-point bounds of a new plate; adjusted these two test bounds by 0.01 cm, no runtime changes. Recompiled, 4/4 (DepotSurfaces, MaterialQuality, Passive, QualityLayers), exit 0. No new standalone Win64 Game compile, package or complete campaign on this commit; verify at final integration.
- Indicative frame times during captures, one run per map/preset including bots and disk writes: Arena Ultra 45.25 to 61.70 ms. Possible regression, cost not isolated; no FPS gain claimed. Not comparable to controlled benchmarks. GPU work remains deferred. 20 startup condition diagnostics and VSM warnings occurred before and after.
- No AAA or human acceptance, network test or new Shipping ZIP. Leave #293 open for acceptance; retain local report and 48 PNG. No binary publication.
- Next owner-selected work: eight-second pre-match warm-up for all current and future modes (spec 23.2), absent at the base commit; distinguish end-of-match audio countdown.

## 287. Eight-second pre-match warm-up - 30 Dec 2026

Owner decision: spec 23.2 uses eight seconds, in every actual competitive mode and as a common start gate for future modes. The separate end-of-match ten-second audio countdown is unchanged. Tested local source commits b42a23a3 and 4e983b7b; final private Windows Development package at 4e983b7b, internal executable SHA-256 B1BA26CC440A6A3F158614C00B43763183CF378D4C861992595CCC7199162492. No new public binary.

- Server publishes one deadline 8.000 s after readiness. Temporary practice pawns, movement and actions, no persistent score/career/kill/death, per-team isolation and individual Gun Game isolation, new official pawns, audio practice cleanup and official start cue. The range and home backdrop are not matches; future modes must use the shared official-start event.
- Editor and Windows Development compiled; final package BuildCookRun 606 s, exit 0. Final 47/47 targeted Unreal tests, exit 0; prior warm-up commit also passed 12 localization and 37 portable match-rule tests. English (default), French, Simplified Chinese and Japanese resources updated. No full Shipping acceptance here.
- Final package: four two-client local scenarios, each with a start and restart: Arena team 8.009050 / 8.009182 s; Depot Gun Game 8.006433 / 8.000201 s; Arena Gun Game 8.001178 / 8.000388 s; Depot team 8.001757 / 8.000223 s. All eight passed state checks for movement, isolated opposing actors in samples, HP 100, reset ammo and pawn, no career change through warm-up. Prior package also confirmed a replacement guest joining during countdown, return/relaunch from lobby with three players, and shortened four-weapon Gun Game victory including guest recaps. A two-weapon test did not meet the guest recap assertion; the four-weapon case did. These are one-PC synthetic-profile tests.
- Final audio-event logic: two local clients in TDM and Gun Game, both PASS on 4e983b7b, own practice shots, no world event/respawn before MatchStart, CountdownTick after. First audio harness looked at play.log while a run used Saved/Logs/fps.log; corrected lookup without weakening assertions. Tests run without actual rendered sound; no human listening or visual acceptance. NullRHI uses the existing test-only FSR disable workaround. No GPU change.
- Last native turn was cut by quota; its background matrix completed, and the final two audio-event cases were completed independently. No dedicated server, two separate PCs/networks, VM, human acceptance or public ZIP. Next owner-selected work is Rust tool integration and then communication/rotation, comfort and private Shipping.

## 288. Rust repair hardening - 30 Dec 2026

Three reproduced defects in RixeIntegrity, corrected as a single source candidate against the unchanged Rust sources from 6731646 and integrated after the warm-up merge. An alternate backup destination could lock a different file for the same installation. A pre-existing temporary hardlink could truncate another file. Rollback temporary files and orphan manifest names could overwrite recovery data. Corrections: per-install OS lock independent of backup destination, exclusive fresh temporary file after unlinking only the reserved stale name, exclusive flushed rollback temporary file and skip occupied manifest names. Retain the default rollback layout; older tools using custom backup directories must not be used concurrently.

Full Windows x64 release tests using Rust locked/offline dependencies: 50/50 unit and 6/6 CLI tests, including the four added regressions, interruption, rollback, and unchanged preservation controls. cargo fmt, release clippy (--all-targets, -D warnings) and release build all pass. Independent CLI regression: 5/5, two processes with different backup destinations refused while the same install is locked; repair after unlocking, both synthetic profiles and hardlinked external synthetic file preserved. Reproduced the two defects on the prior local executable (those two checks failed, other three passed). Tested only isolated fictional files; no player data read or changed. Tested release executable SHA-256 F3A2659C8E85B190581F40B71BBB00A71FB914BF27053E974176B2329609BB09. Cargo.lock unchanged, not a new game binary. No downloader or signed manifest claimed, no public distribution, no migration of the separate Rust/C++ save prototype.

## 289. Private Rust tool distribution preparation - 30 Dec 2026

Separate tools bundle (Integrity and NetCheck only, as approved; not a new game ZIP). After repair hardening 233ae6a, exact tested binaries, NetCheck 18/18 offline Windows release tests and clippy/build green. Local diagnostic loopback 5/5, no extra exposed port. Verified 47 Cargo locked non-dev dependencies and 96 notice files plus stdlib notice. Deterministic separate private recipe in Tools/release/private_rust_tools.py; twice produced same 105-file private archive SHA-256 da0b197144edd51caa77e93ce0ec166451718a17439111fec0e35c6eff0a017f, external manifest f17f863f40cf9b0421185ace66e8beec930456c11dbb89a4f81d4f281b9ba4af, verify and verify-zip 105/105. 10/10 portable tests, including wrong checksum, changed notices, incomplete dependency index, unsafe path and output location. Scope private only, no signed manifest or official downloader until owner chooses trust and hosting, no public binary or release of the game.

## 290. Private lobby rotation and quick communication - 30 Dec 2026

Partial task 8, spec 23.1 / 23.3. Tested runtime source 8e36a92fad2617efb323dbd8b9d8e4886d2586ae from 0dd28968. Nine quick-wheel entries, including Reloading, Well played and Thanks, preserving previous ping identifiers. New messages refer to the sender's position; team-only delivery, existing mute, rate limits and warm-up restrictions retained. Five new localized keys in FR/EN/zh-Hans/JA; prior translations retained. Host-only rotation is optional, starts with explicit selection and alternates compatible Arena/Depot team and Gun Game pairs from the five latest results. The actual choice is replicated before readiness, and changing the option invalidates readiness. No central matchmaking or Estuaire rotation added.

- Win64 Development editor 16/16 build actions, eight targeted Unreal tests (Lobby, Radar, MatchClock), 12/12 localization tests. Compiled all four catalogs, 917 literal keys / 938 references, zero unresolved macros. Windows Development private package build exit 0 (1289 s), internal executable SHA-256 4D4E265CA2AC5B4EB736309C80173A233C01B423B9A87F4CD6CA3B9B90129433.
- Twice passed two-client local packaged automatic rotation (Depot Gun Game, Arena team, Depot team, Arena Gun Game) and manual mode (two successive Depot Gun Game matches). Host and guest received exact expected map/mode, returns and end results observed. First harness attempt could not create an already existing synthetic guest log folder; fixed test-only mkdir without weakening the assertions.
- Twice passed three-client local packaged new-message delivery and flood limits (7/7 checks, both teams). Final test: host/team 0 saw 10 of own messages, 12 allied and zero opposing; guest/team 1 saw 10 own and zero opposing; second team-0 player saw 10 allied, 12 own and zero opposing. Repo commands: Tools/net_playlist_test.py --build <private Development folder>; Tools/net_pings_test.py --new-messages --build <private Development folder>. Seven portable ping verdict tests passed. No real player profile accessed.
- Limits: no two-machine or real network validation, no human controller or visual acceptance of the wheel, no new voices or physical gesture animations (five distinct gestures in spec 23.1 still outstanding; no appropriate existing assets identified). The optional private rotation does not claim global matchmaking/population management. No public binary. Continue comfort and support work next, retaining gesture art as a separate incomplete item.

## 291. Local media confidentiality for bug reports - 30 Dec 2026

Partial comfort task 9, spec 63/67/69 and preparation for local music (48). Reproduced synthetic file/device text exposure in prior redaction. Rust and Unreal warning/error filters now omit local audio filenames and the dedicated local music/audio-check log categories, keeping ordinary renderer/audio diagnostics. The existing sanitization policy still applies; no new upload, microphone activation or real personal files. Updated the deprecated virtual gamepad accept key to its equivalent UE5.8 API.

- Candidate exact Rust crate: 31/31 release tests, fmt/clippy (-D warnings)/build pass with locked offline dependencies. SHA-256 A380AB6A372BF4851EB0BBC2AF27A1911C0C079713E25E41F119462873DF781E. Actual local CLI report on fictional log removed all four sensitive lines, preserved three safe diagnostics (existing numeric-code redaction retained), status prepared locally, not sent. The initial checker expected the numeric code unchanged; corrected the checker to expect existing redaction. No dependency changes.
- Unreal editor Windows build 10/10 actions, 1564 s, success. All 12 targeted RIXE.Audio and RIXE.BugReport tests passed (8 audio, 4 bug report, including actual synthetic file creation and sanitization), exit 0. Editor module SHA-256 1F6CB1F0818BF0838032D21BC7FF6A1CF49B511D5282CFF36A557930FCB4F7FB. No packaged game or human audio/visual acceptance in this pass. The audio check and local music features themselves have not been implemented by this patch. Keep consent/opt-in and offline media controls independent.
- Still to implement: comfort help center, contextual profiles, technical pause, and opt-in audio verification. Offline help draft updated with validated warm-up/rotation/pings, not yet integrated. Five animated gestures remain distinct. No public binary.

## 292. Validation Windows privée du 30 décembre 2026

Source 3ca16b118e642de49065cc53745cc8beb8382812. ZIP Shipping privé de 460309824 octets, SHA-256 565f967ff381bbce3812379b372081c35e27c8ed64d321c0702f0323bd74e785. BuildCookRun réussi. 327 tests portables, 70 de livraison et 105 Rust réussis. 53 composants, 330 paquets projet contrôlés, 84 fichiers extraits conformes, démarrage de 75 secondes. Les outils Rust restent séparés.

Lancement par fps.exe sur un seul PC, sans son. Rotation du salon avec bots et profils fictifs. Arène par équipe 95–100 avec hôte seul, Dépôt Jeu d’armes avec arrivée tardive par code, Arène Jeu d’armes puis Dépôt par équipe 100–98 à deux. Quatre retours au salon. Deux égalités au temps de 600 s en Jeu d’armes, victoire au dernier palier non vérifiée. Échauffement affiché à 8, repère local, menus EN, FR, zh-Hans et JA aux deux résolutions. Après relance, statistiques et préférences conservées. Les preuves de filtrage à trois joueurs restent celles du §290. Aide hors dépôt. Aucun changement de phase ni accord de publication.
