## 48. Mode parcours chronométré — ajout approuvé le 22 novembre 2026

Créer un mode indépendant des parties compétitives dans lequel les joueurs parcourent des circuits conçus pour tester la vitesse, la précision des déplacements et la maîtrise des mouvements.

### 48.1 Parcours, chronomètre et records
- Proposer des parcours composés d'obstacles, de plateformes, de passages étroits, de changements de hauteur et de séquences sollicitant les mouvements disponibles dans RIXE.
- Afficher un chronomètre précis, les temps intermédiaires et le temps final. Permettre de recommencer rapidement un parcours.
- Prévoir plusieurs niveaux de difficulté et des parcours de durées variées, des circuits courts axés sur un mouvement précis aux parcours plus longs combinant plusieurs techniques.
- Enregistrer les meilleurs temps personnels et, si un classement en ligne est proposé, séparer clairement les classements par parcours, difficulté et version du circuit.
- Garantir des conditions de comparaison identiques : même configuration du parcours et mêmes règles de déplacement. Les raccourcis accessibles par les mouvements normaux sont valides ; seuls les exploits (téléportation incohérente, sortie illégitime du monde, manipulation du chronomètre ou des règles) invalident un temps.
- Permettre de s'entraîner sans pression de classement et de consulter ses temps précédents pour mesurer ses progrès.
- Ne donner aucun avantage, bonus ou progression compétitive aux résultats obtenus dans ce mode.

### 48.1.1 Précision du propriétaire du 30 décembre 2026 : parkour libre
- Prendre VHOLUME (Steam) comme référence de liberté de mouvement et de fluidité du parkour FPS, sans copier ses niveaux, ressources, musique ni code. Créer une identité visuelle propre à FRAYSHIFT.
- Prévoir **deux cartes distinctes et leurs décors originaux** au premier lancement de ce mode. Les alternatives de difficulté dans un même décor ne remplacent pas deux cartes. Étendre ensuite le nombre de cartes progressivement.
- Permettre de courir, conserver son élan en l'air, sauter, glisser, grimper et enchaîner des déplacements sur les murs et des sauts muraux. Les adaptations spécifiques au parkour restent isolées du déplacement et de l'équilibrage des modes PvP.
- Privilégier des niveaux ouverts comportant plusieurs itinéraires et des raccourcis découverts librement. Le chronomètre mesure le trajet entre le départ et l'arrivée spatiale ; les repères et temps intermédiaires ne doivent pas imposer un slalom. La marche arrière et l'exploration légitime ne doivent pas invalider un record.
- Permettre une session sans pression : explorer à son rythme, recommencer immédiatement, afficher son temps et ses records si souhaité. Les huit secondes d'échauffement communes sont exclues du temps officiel. Aucune progression compétitive dans ce mode.
- Avant de déclarer ce mode terminé, valider de vrais parcours et leurs raccourcis sur les deux cartes, les mouvements chaînés, les retours/restarts, la musique facultative et le rendu sur les préréglages graphiques. Cette précision décrit l'objectif, pas l'état d'implémentation.

### 48.1.2 Précision du propriétaire du 30 décembre 2026 à 13 h 41–44 : mode sans armes
- Le mode de parcours libre, provisoirement nommé « Parkour » (nom définitif à confirmer), est un mode de déplacement **sans armes, sans équipement de combat et sans tir**. Aucun objet de combat n'est donné au personnage, ni au chargement, ni pendant l'échauffement, ni après un recommencement ou un changement de carte.
- Aucun tir, changement d'arme, visée ou rechargement ne doit fonctionner dans ce mode ; il n'y a pas de munitions ni d'affichage HUD de combat. Le personnage, les commandes de déplacement, de saut, de glissade, d'escalade, la caméra, le chrono facultatif et la musique restent accessibles.
- Cette règle s'applique à la version normale de FRAYSHIFT et à son code publié sur GitHub, pas seulement à une prévisualisation privée. Les modes de combat conservent leurs armes, commandes, HUD et règles actuels. Vérifier les deux cartes, l'arrivée, l'échauffement, les recommencements, la sortie du mode et la non-régression des autres modes.

### 48.2 Ambiance musicale et satisfaction
- Intégrer au lancement une sélection de trois morceaux musicaux au maximum, originaux ou correctement licenciés, spécialement choisis ou composés pour rendre les parcours agréables, rythmés et satisfaisants à terminer. Cette limite concerne la sélection officielle intégrée au jeu et pourra évoluer ultérieurement après décision explicite.
- Permettre au joueur de rechercher, sélectionner et lire ses propres fichiers audio présents sur son PC pendant le parcours, au moyen d'un sélecteur de fichiers et d'une barre de recherche dans les fichiers ou dossiers qu'il a explicitement choisis.
- La lecture de musique personnelle repose exclusivement sur les fichiers locaux du joueur : aucune recherche de catalogue musical sur Internet, aucun service de streaming, aucune API musicale en ligne et aucun abonnement ou paiement à un fournisseur externe ne doivent être nécessaires.
- Ne pas téléverser les fichiers musicaux, leurs chemins ni la bibliothèque personnelle du joueur. Limiter l'accès aux emplacements sélectionnés par le joueur et conserver ses préférences localement lorsque cela est possible.
- Prendre en charge uniquement les formats audio effectivement validés par le moteur et afficher clairement les fichiers incompatibles ou illisibles.
- Permettre de choisir un morceau, de mélanger les morceaux locaux sélectionnés ou de laisser le jeu choisir automatiquement une musique différente à chaque tentative.
- Synchroniser avec subtilité certains retours sonores ou effets d'ambiance avec le rythme musical, sans rendre les obstacles, les repères ou les sons utiles au gameplay moins audibles.
- Prévoir des réglages de volume séparés pour la musique et les effets sonores, ainsi qu'une option pour couper complètement la musique.
- Fournir une interface claire indiquant le morceau et son emplacement local, l'état de lecture et les commandes lecture/pause/suivant, avec une gestion compréhensible des fichiers manquants ou des erreurs de lecture.
- Faire évoluer la musique de manière satisfaisante pendant le parcours et lors de la réussite : montée musicale à l'approche de l'arrivée, accent sonore lors d'un passage réussi et conclusion musicale valorisante à la fin, sans ralentir ni bloquer le joueur.
- Éviter les répétitions trop fréquentes : varier les morceaux et, si possible, leurs transitions afin que les sessions restent plaisantes.
- Ne pas intégrer ni distribuer de musique commerciale sans les droits nécessaires. Les morceaux personnels restent des fichiers fournis et utilisés localement par le joueur.
### Priorités et critères communs
- Ce mode doit rester distinct du matchmaking et des statistiques compétitives ; ses records ne modifient ni le niveau du joueur ni son classement en partie.
- Réutiliser le système de déplacement et les outils de création de cartes existants lorsque cela est techniquement pertinent, sans imposer la création d'un éditeur supplémentaire.
- Tester la précision du chronométrage, la reproductibilité des temps, les collisions, les raccourcis, les performances et les transitions audio.
- La musique doit rester facultative et ne jamais masquer les informations sonores utiles dans les autres modes.
- Fonction secondaire : ne pas retarder la première build Windows jouable et respecter le budget de 0 €.


