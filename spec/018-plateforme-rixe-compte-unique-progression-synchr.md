## 18. Identité locale, progression persistante et sauvegardes sous le contrôle du joueur

Cette section remplace l'ancien modèle de compte RIXE centralisé, de progression synchronisée par un service de compte et de liaison obligatoire ou facultative à des comptes de plateforme. La décision propriétaire du 6 décembre 2026 dans `DECISIONS_ZERO_DATA_2026-12-06.md` prévaut.

### Identité locale
- Aucun compte RIXE et aucune authentification auprès d'EOS, Epic, Steam ou d'un autre fournisseur tiers.
- À la première utilisation, le jeu crée un identifiant aléatoire conservé localement. Il ne doit pas être dérivé du matériel, de l'adresse IP, d'un nom civil ou d'un compte de système d'exploitation.
- Le joueur choisit son pseudonyme. Son identité persistante et son pseudonyme ne sont pas diffusés à tous les participants d'une partie : un alias temporaire est généré pour chaque match.
- L'identifiant permanent est partagé uniquement dans le cadre volontaire du code ami.

### Progression locale
- Enregistrer automatiquement sur l'appareil du joueur la progression qu'il choisit de conserver : XP, niveau, statistiques personnelles, défis, maîtrises, déblocages cosmétiques et préférences compatibles.
- Ne transmettre cette sauvegarde à aucun serveur de l'éditeur ni service externe intégré au jeu.
- Permettre au joueur de consulter, exporter, restaurer ou réinitialiser ses données locales.
- Écrire les sauvegardes de façon atomique et versionnée ; conserver une copie de secours locale ; gérer les fichiers corrompus et les migrations de version sans écraser silencieusement une sauvegarde valide.
- Les sauvegardes locales sont contrôlées par le joueur et peuvent être modifiées. Elles ne constituent pas une preuve indépendante de résultat compétitif. Les classements globaux et rangs inter-serveurs vérifiés ne font pas partie de cette architecture.

### Transfert et sauvegarde facultative
- Proposer un export/import complet qui comprend l'identité locale, la liste d'amis, les blocages, la progression, les paramètres et les données de carrière nécessaires.
- L'export doit être chiffré localement avec un secret choisi par le joueur avant qu'il soit recommandé de le placer dans un dossier synchronisé par un fournisseur tiers.
- Permettre de choisir un chemin de sauvegarde appartenant au joueur, sans intégration API, compte, jeton ou identifiant cloud.
- Le joueur peut placer son export chiffré dans un dossier synchronisé par son propre logiciel cloud. FRAYSHIFT ne se connecte pas à ce fournisseur et ne voit pas les identifiants du compte cloud.
- Les copies exportées, historiques de versions, corbeilles ou sauvegardes conservées par un fournisseur tiers doivent être supprimés par le joueur selon les outils de ce fournisseur.
- La restauration sur un autre PC se fait par import du fichier/code de sauvegarde. Aucun compte central ne permet une restauration automatique.

### Amis et invitations
- La liste d'amis est stockée localement avec le pseudonyme et l'identifiant aléatoire volontairement partagé par l'ami.
- L'ajout et la suppression d'amis, ainsi que le blocage et la sourdine, ne nécessitent aucun serveur central.
- L'hôte crée un code de connexion temporaire et le transmet par le canal choisi par les joueurs. Le destinataire colle le code dans le jeu.
- Sans présence centrale, les amis ne voient pas un statut en ligne fiable et les invitations ne peuvent pas déclencher une notification push indépendante du jeu.

### Compatibilité des plateformes
- La priorité reste la version PC Windows complète, puis la compatibilité Steam Deck conformément à la phase 8.
- Le Steam Deck utilise le même jeu PC ; aucun Steam Cloud ou service social Steam n'est requis par FRAYSHIFT.
- Le transfert d'une sauvegarde entre appareils se fait par export/import ou par un dossier personnel choisi par le joueur.
- Tout éventuel client futur doit utiliser un format de sauvegarde documenté et compatible, sans créer de compte central ou de synchronisation automatique gérée par l'éditeur.

### Critères de validation
- Une progression locale survit à la fermeture du jeu, au redémarrage et à une mise à jour compatible.
- L'export/import restaure exactement le profil, les amis et la progression sur un second appareil.
- Le joueur peut réinitialiser ses données locales et comprendre quelles copies externes ne sont pas supprimées par le jeu.
- Aucun flux ne transmet la sauvegarde au développeur ou à un service tiers intégré.
- Les tests couvrent sauvegarde interrompue, corruption, fichier d'une version antérieure, mauvais secret, conflit entre deux copies et restauration.
- Aucune synchronisation multi-appareils n'est annoncée avant validation sur au moins deux appareils physiques.

### Statut
Au 14 décembre 2026, le profil local, les sauvegardes versionnées, l’export chiffré et la progression de carrière ont fait l’objet de tests sur un seul PC (`SUIVI_PHASES_RIXE.md`, §§81–89, 92, 95, 106, 120–124). La vérification des XP en partie réelle (#255) et la restauration intégrale sur un second PC physique (#254) restent ouvertes. La phase 5 reste à valider.
