## 31. Internationalisation et retours communautaires — deux ajouts approuvés le 19 novembre 2026

Ces deux fonctionnalités sont approuvées. Elles complètent les systèmes de communauté, d'accessibilité, de statistiques et de modération déjà décrits. Elles restent planifiées jusqu'à leur implémentation et validation.

### 31.1 Internationalisation et localisation complètes
- Ordre des premières langues décidé par le propriétaire le 28 décembre 2026 : français (`fr`, première langue développée, actuellement disponible et langue de secours), anglais (`en`, deuxième langue développée), puis chinois simplifié (`zh-Hans`, troisième langue), et japonais (`ja`, quatrième langue demandée le 29 décembre 2026). L’anglais devient la langue par défaut des nouvelles installations après validation de ses ressources et de son interface ; le français, le chinois simplifié et le japonais deviennent sélectionnables après validation, sans réinitialiser une préférence locale existante. Cet ordre de développement ne constitue pas une déclaration de disponibilité.
- Chaque langue n’est sélectionnable dans le menu qu’après validation de l’interface et persistance du choix après relance, avec retour en français si un texte localisé manque. Vérifier les accents français, la longueur des textes anglais et la lisibilité des glyphes, de la police, de la ponctuation et des retours à la ligne du chinois simplifié et du japonais, aux résolutions et échelles d’interface supportées.
- Dans le candidat Windows du 28 décembre 2026, vérifier sur profil vierge le démarrage en anglais, puis le passage au français et au chinois simplifié sans recréer les huit cartes de comparaison de l’arsenal. Contrôler la cadence, le nombre de projectiles et les dégâts dans les trois langues, puis la préférence après chaque redémarrage. La relecture humaine des traductions reste ouverte.
- L’activation de l’interface ne signifie pas que les voix ou sous-titres ont été intégralement traduits ; ces périmètres se valident séparément.
- Concevoir RIXE pour être utilisable dans plusieurs langues, avec une architecture de localisation centralisée plutôt que des textes intégrés directement dans les Blueprints ou widgets.
- Traduire les menus, paramètres, tutoriels, notifications, objectifs, descriptions d'armes/accessoires, aides contextuelles, messages d'erreur et textes d'accessibilité.
- Prévoir une langue de secours clairement définie lorsqu'une traduction est absente ; ne jamais afficher une clé technique ou un texte vide au joueur.
- Permettre de choisir la langue de l'interface indépendamment, lorsque possible, de la langue des voix et des sous-titres.
- Prévoir sous-titres configurables et identification claire des informations audio importantes, sans donner aux sous-titres une information tactique indisponible aux autres joueurs.
- Gérer correctement caractères accentués, alphabets non latins, polices, sens d'écriture droite-à-gauche lorsque nécessaire, formats de nombres/dates et expansion du texte dans les interfaces.
- Éviter que les traductions longues coupent les boutons, menus, notifications ou éléments HUD ; tester chaque langue sur différentes résolutions et échelles d'interface.
- Autoriser des contributions de traduction communautaires dans un processus distinct de la version publiée : proposition, révision, validation, attribution facultative et historique des changements.
- Ne jamais publier automatiquement une traduction communautaire non vérifiée ; prévoir signalement et correction des traductions incorrectes, offensantes ou trompeuses.
- Ne pas fragmenter le matchmaking selon la langue de l'interface. Une préférence de langue pour le chat ou la communication peut être proposée si la population le permet, sans empêcher les groupes d'amis de jouer ensemble.
- Garder les termes de gameplay, noms d'armes, zones et commandes cohérents dans toutes les langues ; maintenir un glossaire de référence.
- Commencer par les langues réellement traduites et testées ; ne pas annoncer une langue comme disponible si sa couverture est incomplète.
- La localisation ne doit pas changer les règles, les statistiques, les valeurs d'armes ou les informations de gameplay.

### 31.2 Retours communautaires structurés sur la qualité et l'équilibrage
- Permettre aux joueurs de transmettre des retours contextualisés sur les cartes, armes, modes, apparitions, performances, réseau, lisibilité et expérience générale.
- Proposer des catégories et des formulaires courts, avec possibilité d'ajouter une description facultative ; éviter de demander des données personnelles inutiles.
- Permettre, lorsque le joueur le souhaite, de joindre des éléments utiles comme la carte, le mode, la version du jeu, l'arme concernée et un identifiant technique de partie non sensible.
- Distinguer clairement un avis subjectif, un problème technique reproductible et un signalement de comportement abusif ; les signalements de joueurs suivent les procédures de modération dédiées et ne deviennent pas des votes d'équilibrage.
- Regrouper et analyser les retours avec les données agrégées du jeu : taux d'utilisation, efficacité, résultats, distances d'engagement, taux de victoire, incidents réseau et contexte de mode.
- Détecter les campagnes de votes coordonnées, le spam, les doublons et les tentatives de manipulation ; ne pas laisser le volume brut de votes décider seul d'un changement.
- Ne jamais modifier automatiquement les armes, cartes, apparitions ou règles à partir des retours. Toute modification doit passer par une analyse, un prototype ou environnement de test, une validation et une possibilité de retour arrière.
- Donner de la visibilité sur l'état des retours : reçu, à l'étude, reproduit, corrigé, rejeté ou planifié, lorsque cela peut être communiqué sans divulguer d'informations sensibles.
- Publier périodiquement des synthèses anonymisées des problèmes étudiés et des décisions prises, y compris lorsqu'une proposition n'est pas retenue.
- Prévoir des limites anti-spam, des outils de modération, une politique de conservation limitée et une explication claire des données éventuellement collectées.
- Respecter le budget de 0 € : privilégier les outils internes et services gratuits dans leurs limites réelles, sans dépendance payante imposée.

### Priorités et critères communs
- Mettre en place d'abord l'architecture de localisation et le glossaire, puis traduire et tester les langues retenues par étapes.
- Développer les retours structurés après stabilisation du profil, des statistiques, de la modération et des mécanismes de test communautaire.
- Les deux systèmes doivent fonctionner sur les plateformes effectivement prises en charge, avec une interface adaptée au navigateur si ce client est développé.
- Toute contribution, traduction ou donnée communautaire doit être modérée, protégée contre les abus et soumise aux licences applicables.
- Ne pas retarder la première build jouable ; commencer par les fondations techniques nécessaires et livrer progressivement.


