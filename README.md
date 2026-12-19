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

**[Télécharger la version de test Windows — v0.1.0-test.9](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.9)**

Ce lien ouvre la fiche GitHub de la version. Le lien ZIP ci-dessous télécharge la même version.

Pré-version Windows x64 publiée le **16 décembre 2026**, construite à partir du commit **c01a10d**, en configuration Development. Ce n'est pas un jeu terminé ni une alpha.

[Télécharger directement le ZIP Windows x64 (468 Mo)](https://github.com/zouavi/FRAYSHIFT/releases/download/v0.1.0-test.9/FRAYSHIFT-test-c01a10d-win64.zip) · [Empreinte SHA-256](https://github.com/zouavi/FRAYSHIFT/releases/download/v0.1.0-test.9/FRAYSHIFT-test-c01a10d-win64.zip.sha256)

### Nouveautés de la version test.9

![L’Arène dans FRAYSHIFT](website/arena.png)

- Armes de base plus détaillées, avec une finesse adaptée au niveau graphique choisi.
- Chat vocal désactivé pour protéger la vie privée ; console et touches de débogage du moteur fermées.
- Parties privées : dès qu'un code est affiché, l'adresse IP seule ne suffit plus pour entrer.
- Le chronomètre attend le premier joueur prêt ; un échec de sauvegarde est signalé.
- Tous les joueurs d'une même partie doivent avoir la test.9.
- Défaut connu, déjà présent dans la test.8 : le jeu d'un joueur qui rejoint une partie [se ferme parfois tout seul](https://github.com/zouavi/FRAYSHIFT/issues/296) (2 fois sur 30 essais). Relancer le jeu et rejoindre la partie.

### Installation

1. Télécharger le ZIP officiel. Avant de l’extraire, ouvrir PowerShell dans son dossier et comparer la valeur affichée avec l’empreinte officielle ci-dessous :

   ```powershell
   Get-FileHash -Algorithm SHA256 -LiteralPath ".\FRAYSHIFT-test-c01a10d-win64.zip"
   ```

   Si les valeurs diffèrent, ne pas lancer le jeu : télécharger de nouveau l’archive depuis la release officielle.

2. Extraire l’intégralité du ZIP, puis lancer **fps.exe** depuis le dossier extrait. Windows SmartScreen peut avertir que l’exécutable n’est pas signé. L’empreinte vérifie le ZIP téléchargé, elle ne remplace pas une signature.
3. Dans **test.9**, le joueur arrive dans l’arène avec des bots. Appuyer sur **M** pour ouvrir le menu.

**SHA-256 :** `0396779e98bc77739a888a9f36731257abdc13fb7965218df209a47f77a25044`

### Ce qui est disponible dans cette build

- Une arène et une seconde carte, « Dépôt », avec des bots ; le choix se fait dans le menu (**M**).
- Des effets sonores originaux synthétisés par le jeu.
- Jouer à plusieurs : un joueur héberge, les autres le rejoignent avec un code de connexion temporaire (menu **M → Partie privée**) ou son adresse IP si l’hôte n’a pas activé la partie privée. Port **UDP 7777**.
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

- L'archive a été extraite dans un dossier propre et le jeu a démarré sur les deux cartes.
- L'hôte et le client ont été testés sur le même PC, en boucle locale, avec deux redémarrages de partie sur chaque carte. Partie privée, pseudonymes, arrivée en cours de partie et fin de match ont aussi été vérifiés ainsi.
- **Deux PC physiques, même réseau :** le propriétaire a confirmé sur Arène, avec test.9, la connexion directe par adresse locale et la reconnexion après redémarrage du match. Ce résultat ne valide ni le code privé sur deux PC, ni le jeu sur Internet. Sur cette build, l’écoute des sons et l’usage des nouveaux écrans à la souris ou à la manette restent à vérifier.

### Poursuivre les essais sur deux PC

Extrayez le même ZIP test.9 sur les deux PC. Aucun compte Codex ni quota n’est nécessaire.

- **Même box :** la connexion directe sur Arène est déjà validée dans la configuration décrite ci-dessus. Il reste à essayer un code de partie privée sur Dépôt, terminer le match et se reconnecter après son redémarrage. Commencez à l’étape **A3** du [test A](docs/TWO_PC_TEST.md#3-test-a-same-local-network) pour ce même montage. Sur une autre build ou un autre réseau, refaites aussi le contrôle direct.
- **Deux réseaux différents :** laissez l’hôte sur la box ; le client peut utiliser le partage 4G/5G d’un téléphone. Téléchargez le ZIP avant de basculer sur les données mobiles. Suivez le [test B](docs/TWO_PC_TEST.md#4-test-b-two-different-networks) pour les connexions par adresse publique et par code. Toute redirection temporaire de port nécessite l’accord du propriétaire de la box et doit être retirée après l’essai.

Notez la version, le réseau utilisé et les résultats dans le [ticket #250](https://github.com/zouavi/FRAYSHIFT/issues/250), sans publier vos adresses IP, vos codes de connexion ni vos journaux bruts.

Voir les [notes de publication](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.9) et la [notice destinée aux joueurs](Tools/release/PLAYER_NOTICE.txt) pour les limites détaillées.

## État du développement

**Branche principale au 18 décembre 2026** (`be09d93`). Depuis la [PR #335](https://github.com/zouavi/FRAYSHIFT/pull/335), le jeu ouvre l’accueil au démarrage et au retour d’une partie réseau. L’arène est en pause pendant l’accueil. Classes donne accès à l’arsenal, Paramètres regroupe les réglages, Profil et Statistiques affichent les données locales. Cet accueil a été testé sur un seul PC. La test.9 téléchargeable démarre toujours dans l’arène. Les règles de base du Jeu d’armes ont rejoint la branche principale ([#345](https://github.com/zouavi/FRAYSHIFT/pull/345)), pas la test.9. Le HUD, les commandes d’hébergement et la validation complète en build restent à vérifier.

| Phase | Objectif | État |
|---|---|---|
| 0 | Sécurisation du dépôt et état de référence vérifié | Validée |
| 1 | Première boucle FPS jouable sous Windows | Validée |
| 2 | Combat, autorité serveur et fondations réseau | En cours, non validée. Le thread de jeu dépasse son budget sur les deux cartes ([#251](https://github.com/zouavi/FRAYSHIFT/issues/251)). LAN direct sur deux PC réussi sur Arène ; code privé et réseaux distincts restent à vérifier ([#250](https://github.com/zouavi/FRAYSHIFT/issues/250)). |
| 3 | Profil local, codes amis, invitations manuelles et connexion sans service central | Non validée. Profil, écran des amis et code temporaire vérifiés sur un seul PC ; dépendances EOS retirées. |
| 4 | Hôtes joueurs et serveurs dédiés gérés par les communautés | Non validé ; cible serveur dédiée et [guide opérateur](docs/DEDICATED_SERVER.md) ajoutés (PR #208), mode serveur dédié essayé dans l'éditeur sur un seul PC ; aucun exécutable serveur (il faut un moteur compilé depuis les sources) |
| 5 | Progression locale, sauvegardes complètes, export/import et récupération | Non validée. Sauvegardes versionnées, export et import chiffrés, réinitialisation locale. L’XP de fin de partie et de victoire a été vérifiée sur un PC (suivi §171). Une build Development privée a aussi vérifié l’XP des éliminations, le niveau affiché et le passage au niveau 2, sur un seul PC (§177, [#342](https://github.com/zouavi/FRAYSHIFT/pull/342)). Il reste à vérifier la progression et la restauration sur deux PC. |
| 6 | Qualité, performances et préparation de l’alpha | Audit en lecture seule et premiers correctifs des accès privés (suivi §§172 et 174). Version Shipping lancée sur le PC de développement uniquement (§173). Le démarrage sur un Windows propre et la vérification des fichiers exacts avant diffusion restent à faire. |
| 7 | Version PC complète | Périmètre approuvé le 12 décembre, intégration et validation à terminer |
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
| Les validations qui restent avant la version Windows | [Checklist Windows](docs/PC_ACCEPTANCE_CHECKLIST.md) |
| Ce qu'il reste à faire pour la version PC (en anglais) | [docs/PC_COMPLETION_PLAN.md](docs/PC_COMPLETION_PLAN.md) · [jalons](https://github.com/zouavi/FRAYSHIFT/milestones) |
| Ce qui change d'une version à l'autre | [CHANGELOG.md](CHANGELOG.md) |
| Obtenir de l'aide | [SUPPORT.md](SUPPORT.md) |
| Les règles de conduite | [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) |
| L'avancement réellement testé et les blocages | [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md) |
| Héberger une partie et inviter des amis (en anglais) | [Guide de l’hôte](docs/PLAYER_HOSTING.md) |
| Reprendre les tests réseau sur deux PC (démarrage rapide en français) | [Guide deux PC](docs/TWO_PC_TEST.md#démarrage-rapide--reprendre-les-tests-sur-deux-pc) |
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
