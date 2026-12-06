## 4. Multijoueur et services en ligne

### Décision d'architecture applicable
La décision propriétaire approuvée le 6 décembre 2026 (`DECISIONS_ZERO_DATA_2026-12-06.md`) remplace l'intégration EOS et tout service central contrôlé par l'éditeur. FRAYSHIFT ne doit pas exploiter de comptes, de matchmaking, de présence, de liste d'amis distante, de relais, de sauvegarde cloud, de signalement centralisé ou d'annuaire global de serveurs.

### Identité et fonctions sociales
- Aucun compte FRAYSHIFT, Epic, Steam ou autre compte tiers n'est nécessaire ni intégré.
- L'identité du joueur est un identifiant aléatoire local qui n'est pas dérivé du matériel, de l'adresse IP ou d'une identité civile.
- La liste d'amis et les blocages sont conservés localement.
- L'ajout d'un ami se fait par code ami partagé volontairement ou depuis une partie lorsque le joueur accepte de partager son identifiant.
- Le joueur peut copier un code d'invitation temporaire généré par l'hôte et le transmettre à ses amis par le canal externe de son choix. Les amis collent ce code dans le jeu pour rejoindre.
- Sans service de présence ou de rendez-vous central, le jeu ne peut pas garantir le statut en ligne d'un ami, une notification d'invitation instantanée ou un bouton « rejoindre » universel.

### Hébergement et connexion
- Deux modes d'hébergement sont prévus : serveur d'écoute hébergé par un joueur et serveur dédié hébergé par un joueur ou une communauté.
- L'éditeur ne fournit, n'administre, ne loue, ne supervise et ne finance aucun serveur de jeu ou relais.
- Le dépôt peut distribuer le logiciel et les instructions nécessaires pour qu'une communauté héberge son propre serveur dédié. Aucune disponibilité permanente n'est garantie.
- La connexion se fait par adresse/code de connexion communiqué directement par l'hôte ou l'administrateur du serveur. Aucun matchmaking public central ni annuaire global n'est prévu.
- Documenter les limites NAT, pare-feu, redirection de port, UPnP (uniquement si explicitement activé), qualité de connexion, avantage de l'hôte, déconnexion et indisponibilité du serveur.
- Utiliser une topologie en étoile : les clients se connectent uniquement à l'hôte/serveur. Ne pas transmettre l'adresse IP d'un client aux autres clients.
- L'hôte d'une partie directe voit nécessairement l'adresse réseau des clients qui se connectent. L'administrateur d'un serveur dédié peut également la voir. Informer les joueurs clairement.

### Confidentialité et protection
- Ne pas intégrer EOS, Epic Account Services, Steamworks Online, Nakama ou un autre service externe pour l'identité, les amis, les invitations, les sessions, la présence, le matchmaking, les rapports ou la sauvegarde.
- Ne pas transmettre d'IP, d'identifiant permanent, de chat, de voix, de statistiques ou de journaux à l'éditeur.
- Ne pas enregistrer la voix. Ne pas créer de liaison vocale directe entre clients ; la voix doit passer par l'hôte/serveur communautaire si elle est prise en charge, sinon elle reste désactivée.
- Mute, blocage et suppression d'ami sont locaux. Les sanctions sur un serveur dédié relèvent de l'administrateur de ce serveur ; aucun bannissement global n'est fourni par l'éditeur.
- Aucune télémétrie, analyse d'usage, remontée automatique de crash ou collecte publicitaire. Vérifier le comportement réel du moteur et de chaque build avant distribution.

### Intégrité et limites
- Un serveur d'écoute détenu par un joueur ne donne pas les mêmes garanties d'intégrité qu'un serveur dédié indépendant.
- La progression de carrière est conservée localement et peut être modifiée par son propriétaire. Les statistiques propres à un serveur communautaire relèvent de son opérateur.
- Ne pas présenter un rang global, un classement inter-serveurs ou une sanction globale comme vérifiés sans autorité indépendante, qui n'est pas prévue dans cette architecture.
- Maintenir une connexion directe de diagnostic pendant la migration et tester chaque chemin sur plusieurs machines/réseaux avant de retirer l'ancien code.

### Critères d'acceptation
- Un joueur peut créer un profil sans compte ni connexion à un service externe.
- Les amis et les blocages restent enregistrés localement après redémarrage.
- Un joueur peut partager un code ami et ajouter volontairement un ami.
- Un hôte peut générer un code de partie temporaire ; un ami peut le coller et rejoindre dans les scénarios réseau effectivement pris en charge.
- Les tests vérifient que les clients ne reçoivent pas les adresses IP des autres clients et que les limites d'exposition au host/administrateur sont annoncées.
- Aucun service central ou compte tiers n'est nécessaire au fonctionnement en ligne.
- Les serveurs dédiés communautaires sont empaquetés, documentés et testés avant d'être annoncés comme disponibles.

### Statut
Architecture approuvée ; implémentation partielle. L'état réel, les tests manquants et les composants EOS historiques sont suivis dans `SUIVI_PHASES_RIXE.md`.
