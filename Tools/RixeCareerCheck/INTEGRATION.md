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
