# Contrôles Windows du 27 décembre 2026

Branche locale `codex/defauts26`, base `d9d1692`, Unreal Engine 5.8.4. Un seul PC. Le paquet Development antérieur `dev-be3aff58-aim` sert aux recherches de reproduction réseau. Les essais du code modifié sont distingués ci-dessous. Aucune validation de phase ou de diffusion.

## Réseau et saccades

| Cas | Observation | Conclusion |
| --- | --- | --- |
| [#296](https://github.com/zouavi/FRAYSHIFT/issues/296) | `Tools/packaged_listen_restart_test.py` sur Dépôt lancé en premier, puis Arène et Dépôt. Deux changements de manche par lancement. Les trois fichiers `processes.json` indiquent zéro sortie avant nettoyage et zéro dump. | Fermeture spontanée non reproduite. Aucun changement de code réseau. |
| Arrivée tardive | Le premier essai échoue au contrôle du relevé par manche. Le client B rejoint environ 2 s avant un changement de carte, son premier relevé tombe dans `Untitled_1`, puis il joue sur Arène. Le deuxième essai réussit. Les arrêts imposés par le script sont consignés séparément. | Ce relevé manquant ne prouve pas une fermeture. |
| Ancien `views` | La relecture de `convergence_bdo2w95n` reproduit le constat statistique de la deuxième manche, client Axolotl, P99 de 428 cm pour 280 cm admis, maximum 471 cm. Le 25 décembre à 08 h 11 min 55 s UTC, le personnage 880 monte près de BP_JumpPad3 (0, −1150, 200) tandis que le serveur le situe encore au départ (−239, −1319, 298). Le client reçoit deux corrections à 55,801 et 55,802 s. RTT médian 367 ms. | La divergence à la réapparition est visible dans les traces. Elles ne prouvent pas pourquoi les mouvements divergent. Le nouvel essai à trois clients passe, RTT médian de 369,5 ms sur le lien dégradé. Aucun seuil modifié. |
| Arène | En arrivée tardive, Unreal signale 166,04 et 180,18 ms d’attente sur les clients et jusqu’à 156,75 ms sur l’hôte au remplacement de la texture `RixeRadarMap`. Chaque radar reçoit désormais une texture transitoire distincte. | Blocage identifié au changement de manche. Les pics historiques en pleine partie (§237, mouvement des projectiles et attente physique) ne sont pas expliqués. |

Les essais réseau ont partagé le PC avec des travaux de compilation par moments. Les durées observées pendant ces essais ne constituent pas une mesure de performance de référence.

## Erreurs des captures

Les journaux des vues `e8f91e7` et `1cf7f69` contiennent chacun 20 erreurs `Condition failed` avant l’initialisation du moteur, en français. Une sonde locale temporaire a rejoué les tests de démarrage individuellement. Sur les 429 tests énumérés, trois produisent ces 20 erreurs en français et aucun ne les produit avec `-culture=en`.

| Test du moteur | Assertions en échec |
| --- | ---: |
| `System.Core.Experimental.UnifiedError.CreateErrorMessage` | 7 |
| `System.Core.Experimental.UnifiedError.CreateErrorMessageWithContext` | 4 |
| `Core.Logging.StructuredLogFormat` | 9 |

Les tests comparent les messages et le formatage localisés à des chaînes attendues par le moteur. Voir `Engine/Source/Runtime/Core/Tests/Experimental/UnifiedError/UnifiedErrorTests.cpp` et `Core/Tests/Logging/StructuredLogFormatTest.cpp`. Aucun filtre d’erreur ajouté, aucune modification du moteur ou de la langue du joueur.

## Modifications et limites

- **Porte.** Quand le rayon serveur et la sphère du client choisissent des battants différents au point de jonction, le serveur réessaie une fois, 1 cm vers le centre du battant visé. Il conserve les obstacles et contrôle la portée. À la jonction, le rayon visant le battant droit touchait le gauche dans la reproduction isolée. Le lien avec le signalement en partie reste à confirmer. Le test utilise deux battants adjacents dans un monde Unreal isolé, des deux côtés, avec un obstacle puis hors de portée.
- **Accessoires.** La page Classes indique que les accessoires dépendent de l’arme principale. Leur indisponibilité après sélection de l’arme secondaire correspond à la règle existante.
- **Sauvegarde.** Avant correction, les assertions sur le radar, les choix de menu et l’effacement du radar échouaient. Les deux fichiers passent désormais par la sauvegarde chiffrée, avec vérification de leur classe. Le code en clair les exclut. Le chargement des emplacements menu et radar est limité à 256 Kio. Les sections d’export sont limitées à 64 Kio avant allocation. L’import attend l’écriture en cours avant de consulter l’état de l’historique.
- **Caisses.** Le relevé de la carte identifie six caisses physiques dorées, cinq rouges et deux bleues. Seules les six dorées utilisent désormais la finition bleu-gris du nord. Sur les couleurs de base, la distance CIELAB simulée passe de 31 à 94 en deutéranopie et de 44 à 101 en protanopie. Ce calcul ne mesure pas les pixels éclairés en partie. Validation artistique et humaine encore nécessaire.
- **Récapitulatif.** Le projectile conserve le résultat de `RixeIsHeadX` employé pour les dégâts. Le serveur vérifie la victime et distingue tête et corps dans une rafale. Les explosions et les sources inconnues ne reçoivent pas de zone inventée. L’entrée du manifeste correspond au Blueprint modifié. Aucun droit nouveau n’est déduit de cette vérification.

## Régression sur le code modifié

Les six commits locaux de `1625297` à `6eddccb` ont été contrôlés sur la base de `d9d1692`. Le changement visuel `da1102b` est isolé. Aucun paquet redistribuable produit ou publié.

- Windows Development, cibles `fpsEditor` et `fps` compilées. Avertissement de dépréciation C4996 dans RixeAudio. Compilation de tous les Blueprints sans erreur, avertissement ou échec de chargement.
- Suite Unreal RIXE. Premier journal interrompu après 126 résultats. Relance complète avec rapport JSON et sortie 0, 121 succès sans avertissement et 8 avec avertissements (graphismes, profils, sauvegardes et menu), aucun échec ou test omis.
- 273 tests Python portables et 55 tests de diffusion réussis. Cohérence des spécifications, contrôle statique du projet et génération OBJ et PNG réussis.
- Accueil sous Unreal en mode jeu, à 1280 × 720, avec deux répertoires utilisateur neufs. Sélection de Dépôt et du radar à 30 m, sauvegarde via « Mes données », restauration sur le second profil. Le menu affiche 30 m et les empreintes SHA-256 des fichiers RixeRadar et RixeChoixMenu correspondent chacune à l’original.
- Classes. Sélection du revolver, constat des boutons grisés et du nouveau libellé, puis retour au fusil d’assaut et sélection effective du point rouge. Vérification des deux captures.
- Récapitulatif. Le trajet au clavier n’a pas provoqué de mort locale. Après déplacement du joueur par commande de test dans l’Arène, des tirs de bots ont déclenché un récapitulatif. Le journal de l’affichage mentionne « Pistol, corps » dans le titre et les deux lignes, 60 puis 40 PV. L’attaquant bot reste « joueur inconnu ». Le cas tête et la séparation des rafales mixtes sont contrôlés par test automatisé. La mise en page du récapitulatif et le transport vers un autre PC restent à vérifier.
- Trois changements de manche en mode jeu sans nouveau signalement de blocage sur RixeRadarMap. Cela ne valide pas les temps de trame en combat.
- D’autres erreurs de démarrage apparaissent en mode jeu de l’éditeur, notamment la règle GameFeatureData absente et le chargement de modules Python des outils Unreal. Elles sont distinctes des 20 assertions étudiées.

Les journaux locaux utiles se trouvent sous `Saved/` dans le répertoire de travail, notamment `Report26/index.json`, `recheck.log`, `final-bp.log`, `HomeWrite.log`, `HomeRead.log`, `HomeArsenal.log`, `ArenaPlay.log`, `Route26.log` et `Recap26.log`. Les contrôles en mode jeu de l’éditeur ne couvrent pas un nouveau paquet Windows.
