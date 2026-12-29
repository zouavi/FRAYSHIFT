# Où Rust peut compléter Unreal/C++

Cette note propose des essais pour la PR de carrière ; elle ne change pas la
[feuille de route](../../ROADMAP.md) ni le périmètre de la version Windows.

| Brique existante | Choix | Ce qui ferait pencher la balance |
| --- | --- | --- |
| [Lecture de la carrière](../../Source/fps/Private/RixeCareerSave.cpp) | Premier candidat côté jeu : le prototype valide le format canonique en Rust sûr, sans écrire. | Rejouer les mêmes copies Windows dans les deux lecteurs. Vérifier les valeurs, les limites et la décision sur les versions futures ; ne pas gêner la récupération de sauvegarde. |
| [Import des profils](../../Source/fps/Private/RixeLocalProfileSubsystem.cpp) et [exports chiffrés](../../Source/fps/Private/RixeSecureExport.cpp) | Candidat ultérieur pour l'analyse de l'enveloppe et des sections non-Unreal. Garder le déchiffrement existant, le format et la restauration dans un premier temps. | Parité sur anciens exports et sauvegardes volontairement abîmées, refus des entrées invalides sans écrire ; aucune modification des formats ni des primitives cryptographiques. |
| [Vérification d'une installation](../RixeIntegrity/README.md) | Garder Rust : il est déjà utilisé ici. Ne pas ajouter de vérificateur concurrent. | Vérifier le paquet exact ; réparation et mises à jour restent des travaux distincts à approuver. |
| [Rapport local de bogue](../../Source/fps/Private/RixeBugReport.cpp) | Garder la collecte et l'interface dans Unreal. Envisager un filtre Rust isolé seulement si les mesures ou les tests justifient un gain. | Même rapport utile, mêmes suppressions de données privées ou mieux, aucun envoi automatique ni régression. |
| [Comparaison des mesures](../perf_compare.py) | Garder Python pour les campagnes courtes. | N'envisager un analyseur Rust que si traiter une grosse quantité de journaux est réellement le goulot d'étranglement. |
| Rendu, shaders, Blueprints, bots, gameplay, réplication | Garder Unreal/C++. | Mesurer le goulot d'étranglement dans Unreal avant toute optimisation ; le langage ne corrige pas à lui seul un coût GPU ou une réplication lente. |

## Conditions avant de brancher le prototype dans le jeu

1. Sur Windows, produire une carrière neuve, une carrière avec progression
   et une sauvegarde de secours dans un profil de test. Utiliser uniquement des
   copies et ajouter des fichiers synthétiques : checksum invalide, doublon,
   dépassement de limite et version future.
2. Comparer les résultats et les compteurs Rust/C++ ; noter séparément chaque
   forme non canonique acceptée par Unreal mais rejetée par le prototype. Ne
   pas lier ce dernier au mécanisme de réparation tant que ces différences
   ne sont pas tranchées.
3. Mesurer sur le même PC le temps de validation et la mémoire, d'abord en
   isolant la lecture du disque, puis sur le chargement complet. Si un pont
   est envisagé, inclure ses copies et allocations dans la mesure. Ne rien
   intégrer si le gain de sûreté ou de maintenance ne justifie pas le coût,
   ou si le chargement et la récupération régressent.

Un résultat du prototype n'est ni une mesure de FPS, ni une validation du
chargement dans Unreal.

## Rejouer la comparaison sur Windows

Sur la branche du pilote, à la racine du dépôt, utilisez le lanceur normal du
projet. Il compile l'éditeur et le jeu et prend le verrou Unreal partagé :

```powershell
.\Tools\verify.ps1 -Tests RIXE.Save.RustParity -SkipBlueprints
```

Dans le `tests.log` de cette exécution (dossier `%TEMP%\rixe-verify`, puis
nom du dossier de la branche), repérez `RIXE_CAREER_PARITY_DIR=` et copiez le
chemin à sa droite. Utilisez uniquement le chemin de cette exécution réussie.
Le test écrit une carrière vide, une carrière avec progression et sa sauvegarde
précédente via le vrai écrivain C++. Il crée aussi deux copies synthétiques,
tronquée et de version future, puis 23 dossiers fictifs sous `compat/` : anciennes
formes encore acceptées, formes refusées et couples fichier principal/secours.
Le vrai chargeur C++ les lit et note sa décision et ses compteurs dans
`cpp-loads.tsv`. Chaque exécution est isolée sous
`Saved/RixeCareerParity` et ne lit aucune sauvegarde de joueur.

```powershell
cargo +1.100.1 run --locked --release --manifest-path Tools/RixeCareerCheck/Cargo.toml --example unreal_parity -- "<chemin affiché>"
```

La commande vérifie les cinq fichiers en lecture seule et compare les deux
lecteurs sur ces cas, puis compare la décision et les compteurs des 23 dossiers
avec les modules expérimentaux `compatibility` et `recovery`. Elle donne aussi la médiane de cinq séries de 2 000 appels,
sur la même carrière de 32 compteurs : analyse en mémoire et lecture depuis le
cache suivie de l'analyse. Conservez le résultat brut et la configuration du
PC. Ce premier essai ne mesure ni la mémoire, ni le coût d'un futur pont,
ni le chargement complet d'un profil. Les cas comparés ne prouvent pas une
parité universelle, ni l'écriture, la mise à l'écart d'un fichier abîmé ou deux
processus simultanés : le lecteur C++ reste le seul utilisé par le jeu. Ne pas utiliser ces temps pour choisir une
intégration ou annoncer un gain en jeu sans les mesures manquantes.
