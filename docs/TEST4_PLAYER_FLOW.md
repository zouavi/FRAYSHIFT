# FRAYSHIFT test.4 : vérifier le parcours joueur

Point de départ : [v0.1.0-test.4](https://github.com/zouavi/FRAYSHIFT/releases/tag/v0.1.0-test.4), commit de référence `64f4f43`. L’exécutable a démarré sur Arène, Dépôt et le stand ; des redémarrages en multijoueur ont été vérifiés en boucle locale. Ces essais ne couvrent pas toute la navigation manuelle dans les nouveaux écrans. Les cases ci-dessous restent à vérifier.

## P0 : pouvoir lancer une partie et en ressortir

Sur un PC Windows, extraire le ZIP dans un dossier propre. Utiliser un profil de test séparé, sans effacer les sauvegardes du joueur. Faire deux passages à la souris : un sur Arène et un sur Dépôt. Tester le client en boucle locale dans un passage séparé.

- [ ] **Menu → Jouer.** L’action principale se repère sans parcourir les réglages. La carte et l’état du salon correspondent à la partie. Si la connexion échoue, le message l’explique et laisse revenir ou réessayer.
- [ ] **Chargement → partie.** La carte demandée s’ouvre. L’écran de chargement disparaît à l’entrée en jeu ; le joueur récupère la souris et les commandes. Avec une image personnalisée, vérifier qu’elle apparaît sans empêcher d’entrer en jeu.
- [ ] **Partie → menu → nouvelle partie.** Après avoir quitté puis relancé, le curseur, les commandes et les informations du salon correspondent au nouvel état. Refaire le passage après un redémarrage de partie.

## P1 : rendre l’Arsenal lisible et prévisible

- [ ] Tester un modèle AR, un PM et un pistolet. Le modèle sélectionné se distingue du modèle équipé et le modèle visible correspond à la sélection après équipement.
- [ ] Revenir à **STANDARD**. L’apparence d’origine revient. Les variantes restent cosmétiques et les huit profils de cadence/dégâts ne changent pas.
- [ ] Ouvrir puis fermer l’Arsenal pendant une partie. La sélection suit le comportement prévu pour la session locale et les commandes de jeu reviennent. Ne pas présenter ces variantes comme répliquées chez les autres joueurs.

## Ordre des corrections

1. Corriger d’abord ce qui bloque une entrée ou une sortie de partie.
2. Corriger ensuite le problème qui rend le statut du lobby ou le choix de l’arme le moins clair.
3. Rejouer les étapes concernées sur Arène et Dépôt et noter le commit testé, la carte, le mode (solo ou boucle locale), le résultat et l’étape exacte en cas d’échec.

Laisser les animations et la finition visuelle après ce premier passage. La boucle locale ne valide pas le [test réseau sur deux PC](TWO_PC_TEST.md). Aucun changement d’équilibrage, retrait de Dépôt ou nouvelle publication n’est requis.
