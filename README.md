# FRAYSHIFT

[![Validation](https://github.com/zouavi/FRAYSHIFT/actions/workflows/validate.yml/badge.svg)](https://github.com/zouavi/FRAYSHIFT/actions/workflows/validate.yml)
![Unreal Engine 5.8](https://img.shields.io/badge/Unreal%20Engine-5.8-0e1128)
![Cible Windows](https://img.shields.io/badge/Cible-PC%20Windows-0078d4)
![Jeu gratuit](https://img.shields.io/badge/Jeu-100%25%20gratuit-2ea44f)

**FRAYSHIFT est un FPS d'arène par équipes, entièrement gratuit, en développement sous Unreal Engine 5.8.** La première cible est le PC Windows. Ce dépôt contient le projet Unreal, ses outils et sa documentation.

Aucun contenu payant n'est prévu : ni skins payants, ni cosmétiques payants, ni DLC, ni packs, ni monnaie premium, ni avantage payant.

> **English summary:** FRAYSHIFT is a free team-based arena FPS in development with Unreal Engine 5.8. Windows PC comes first. The current public download is an early non-commercial test build, not a finished game or alpha. The project is source-available under non-commercial terms, not OSI-approved open source.

**Site du jeu : https://zouavi.github.io/FRAYSHIFT/**

## Télécharger et essayer le jeu

**[Télécharger la version de test Windows — v0.1.0-test.10](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.10)**

Pré-version Windows x64 publiée le **24 décembre 2026**, construite à partir du commit **b21a603**, en configuration Shipping. Ce n'est pas un jeu terminé ni une alpha.

[Télécharger directement le ZIP Windows x64 (422 Mo)](https://github.com/zouavi/FRAYSHIFT/releases/download/v0.1.0-test.10/FRAYSHIFT-shipping-b21a603-win64.zip) · [Empreinte SHA-256](https://github.com/zouavi/FRAYSHIFT/releases/download/v0.1.0-test.10/FRAYSHIFT-shipping-b21a603-win64.zip.sha256)

### Nouveautés de la version test.10

![L’Arène dans FRAYSHIFT](website/arena.png)

- Page d'accueil au démarrage : jouer en local, classes, paramètres, profil, statistiques et salon privé.
- Nouveau mode **Jeu d'armes**, chacun pour soi, 8 joueurs au plus.
- Réapparitions plus sûres, résumé de la mort, assistances ; le fusil à pompe blesse de nouveau.
- Radar, signaux d'équipe, taille de l'interface et champ de vision réglables.
- Place gardée après une coupure, avertissement de mauvaise connexion, armes et caisses de l'Arène identiques pour tous.
- Tous les joueurs d'une même partie doivent avoir la test.10. Elle remplace les versions test.1 à test.9, retirées du téléchargement.
- Défaut connu : le jeu d'un joueur qui rejoint une partie [se ferme parfois tout seul](https://github.com/zouavi/FRAYSHIFT/issues/296). Relancer le jeu et rejoindre la partie.

### Installation

1. Télécharger l'archive **FRAYSHIFT-shipping-b21a603-win64.zip** depuis la release officielle. Avant extraction, ouvrir PowerShell dans le dossier du ZIP et comparer son empreinte avec celle publiée :

   ```powershell
   Get-FileHash -Algorithm SHA256 -LiteralPath ".\FRAYSHIFT-shipping-b21a603-win64.zip"
   ```

   Si les valeurs diffèrent, ne pas lancer le jeu : télécharger de nouveau l'archive depuis la release officielle.
2. Extraire l'intégralité du dossier, puis lancer **fps.exe**.
3. Le jeu s'ouvre sur l'accueil. « Jouer en local » lance Arène avec des bots. Pour jouer sur Dépôt, même en solo, ouvrez **Multijoueur**, sélectionnez **Dépôt**, puis choisissez **Créer un salon privé** → **Je suis prêt** → **Lancer la partie**. En partie, la touche **M** ouvre le menu.
4. Windows SmartScreen peut afficher un avertissement, car la build n'est pas signée. Vérifier la provenance et l'empreinte du ZIP ; une empreinte ne remplace pas une signature. Empreinte officielle :

**4bf4c798672b33c43d9c3ab927c1602bedc91bda688ce49de429167e2d065765**

### Ce qui est disponible dans cette build

- Une arène et une seconde carte, « Dépôt », avec des bots ; le choix se fait dans le menu (**M**).
- Des effets sonores originaux synthétisés par le jeu.
- Jouer à plusieurs : un joueur héberge, les autres le rejoignent avec un code de connexion temporaire (menu **M → Partie privée**) ou, si l'hôte n'a pas activé la partie privée, son adresse IP. Port **UDP 7777**.
- Écran des amis, pseudonyme, serveurs favoris ; l'hôte peut exclure ou bannir (`/joueurs`, `/kick`, `/ban`).
- Sauvegardes locales, export chiffré, restauration et effacement (menu **M → Amis → Mes données**).
- Tableau des scores (Tab), réglages graphiques sur une page avec annulation.
- Réticule personnalisable avec aperçu, préréglages et 3 profils (**M → Graphismes → Réticule**).
- Image de fond des écrans de chargement au choix (**M → Graphismes → Écran de chargement**).
- Sons au choix avec indicateur visuel, XP et niveaux enregistrés sur le PC, fichier de rapport de bogue local.
- Côté hôte : sanctions graduées, bannissements conservés et journal.

**Avertissement réseau :** l'hôte voit l'adresse IP des joueurs qui le rejoignent, et un code de connexion contient la sienne. Ne jouez qu'avec des personnes de confiance. Voir les [conditions d'utilisation](TERMS_OF_USE.md) et le [guide de l'hôte](docs/PLAYER_HOSTING.md).

**Non inclus :** comptes, salons Epic Online Services, chat vocal et matchmaking public.

### Tests réellement effectués

- **Sur ce ZIP exact :** empreinte SHA-256, structure de l'archive, licences des composants liés, 266 fichiers du projet sans élément interdit ni inconnu. Le programme démarre avec un profil neuf et reste ouvert, sur un seul PC Windows 10.
- **Sur le même code, en version Development :** 112 tests automatiques sur 112 et 25 tests sur 26 du jeu empaqueté, avec plusieurs copies sur un seul PC. Le test de l'XP est instable et n'est pas corrigé.
- **Non vérifié :** une partie complète jouée dans cette version Shipping, deux PC séparés, une connexion Internet réelle et un Windows neuf.

Voir les [notes de publication](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.10) et la [notice destinée aux joueurs](Tools/release/PLAYER_NOTICE.txt) pour les limites détaillées.

## État du développement

**Windows, 30 décembre 2026.** La localisation japonaise rejoint le français, l'anglais (par défaut) et le chinois simplifié dans le code de la [PR #488](https://github.com/zouavi/FRAYSHIFT/pull/488). Deux compilations Windows Development, 147 tests Unreal, 12 tests de localisation, 327 tests complémentaires et 60 contrôles de livraison ont réussi. Le paquet Development a passé sept parcours de menus et un parcours de partie partielle sur un PC (suivi §285). Le ZIP Shipping privé fc2b3e7 précède le japonais ; son démarrage et ses contrôles de provenance ont réussi, pas de match complet sur ce ZIP. La version publique test.10 reste inchangée. L'incident #296 reste ouvert, non reproduit lors du dernier essai (#480). Les finitions visuelles #293, le nouveau paquet Shipping et son acceptation restent à faire.

**Windows, 29 décembre 2026.** Le candidat privé Development `a2a8f7d` corrige l’onglet Classes, la position des PV au stand et la sauvegarde graphique. Sur un PC, 143 tests Unreal ont réussi et 29 des 30 scénarios ont été stables. Le [suivi §261](SUIVI_PHASES_RIXE.md#261-windows-p6) détaille les essais réseau. La version publique test.10 reste inchangée.

**Historique au 26 décembre 2026** (`721ac62`). Depuis la [PR #335](https://github.com/zouavi/FRAYSHIFT/pull/335), le jeu ouvre l’accueil au démarrage et au retour d’une partie réseau. L’arène est en pause pendant l’accueil. Classes donne accès à l’arsenal, Paramètres regroupe les réglages, Profil et Statistiques affichent les données locales. Cet accueil a été testé sur un seul PC. La test.10 téléchargeable contient cet accueil.

[Estuaire a été intégrée hors rotation #362](https://github.com/zouavi/FRAYSHIFT/pull/362). La victoire au Jeu d’armes, les arrivées en cours de partie, les coupures et les relances ont été testées en build Development sur un seul PC (suivi §§216, 251 et 252). Une build Shipping privée plus récente que la test.10 a été contrôlée : trois démarrages, persistance des langues, deux manches avec bots sur Arène et Dépôt achevées, retour au salon puis à l'accueil (ZIP privé `f10f6a4`, suivi §262). Pas de partie Shipping jouée par deux humains et aucune acceptation propriétaire. Ces bilans ne valident ni un Windows propre ni le réseau entre deux PC. Le détail, exigence par exigence, est dans le [tableau de la version Windows 1.0](docs/WINDOWS_1_0_REQUIREMENTS.md).

| Phase | Objectif | État |
|---|---|---|
| 0 | Sécurisation du dépôt et état de référence vérifié | Validée |
| 1 | Première boucle FPS jouable sous Windows | Validée |
| 2 | Combat, autorité serveur et fondations réseau | Non validée. Sur Arène/test.9, connexion directe et reconnexion après redémarrage confirmées sur deux PC en LAN ; Dépôt par code privé et réseaux distincts restent à vérifier ([#250](https://github.com/zouavi/FRAYSHIFT/issues/250)). Les limites du CPU fixées par le propriétaire sont respectées sur le PC de développement (suivi §238). |
| 3 | Profil local, codes amis, invitations manuelles et connexion sans service central | Profil local, écran des amis, code de connexion temporaire et boutons du menu pause ajoutés (PR #182, #187, #195 à #198) et vérifiés sur un seul PC ; non validé  ; code EOS retiré |
| 4 | Hôtes joueurs et serveurs dédiés gérés par les communautés | Non validé ; cible serveur dédiée et [guide opérateur](docs/DEDICATED_SERVER.md) ajoutés (PR #208), mode serveur dédié essayé dans l'éditeur sur un seul PC ; aucun exécutable serveur (il faut un moteur compilé depuis les sources) |
| 5 | Progression locale, sauvegardes complètes, export/import et récupération | Non validée. XP des éliminations, des matchs et des victoires, passage de niveau et affichage vérifiés en build Development sur un PC (suivi §177), comme la restauration dans un autre profil (§225) et l’historique des parties (§244). Restauration et progression sur deux PC restent à vérifier ([#254](https://github.com/zouavi/FRAYSHIFT/issues/254), [#255](https://github.com/zouavi/FRAYSHIFT/issues/255)). |
| 6 | Qualité, performances et préparation de l’alpha | Audit en lecture seule et premiers correctifs des accès privés (suivi §§172 et 174). Test.10 publiée en Shipping (§233), build Shipping privée plus récente contrôlée (§251). Essai sur un Windows propre à faire ([#257](https://github.com/zouavi/FRAYSHIFT/issues/257)). |
| 7 | Version PC complète | Périmètre approuvé le 12 décembre. Jeu d’armes gagné sur les huit armes en build Windows Development, puis retour à l’accueil et nouvelle partie (§§216 et 223). Restent l’élimination au corps à corps ([#262](https://github.com/zouavi/FRAYSHIFT/issues/262)), les essais à deux PC et l’acceptation du propriétaire. |
| 8 et 9 | Steam Deck et consoles | Non commencées |

**Seules les phases 0 et 1 sont officiellement validées.** La décision propriétaire du 6 décembre 2026 remplace EOS et le matchmaking central par un profil local, des codes amis, des codes de connexion partagés manuellement et des serveurs gérés par les joueurs/communautés. Depuis le 6 décembre 2026, le profil local, l'écran des amis, le code de connexion temporaire, l'export/import chiffré, le dossier de sauvegarde, la sauvegarde de carrière et la réinitialisation locale complète ont été ajoutés et contrôlés par des tests automatisés et des essais locaux sur un seul PC (preuves et limites : entrées 80 à 92 et 95 du [suivi](SUIVI_PHASES_RIXE.md)). L'ancien code EOS est retiré du code source.

**Ajouts depuis la build test.2, inclus dans la build test.3** (vérifiés sur un seul PC) : rapport de bogue local (PR #248), XP et niveaux (PR #267), modération graduée (PR #268), sons au choix (PR #269), réglages graphiques sur une page (PR #270 et #272), choix de la carte (PR #274), réticule (PR #275), image d'écran de chargement (PR #276). Détails et limites : [suivi](SUIVI_PHASES_RIXE.md).

Consulter la [feuille de route](ROADMAP.md) pour l'ordre des phases et le [suivi vérifiable](SUIVI_PHASES_RIXE.md) pour les tests, les preuves et les blocages.

## Ouvrir le projet pour le développer

Prérequis :

- Unreal Engine **5.8**.
- Windows et Visual Studio avec les composants C++ nécessaires à Unreal Engine.
- Une copie locale de ce dépôt.

Cloner le dépôt puis ouvrir **fps.uproject**, à la racine, dans Unreal Editor. Le modèle réseau actuel repose sur un **serveur d'écoute** : un joueur héberge la partie. Une [cible de serveur dédié](docs/DEDICATED_SERVER.md) existe, mais aucun exécutable serveur n'a encore été produit.

Lire le [guide développeur](DEVELOPMENT.md) avant de modifier le projet. La build téléchargeable actuelle utilise une connexion directe et un hôte joueur. La cible future est un modèle sans service en ligne central : hôtes joueurs et serveurs dédiés communautaires. Une validation CI verte ne prouve pas qu'Unreal a compilé le jeu ni que le multijoueur fonctionne sur Internet.

## Documentation

| Pour comprendre… | Document |
|---|---|
| Les phases et leur ordre | [ROADMAP.md](ROADMAP.md) |
| Ce qu'il reste à faire pour la version PC (en anglais) | [docs/PC_COMPLETION_PLAN.md](docs/PC_COMPLETION_PLAN.md) · [jalons](https://github.com/zouavi/FRAYSHIFT/milestones) |
| Ce qui change d'une version à l'autre | [CHANGELOG.md](CHANGELOG.md) |
| Obtenir de l'aide | [SUPPORT.md](SUPPORT.md) |
| Les règles de conduite | [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) |
| L'avancement réellement testé et les blocages | [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md) |
| Reprendre le test réseau sur deux PC (LAN direct partiellement validé sur Arène/test.9, code privé et réseaux distincts à tester) | [docs/TWO_PC_TEST.md](docs/TWO_PC_TEST.md) |
| Contrôles de livraison et critères de publication | [Checklist Windows](docs/PC_ACCEPTANCE_CHECKLIST.md) · [Prévol ZIP](docs/WINDOWS_ZIP_PREFLIGHT.md) |
| La méthode de travail et les documents développeur | [DEVELOPMENT.md](DEVELOPMENT.md) |
| Les fonctionnalités approuvées et leurs critères | [spec/INDEX.md](spec/INDEX.md) |
| L'état technique constaté dans Unreal | [UNREAL.md](UNREAL.md) |
| Les contributions | [CONTRIBUTING.md](CONTRIBUTING.md) |
| La sécurité et les signalements de vulnérabilités | [SECURITY.md](SECURITY.md) |
| Les conditions d'utilisation (projet, relecture juridique requise) | [TERMS_OF_USE.md](TERMS_OF_USE.md) |
| Les règles de confidentialité | [PRIVACY_RULES.md](PRIVACY_RULES.md) |
| Les licences et les contenus tiers | [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) |

La plupart des documents détaillés du projet sont actuellement en français.

## Organisation du dépôt

- **Content/** — cartes, Blueprints et assets Unreal.
- **Source/** — module de jeu en C++.
- **Config/** — configuration partagée du projet Unreal.
- **Tools/** — outils de validation, de génération et de test.
- **spec/** — spécification fonctionnelle et décisions approuvées.
- **.github/** — validations automatiques, règles du dépôt et modèles de contributions.
- **.claude/** et **CLAUDE.md** — instructions de travail réservées à Claude Code et aux agents.

## Contribuer et signaler un problème

Utiliser les modèles GitHub pour signaler un bug ou proposer une amélioration. Une proposition ne vaut pas approbation d'un changement de périmètre ou de calendrier.

Les contributions externes ne seront intégrées à une version officielle qu'après vérification des droits et de l'accord écrit nécessaire. Lire [CONTRIBUTING.md](CONTRIBUTING.md) avant d'ouvrir une pull request.

Ne jamais publier de clés, de jetons, de vulnérabilités exploitables ou de données privées dans une issue publique. Pour un problème de sécurité, suivre [SECURITY.md](SECURITY.md).

## Licences

Le jeu est **gratuit pour les joueurs**, mais cela ne signifie pas que tous les fichiers du dépôt sont en open source :

- Le logiciel original RIXE/FRAYSHIFT relève de [PolyForm Noncommercial 1.0.0](LICENSE).
- Les œuvres artistiques et la documentation originales relèvent de [CC BY-NC 4.0](LICENSE-ARTWORK.md).
- Ces licences sont non commerciales et « source available » ; elles ne sont pas approuvées comme licences open source par l'OSI.
- Unreal Engine, les exemples Epic, les contenus Fab, les plugins et les autres éléments tiers conservent leurs propres conditions.

Consulter [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), [ASSET_PROVENANCE_AUDIT.md](ASSET_PROVENANCE_AUDIT.md) et [LICENCE_DISTRIBUTION.md](LICENCE_DISTRIBUTION.md) pour le périmètre documenté et ses limites. Aucune revue juridique qualifiée n'a été effectuée ; ces documents ne constituent pas un avis juridique.

**Nom public :** FRAYSHIFT. RIXE est l'ancien nom de code interne, encore présent dans certains chemins de fichiers et documents historiques.
