## 12. Chronologie maîtresse et ordre obligatoire de réalisation

Cette section constitue **la feuille de route générale de RIXE**. Elle organise les dépendances entre les exigences du document sans remplacer ni réduire les fonctionnalités approuvées. La section 24 définit uniquement la livraison rapprochée ; les ordres des sections spécialisées s'appliquent à l'intérieur de leur chantier, sous réserve des règles d'arbitrage ci-dessous.

### 12.1 Règles de pilotage et d'arbitrage

- **Priorité absolue :** préserver le dépôt et les données, protéger les secrets, vérifier les licences et corriger tout blocage empêchant de travailler ou de lancer le jeu.
- **Priorité de livraison :** obtenir d'abord une boucle FPS Windows réellement jouable, testable et reproductible. Ne pas attendre EOS, le matchmaking public, les statistiques avancées, les fonctions communautaires ou les plateformes secondaires pour produire cette première build locale.
- **Priorité produit :** après la boucle jouable, sécuriser le combat et le réseau direct, puis construire les fonctions sociales locales et l'hébergement par les joueurs/communautés. La progression reste locale et les sauvegardes sont sous le contrôle du joueur ; aucun service central n'est un prérequis.
- **Dépendances avant calendrier :** une étape ne peut être déclarée franchie que lorsque ses critères d'acceptation sont démontrés. Une date cible ne permet jamais de contourner un prérequis, une validation de sécurité, une licence ou un test.
- **Pas de parallélisation dispersée :** un seul chantier principal à la fois. Un travail secondaire n'est autorisé en parallèle que s'il est indépendant, réversible, de faible risque et ne retarde pas le jalon prioritaire.
- **Pas de suppression par report :** toute exigence approuvée qui n'est pas nécessaire au jalon courant reste planifiée. La reporter ne signifie ni l'abandonner ni la considérer comme livrée.
- **Aucune fausse validation :** distinguer systématiquement « spécifié », « commencé », « implémenté », « compilé », « testé », « validé sur build » et « livré ». Une preuve doit correspondre au niveau annoncé. Le statut des phases et leurs preuves sont consignés dans `SUIVI_PHASES_RIXE.md` ; la matrice ci-dessous reste un rattachement fonctionnel, pas une preuve de réalisation.

### 12.2 Chronologie générale par phases et critères de passage

**Décision propriétaire prioritaire du 6 décembre 2026 :** `DECISIONS_ZERO_DATA_2026-12-06.md` prévaut sur toute exigence antérieure contradictoire. Les phases 3 à 5 ci-dessous n'incluent aucun compte central, service tiers d'identité/social, présence, matchmaking, relais, stockage distant ou rapport central. Les fonctions anciennes des sections spécialisées ne sont conservées que si elles peuvent être réalisées dans ce modèle local et communautaire.

**Phase 0 — Sécurisation et état des lieux**
1. Vérifier la branche de travail, le commit, les changements locaux, les sauvegardes et la possibilité de revenir en arrière.
2. Auditer l'arborescence, les Blueprints, plugins, dépendances, secrets, licences, configurations et outils réellement disponibles.
3. Reproduire le blocage principal à partir d'une procédure claire ; relever les erreurs et distinguer faits vérifiés, hypothèses et inconnues.
4. Établir un état de référence : ce qui fonctionne réellement, ce qui compile, ce qui a été testé, ce qui est incomplet et ce qui est bloqué.

**Critère de passage :** dépôt sauvegardé, risques immédiats identifiés, blocage principal reproduit ou impossibilité de reproduction documentée, plan de correction concret. Aucun secret ou contenu non redistribuable ne doit être exposé.

**Phase 1 — Première boucle FPS Windows jouable**
1. Corriger le blocage qui empêche de lancer ou de jouer ; obtenir une compilation et une build de référence lorsque l'environnement le permet.
2. Stabiliser une seule carte pilote, un mode simple et le parcours de lancement.
3. Valider la boucle complète : déplacement, visée, tir, rechargement, dégâts, élimination, réapparition, score et fin de partie.
4. Utiliser des bots ou un fonctionnement local pour tester la boucle si le multijoueur en ligne n'est pas encore fiable.
5. Vérifier les sauvegardes essentielles et les réglages nécessaires au test.

**Critère de passage :** une build Windows exécutable permet de jouer une partie complète reproductible sans blocage critique connu. Si l'empaquetage est impossible, la raison, les preuves de compilation et les étapes restantes sont consignées ; la build n'est pas déclarée livrée.

**Phase 2 — Fondations FPS, combat, réseau et carte pilote**
1. Stabiliser sur une seule carte pilote le cœur du combat : déplacements, visée, tirs, cadence, munitions, dégâts, hit registration, morts, réapparitions et fin de partie.
2. Vérifier et renforcer l'autorité serveur sur les actions sensibles ; corriger les désynchronisations, doubles événements, RPC abusifs et incohérences de réplication.
3. Prototyper les mécaniques de gameplay indispensables déjà approuvées (notamment sprint, glissade, saut/franchissement, capacités et interactions) sur cette carte et un arsenal réduit ; conserver des timings, collisions et règles validés par le serveur. N'étendre qu'après tests concluants.
4. Stabiliser les équipes, les apparitions, les bots et leurs règles serveur ; conserver un fonctionnement jouable même si les services en ligne sont indisponibles.
5. Tester d'abord en local et avec plusieurs clients, puis sur plusieurs machines/réseaux via les chemins LAN/direct disponibles ; mesurer latence, gigue, pertes, déconnexions et reconnexions. Les tests directs sur plusieurs machines/réseaux constituent le chemin de validation cible ; aucun test EOS n'est requis pour l'architecture approuvée.
6. Établir une référence de performances et des budgets provisoires CPU/GPU, mémoire, temps de frame et charge réseau. Les préréglages avancés et l'optimisation finale restent ultérieurs.
7. Garder le classé désactivé tant que l'intégrité des résultats et les garanties d'hébergement ne sont pas suffisantes.

**Critère de passage :** boucle de combat stable sur la carte pilote, règles sensibles validées côté serveur, bots fonctionnels, tests réseau progressifs réalisés, régressions critiques corrigées et limites documentées. Les tests PIE locaux ne valent pas validation Internet. Les autres cartes du lancement ne bloquent pas ce jalon : elles seront validées après les fondations, avant l'alpha publique.

**Phase 3 — Identité locale, amis et connexion privée sans service central**
1. Compléter le profil pseudonyme local : identifiant aléatoire, pseudonyme choisi, liste d'amis, codes amis, suppression d'ami, blocage et sourdine.
2. Construire l'interface joueur pour ajouter/retirer un ami à partir d'un code partagé volontairement ; ne pas dépendre d'EOS, d'un compte Epic/Steam ou d'un service tiers.
3. Construire le code de connexion temporaire généré par l'hôte ; le joueur le copie et le transmet par le canal externe de son choix, puis son ami le colle dans le jeu.
4. Ne pas promettre de présence, de notification push, de liste d'amis en ligne, de rejoindre en un clic ou de matchmaking central : ces fonctions nécessitent un service de rendez-vous et sont exclues par la décision propriétaire.
5. Garder les données sociales sur l'appareil. Ne pas envoyer de rapports, d'identifiants permanents, de listes d'amis ou de progression à l'éditeur.
6. Vérifier le réseau en étoile, les alias temporaires, l'absence de fuite des IP des autres clients et l'information claire sur l'IP visible par l'hôte.

**Critère de passage :** le profil et la liste d'amis survivent aux redémarrages ; les codes amis et codes de partie fonctionnent dans les parcours testés ; les limites de présence et d'invitation manuelle sont compréhensibles ; aucun service central ou compte tiers n'est nécessaire. L'ancienne implémentation EOS reste historique jusqu'à son retrait testé et ne doit pas être activée dans une future build publique.



**Phase 4 — Hébergement par les joueurs et serveurs dédiés communautaires**
1. Stabiliser le serveur d'écoute hébergé par un joueur et les codes de connexion privés.
2. Produire une cible de serveur dédié Unreal et un guide d'installation, de configuration, de mise à jour et de modération pour les joueurs/communautés qui souhaitent héberger.
3. Permettre d'ajouter manuellement une adresse ou un code de serveur et de conserver localement les favoris. Aucun annuaire global ni liste centrale de serveurs n'est exploité par l'éditeur.
4. Permettre aux amis de se rejoindre au moyen d'un code temporaire transmis manuellement ; ne pas créer de service de présence ou d'invitation push.
5. Documenter NAT, pare-feu, redirection de port, disponibilité, sécurité, autorité réseau et limites d'un hôte joueur. Un serveur dédié communautaire reste sous la responsabilité opérationnelle de son administrateur.
6. Finaliser les cartes et modes retenus pour le lancement à partir des fondations réseau validées.
7. Les fonctions de groupe, d'observation ou de tournoi ne sont retenues que si elles peuvent fonctionner sur un serveur communautaire ou local sans service central.

**Critère de passage :** une build serveur dédiée est réellement produite et testée ; un opérateur communautaire peut l'installer sans intervention de l'éditeur ; des clients sur plusieurs réseaux rejoignent une partie au moyen d'un code/adresse ; les limites de connexion et de modération sont documentées. Aucun matchmaking public central n'est considéré comme livré.



**Phase 5 — Progression locale, sauvegarde et récupération contrôlées par le joueur**
1. Implémenter la progression persistante localement : XP, niveau, statistiques personnelles, défis, maîtrises, déblocages cosmétiques, préférences et paramètres compatibles.
2. Versionner le format de sauvegarde et écrire les fichiers de manière atomique ; gérer corruption, interruption d'écriture, migration de version et restauration sans écraser silencieusement une copie valide.
3. Fournir un export/import complet du profil, de la liste d'amis, des blocages, des paramètres et de la progression.
4. Chiffrer l'export localement avec un secret choisi par le joueur avant de recommander l'usage d'un dossier synchronisé par un fournisseur cloud tiers.
5. Autoriser le joueur à choisir un chemin de sauvegarde qui lui appartient. Ne pas intégrer d'API cloud, d'authentification tierce ou de synchronisation gérée par l'éditeur.
6. Ajouter une action de réinitialisation qui supprime toutes les données joueur gérées par FRAYSHIFT sur cet appareil ; énumérer et tester chaque emplacement. Expliquer que les copies exportées et versions conservées par un fournisseur externe sont supprimées par le joueur via ses propres outils.
7. Garder les statistiques et la progression locale distinctes des résultats compétitifs vérifiés. Ne pas annoncer de classement global ou de rang inter-serveurs infalsifiable sans autorité indépendante.

**Critère de passage :** la progression survit aux redémarrages et mises à jour compatibles ; un export chiffré restaure le profil complet sur un second PC ; les tests de corruption, interruption, migration et conflit de sauvegarde passent ; la réinitialisation locale couvre tous les fichiers gérés par le jeu ; aucun service de l'éditeur ne reçoit les données.



**Phase 6 — Qualité, performances et préparation de l'alpha**
1. Exécuter les tests de non-régression, tests réseau, tests de sauvegarde et tests de compatibilité pertinents.
2. Mesurer performances CPU/GPU, mémoire, temps de frame, 1 % low, chargements, saccades et charge réseau sur plusieurs configurations réellement disponibles.
3. Optimiser sans sacrifier la lisibilité compétitive, l'équité visuelle ou la stabilité ; intégrer les technologies graphiques uniquement après vérification de leur compatibilité et de leur licence.
4. Vérifier les trois cartes au maximum prévues au lancement, les modes retenus, les paramètres et le parcours de démarrage.
5. Produire une build Shipping/alpha propre, vérifier son lancement sur un environnement propre et préparer les notes, limites et procédure de retour arrière.

**Critère de passage :** build identifiée par branche, commit et version, tests réellement exécutés, aucun défaut bloquant connu dans le périmètre annoncé, licences vérifiées pour le contenu distribué et procédure de livraison documentée.

**Phase 7 — Achèvement et validation complète de la version PC Windows**
1. Terminer le périmètre fonctionnel approuvé pour la version PC Windows destinée à la sortie : fonctionnalités, modes, cartes, armes, interfaces, paramètres, accessibilité, services et contenus annoncés pour cette version. Les éléments explicitement classés comme mises à jour ou extensions postérieures à la sortie restent identifiés comme tels ; ils ne doivent pas être présentés comme inclus dans la version PC initiale.
2. Achever l'intégration et les tests de toutes les exigences retenues pour cette version PC. Aucun système essentiel ne peut rester en prototype, simulé, partiellement implémenté ou dépendant de l'éditeur Unreal.
3. Exécuter les tests fonctionnels, de non-régression, réseau, sécurité, sauvegarde, performances, compatibilité matérielle, installation, mise à jour et désinstallation sur des builds distribuables Windows.
4. Corriger tous les défauts connus reproductibles du périmètre PC avant validation. Aucun bug ouvert, crash, blocage, régression ou défaut fonctionnel connu ne peut être ignoré ou masqué ; chaque anomalie doit être corrigée et retestée, ou faire l'objet d'une décision explicite et documentée du propriétaire avant toute déclaration de version terminée.
5. Produire une build PC finale identifiée par version et commit, reproductible, installable sur un environnement propre, avec documentation, notes de version, procédure de restauration et preuves de tests.
6. Faire valider formellement le jalon « Version PC terminée » sur la base de critères et de preuves consignés dans `SUIVI_PHASES_RIXE.md`.

**Critère de passage :** le périmètre PC annoncé est complet et validé sur build distribuable Windows ; tous les tests requis sont réussis ; aucun défaut connu non résolu n'est laissé ouvert sans décision documentée du propriétaire ; les licences et la distribution sont vérifiées. Tant que ce jalon n'est pas explicitement validé, aucun portage, adaptation ou développement spécifique à une autre plateforme ne commence.

**Phase 8 — Compatibilité Steam Deck et autres plateformes**
Après validation formelle de la version PC terminée, engager la compatibilité Steam Deck selon la section 73. Les éventuels clients Linux natifs, navigateur ou autres plateformes ne sont étudiés qu'ensuite, chacun avec ses critères, son budget, ses tests et son autorisation propres. La version PC reste la référence commune et ne doit pas régresser.

**Phase 9 — Portages consoles à long terme**
Les portages PlayStation 5 et PlayStation 4 ne sont étudiés qu'après validation de la version PC et de la compatibilité Steam Deck. Ils restent soumis aux accès développeur/SDK, aux certifications, aux licences, au matériel de test, aux coûts et à l'accord explicite du propriétaire.

Learning Agents reste une expérimentation isolée et désactivable : définir un cas d'usage mesurable, établir une référence sans apprentissage, comparer les résultats et contrôler les coûts/performance. Il ne doit jamais bloquer la version PC ni sa validation.

### 12.3 Règles de lecture des priorités spécialisées

- Les sections 17, 22 et 25 précisent des exigences de réseau, de fiabilité, de sécurité et de licence. Leurs contrôles bloquants s'appliquent dès la phase concernée ; leurs fonctions avancées ne deviennent pas automatiquement des prérequis de la première build jouable.
- Les sections 26 à 29 détaillent le parcours multijoueur, les groupes et les fonctions communautaires. La décision propriétaire du 6 décembre 2026 exclut les éléments qui nécessitent un compte central, une présence distante, un lobby public ou un matchmaking central ; conserver uniquement les variantes locales et communautaires.
- Les sections 30 à 33 détaillent les performances, l'internationalisation, la maîtrise des armes et les approfondissements du combat. Les fonctions nécessaires à la stabilité ou à l'équité sont traitées avant les finitions et extensions.
- Les sections 34 à 43 ajoutent ou consolident des règles et fonctions spécifiques. Leur présence dans le cahier ne signifie pas qu'elles sont toutes exigées pour la première alpha ; suivre leurs dépendances et leur ordre local après validation du socle concerné.
- Les sections 44 à 70 ajoutent des outils, modes et services complémentaires (maintenance, HUD, modes de jeu, tournois, diffusion, aide, mises à jour, prolongation). Elles réutilisent les systèmes propriétaires existants et restent subordonnées à la première build jouable ; suivre leurs dépendances locales.
- Les sections 71 à 89 ajoutent des éléments d'arsenal, de contenu, d'accessibilité, de modes et de services. Leurs critères spécialisés restent applicables : les éléments retenus pour la version PC initiale doivent être terminés au plus tard dans la phase 7, tandis que la compatibilité Steam Deck de la section 73 relève de la phase 8 et les portages consoles de la phase 9.

#### Matrice de rattachement des sections à la chronologie

**Lecture au 26 décembre 2026.** Les références « suivi » renvoient aux entrées numérotées de `SUIVI_PHASES_RIXE.md`. Une preuve citée ne couvre que le point indiqué. Seules les phases 0 et 1 ont été acceptées. Le détail des exigences Windows 1.0 est dans `docs/WINDOWS_1_0_REQUIREMENTS.md`. Pour le périmètre initial, appliquer `DECISIONS_PC_SCOPE_2026-12-12.md`. Une exigence non citée dans cette décision garde son statut antérieur.

Cette matrice sert à vérifier qu'aucune exigence approuvée ne disparaît entre le cahier des charges et l'exécution. Elle indique le premier chantier pertinent, pas une obligation de tout livrer au même jalon.

| Sections | Phase(s) de référence | Rattachement et dépendance principale | Statut constaté | Commit / preuve de validation |
|---|---|---|---|---|
| 1–2 | 0, puis toutes | Vision, contraintes et état réel ; base de l'audit et de la traçabilité. | État initial établi | Suivi §8, acceptation des phases 0 et 1 le 24 novembre |
| 3 | 1–2, puis 4 | Boucle de gameplay et carte pilote ; extension aux cartes/modes de lancement après stabilisation. | Boucle testée sur Arena et Dépôt, sur un PC | Suivi §§8, 99, 152, 157, 200, 217, 251 et 252. Deux PC à tester (#250) |
| 4 | 3–4 | Profil local, codes amis, codes de connexion et hébergement par les joueurs/communautés ; aucun service central. | Profil et connexion testés sur un PC | Suivi §§86–90, 106, 150, 183 et 186. Réseaux distincts à tester (#250) |
| 5 | 2–4 | Autorité serveur et intégrité du combat avant toute fonction compétitive ou publique. | Correctifs et réseau dégradé testés sur un PC | Suivi §§9–24, 130–131, 172, 174, 175, 223, 251 et 252. Deux PC à tester (#250) |
| 6 | 1–2, puis 5 | Score de match de base dès la boucle jouable ; statistiques persistantes et détaillées ensuite. | Score, carrière et historique testés sur un PC | Suivi §§75, 92–95, 124, 177, 183, 185, 186, 210 et 244. XP sur deux PC à vérifier (#255) |
| 7 | 7 | Learning Agents expérimental, isolé et jamais bloquant.  | Non vérifié | Aucun enregistré |
| 8–9 | Toutes, validation finale en 6 | Mesures dès les fondations ; non-régression, qualité du dépôt et validation finale avant alpha. | Mesures et suite de tests en paquet sur un PC | Suivi §§53, 64, 158–160, 212, 228, 237, 238, 251 et 252. Limites de performance fixées par le propriétaire atteintes ; autres matériels à tester |
| 10–12 | 0, puis pilotage continu | Note historique non implémentable sans clarification ; règles agent et chronologie applicables à chaque tâche.  | Non vérifié | Aucun enregistré |
| 13–15 | 0 et 6 | Budget et licence audités dès le départ ; distribution et conditions d'alpha contrôlées avant publication. | Droits contrôlés ; audit de provenance sans défaut trouvé, mais non conclusif | Suivi §§184, 186, 226, 229, 230 et 251. Windows neuf et candidat exact à vérifier (#257) |
| 16 | 7, 8 et 9 | Parité du jeu, compatibilité et portages après validation PC. | Portages différés | Décision du 12 décembre et §12.2 |
| 17 | 2, 3 et 4 | Réseau direct, protection locale et modération par l’hôte. Mesures compatibles avec la décision du 6 décembre. | Essais locaux et réseau émulé | Suivi §§62–63, 107, 133, 181–183, 186, 223, 251 et 252. Deux PC à tester (#250) |
| 18 | 3 et 5 | Profil et progression locaux, sauvegardes et export chiffré sous contrôle du joueur. | Essais sur un PC | Suivi §§81–89, 106, 120–122, 124, 177, 183, 186, 225 et 244. Restauration et XP sur deux PC à vérifier (#254, #255) |
| 19–23 | 2 à 7 selon dépendances | Stabilisation réseau, anti-camping, statistiques, replays, accessibilité et confort ; chaque fonction suit son système propriétaire. | Réticule (§21), interface et menus à la manette intégrés | Suivi §§60, 153, 204, 239 et 243. Vraie manette à tester (#263) |
| 24–25 | 0–1 et 6 | Première build Windows ; audit de licence initial puis contrôle final avant toute distribution. | Première boucle Windows validée | Suivi §§8 et 35. Revoir les droits de chaque distribution |
| 26–29 | 3–5 | Ne conserver que les fonctions de groupe et de communauté réalisables sur un hôte/serveur communautaire et par codes manuels ; présence, lobby public et matchmaking central sont supersédés. | Salon privé testé sur un PC | Suivi §§183, 186, 191, 211 et 251. Dépôt par code manuel et retour après une coupure, en paquet Windows Development. Hébergement communautaire à confirmer (#253) |
| 30–33 | 2, 6 et 7 | Référence graphique et combat sur carte pilote ; profils finaux, internationalisation et extensions après mesures. | Préréglages et benchmark intégrés | Suivi §§98, 100–104, 151, 158–160 et 220. Autres matériels à tester |
| 34–38 | 2, 4, 5 et 7 | Équité des cartes/mouvements, informations de match, progression et systèmes communautaires selon leurs prérequis.  | Partiellement testé sur un PC | Suivi §§188 et 201 (réapparitions), 197 (alerte de connexion), 199 (résumé de mort). Le reste n’est pas vérifié |
| 39–43 | 2, 3, 5 et 7 | Conserver les préférences et la progression localement ; fonctions dépendant d'un matchmaking central ou d'une identité distante supersédées par la décision du 6 décembre. | Déplacements (§43.3), sprint et touches testés sur un PC | Suivi §§55–57, 206, 207 et 242. Réseaux distincts à tester (#250) |
| 44–47 | 2–7 selon dépendances | Maintenance, présence en partie, écran partagé, voix, HUD, commandes, informations tactiques et analyse des combats ; réutiliser les systèmes existants et valider chaque extension. | Partiellement testé sur un PC | Suivi §§207 (touches), 227 (radar et signaux), 239–241 (HUD). Le reste n’est pas vérifié |
| 48–54 | Après les fondations 2–5 et avant extension compétitive | Modes et expériences complémentaires ; prototypes indépendants, équilibre et validation spécifiques avant intégration aux playlists. | Jeu d’armes (§52) intégré et gagné en paquet | Suivi §§176–180, 187, 189, 194, 196, 216, 223, 240 et 252. Élimination au corps à corps et deux PC restants (#262), autres modes de ce groupe reportés |
| 55–59 | 2–7 selon dépendances | Approfondissements du combat/armement, tournois et modes supplémentaires ; fusionner avec les systèmes propriétaires et garder le classé désactivé tant que l'intégrité n'est pas démontrée. | Partiellement testé sur un PC | Suivi §200 (assistances). Tournois et modes supplémentaires après la 1.0 |
| 60–70 | 2–7 selon dépendances | Conserver les outils locaux et les fonctions compatibles avec des serveurs communautaires ; exclure les tableaux de santé de services de l'éditeur, signalements centraux et remontées automatiques. Exports de données à contrôler par le joueur. | Rapport de bug local (§69) et export lisible intégrés | Suivi §§123, 202, 205, 224 et 250. Aucun envoi automatique. Outils de réparation et de connexion hors du paquet 1.0 |
| 71–72 | 2–7 selon dépendances | Pipeline de fabrication de l'arsenal et personnalisation des écrans de chargement ; les éléments retenus pour la sortie PC sont achevés dans le périmètre de la phase 7, avec provenance et licences vérifiées. | Personnalisation du chargement intégrée ; arsenal partiel | Suivi §§105, 155 et 247. Nouveaux modèles d’armes en attente du propriétaire (PR 432) |
| 73 | 8 | Compatibilité réelle Steam Deck via Proton, uniquement après validation formelle de la version PC terminée en phase 7 ; ne pas créer un jeu séparé ni retarder le PC. | Après validation de la phase 7 | Aucun essai sur Steam Deck physique consigné |
| 74–89 | 2–7 selon dépendances | Parrainage, FOV, informations et sons de combat, modes, clans, confidentialité, choix de l'hôte, couleurs et observation ; rattacher chaque fonction à son système propriétaire et inclure dans la phase 7 celles annoncées pour la version PC initiale. Les fonctions explicitement postérieures restent identifiées comme telles. | Champ de vision, sons et couleurs testés sur un PC | Suivi §§143, 154, 193, 198, 208, 214, 239 et 241. Écoute (#258) et avis d’une personne daltonienne (#263) à obtenir |

Une exigence peut contribuer à plusieurs phases : sa version minimale nécessaire à la jouabilité ou à la sécurité est traitée tôt ; ses fonctions persistantes, sociales ou avancées sont livrées plus tard. Le report d'une partie avancée ne reporte pas une protection critique, et ne supprime jamais l'exigence.
- Une priorité locale indique l'ordre à respecter **dans son propre chantier**. Elle ne permet pas de passer devant un blocage de sécurité, de licence, de sauvegarde, de boucle jouable ou de réseau qui empêche le chantier de fonctionner.
- Lorsqu'une section spécialisée semble contredire la chronologie générale, ne rien supprimer ni interpréter silencieusement : identifier les deux passages, appliquer la priorité générale et les décisions explicitement approuvées les plus récentes, puis signaler toute ambiguïté qui change réellement le périmètre.
- Les anciens intitulés d'étapes dans `UNREAL.md` et les messages de commit sont des repères historiques, pas des jalons de la chronologie actuelle. La correspondance et les limites de preuve sont précisées dans `SUIVI_PHASES_RIXE.md`.

### 12.4 Sélection de la prochaine tâche par Claude

Au début de chaque session et après chaque jalon :
1. Lire cette section 12, la section 24 et les sections spécialisées utiles à la tâche.
2. Vérifier l'état réel du dépôt, de la branche, du commit, des fichiers modifiés, des builds et des tests ; ne pas se fier à un ancien rapport.
3. Identifier la phase active, son critère de passage, les prérequis validés, le blocage le plus important et la prochaine action vérifiable.
4. Choisir une tâche courte qui débloque ou fait progresser la phase active. Ne pas démarrer une extension simplement parce qu'elle est intéressante ou détaillée.
5. Si la phase est bloquée, traiter d'abord le blocage ; sinon, choisir une tâche indépendante de même priorité ou préparer le prochain test. Ne pas sauter une phase.
6. Après chaque modification, exécuter les validations pertinentes, consigner les preuves et mettre à jour le suivi de travail sans recopier le cahier.
7. Présenter un rapport bref : **phase active / tâche réalisée / preuves et tests / blocage restant / prochaine action**.

La chronologie est un ordre de dépendances, pas une promesse de durée. Toute estimation doit être révisée selon l'état réel du projet et les résultats observés.

