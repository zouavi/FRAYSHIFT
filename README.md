# FRAYSHIFT

[![Validation](https://github.com/zouavi/FRAYSHIFT/actions/workflows/validate.yml/badge.svg)](https://github.com/zouavi/FRAYSHIFT/actions/workflows/validate.yml)
![Unreal Engine 5.8](https://img.shields.io/badge/Unreal%20Engine-5.8-0e1128)
![Cible Windows](https://img.shields.io/badge/Cible-PC%20Windows-0078d4)
![Jeu gratuit](https://img.shields.io/badge/Jeu-100%25%20gratuit-2ea44f)

**FRAYSHIFT est un FPS d'arène par équipes, entièrement gratuit, en développement sous Unreal Engine 5.8.** La première cible est le PC Windows. Ce dépôt contient le projet Unreal, ses outils et sa documentation.

Aucun contenu payant n'est prévu : ni skins payants, ni cosmétiques payants, ni DLC, ni packs, ni monnaie premium, ni avantage payant.

> **English summary:** FRAYSHIFT is a free team-based arena FPS in development with Unreal Engine 5.8. Windows PC comes first. The current public download is an early non-commercial test build, not a finished game or alpha. The project is source-available under non-commercial terms, not OSI-approved open source.

## Télécharger et essayer le jeu

**[Télécharger la version de test Windows — v0.1.0-test.1](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.1)**

Cette pré-version Windows x64 a été publiée le **1er décembre 2026**. Elle a été construite à partir du commit **27b98e4**, en configuration Development.

**Important : cette build est plus ancienne que la branche principale actuelle.** Elle ne contient donc pas nécessairement les fonctionnalités qui ont été développées depuis dans le dépôt.

### Installation

1. Télécharger l'archive **FRAYSHIFT-test-27b98e4-win64.zip** depuis la release officielle et extraire l'intégralité du dossier.
2. Lancer **fps.exe**.
3. Le joueur arrive dans l'arène avec des bots. Appuyer sur **M** pour ouvrir le menu.
4. Windows SmartScreen peut afficher un avertissement, car la build n'est pas signée. Ne continuer que si le fichier provient de la release officielle et si son empreinte SHA-256 correspond à celle-ci :

**b1cf4fc8647120256c80cb8b0bb1fe14aa2f9531d51572a98d314ea4b985e897**

### Ce qui est disponible dans cette build

- Une arène jouable avec des bots.
- Le multijoueur par connexion directe à une adresse IP : un joueur héberge la partie, les autres le rejoignent.
- Le port réseau utilisé est **UDP 7777**.
- Pour héberger : menu **M → Héberger**. Pour rejoindre : saisir l'adresse IP de l'hôte puis sélectionner **Rejoindre**.
- Sur Internet, l'hôte peut devoir rediriger le port UDP 7777 sur son routeur. Un réseau local virtuel peut aussi être utilisé.

**Avertissement réseau :** en connexion directe, l'hôte voit l'adresse IP des joueurs qui le rejoignent, et inversement. Ne rejoignez que des hôtes de confiance. Voir les [conditions d'utilisation](TERMS_OF_USE.md).

**Non inclus dans ce téléchargement :** les salons Epic Online Services, les invitations EOS, le chat vocal EOS et le matchmaking public. Cette version est un prototype de test, pas un jeu terminé ni une alpha.

### Tests réellement effectués

- L'archive a été extraite dans un dossier propre et le jeu a démarré sans crash.
- L'hôte et le client ont été testés sur le même PC, en boucle locale, avec deux redémarrages de partie.
- **Le jeu entre deux ordinateurs physiques distincts et le jeu sur Internet ne sont pas encore vérifiés.**

Voir les [notes de publication](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.1) et la [notice destinée aux joueurs](Tools/release/PLAYER_NOTICE.txt) pour les limites détaillées.

## État du développement

**État vérifié le 12 décembre 2026.** Ce tableau décrit le projet sur la branche principale, et non la build de test plus ancienne proposée au téléchargement.

| Phase | Objectif | État |
|---|---|---|
| 0 | Sécurisation du dépôt et état de référence vérifié | Validée |
| 1 | Première boucle FPS jouable sous Windows | Validée |
| 2 | Combat, autorité serveur et fondations réseau | En cours, non validée |
| 3 | Profil local, codes amis, invitations manuelles et connexion sans service central | Profil local, écran des amis, code de connexion temporaire et boutons du menu pause ajoutés (PR #182, #187, #195 à #198) et vérifiés sur un seul PC ; non validé ; EOS historique encore présent |
| 4 | Hôtes joueurs et serveurs dédiés gérés par les communautés | Non validé ; cible serveur dédiée et [guide opérateur](docs/DEDICATED_SERVER.md) ajoutés (PR #208), mode serveur dédié essayé dans l'éditeur sur un seul PC ; aucun exécutable serveur (il faut un moteur compilé depuis les sources) |
| 5 | Progression locale, sauvegardes complètes, export/import et récupération | Infrastructure seulement, non validée : export/import chiffré, dossier de sauvegarde, sauvegarde de carrière versionnée, réinitialisation locale complète (PR #190 à #194) ; le jeu alimente la carrière (parties, victoires, éliminations, morts ; PR #203 et #207), non vérifié en partie réelle ; aucune restauration testée sur un second PC |
| 6 à 9 | Qualité, version PC complète, Steam Deck et consoles | Non commencées |

**Seules les phases 0 et 1 sont officiellement validées.** La décision propriétaire du 6 décembre 2026 remplace EOS et le matchmaking central par un profil local, des codes amis, des codes de connexion partagés manuellement et des serveurs gérés par les joueurs/communautés. Depuis le 6 décembre 2026, le profil local, l'écran des amis, le code de connexion temporaire, l'export/import chiffré, le dossier de sauvegarde, la sauvegarde de carrière et la réinitialisation locale complète ont été ajoutés et contrôlés par des tests automatisés et des essais locaux sur un seul PC (preuves et limites : entrées 80 à 92 et 95 du [suivi](SUIVI_PHASES_RIXE.md)). Les connexions entre deux machines, la restauration sur un autre appareil, les règles de progression et le retrait du code EOS historique ne sont pas vérifiés. Le code EOS reste dans `main` comme implémentation historique à retirer avant une future build publique ; il ne constitue plus la cible.

**Ajouts récents sur la branche principale** (vérifiés sur un seul PC, absents de la build de test) : tableau des scores avec Tab (PR #205), seconde carte originale `Lvl_RixeDepot`, qui n'est pas la carte par défaut (PR #206), correction des bots qui n'attaquaient plus (PR #204), six préréglages graphiques et leur écran dans le menu (PR #210 à #216). Détails et limites : entrées 93 à 103 du [suivi](SUIVI_PHASES_RIXE.md).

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
| L'avancement réellement testé et les blocages | [SUIVI_PHASES_RIXE.md](SUIVI_PHASES_RIXE.md) |
| Tester le réseau sur deux PC (procédure pas encore exécutée, en anglais) | [docs/TWO_PC_TEST.md](docs/TWO_PC_TEST.md) |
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
