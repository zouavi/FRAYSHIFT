# RIXE — registre de compatibilité des licences et de distribution

**Status (1 Dec 2026): every Unreal package is classified by owner decision. A free, noncommercial public test build may be distributed with the notices of `Tools/release/PLAYER_NOTICE.txt`. Commercial distribution remains blocked.**  
Le dépôt source est actuellement public. Le présent registre ne constitue ni une validation juridique ni une autorisation d'Epic. No qualified legal review was obtained (EUR 0 budget); the owner accepted that residual risk on 1 Dec 2026.

**Limite importante :** le statut `BLOCKED_PENDING_VERIFICATION` était, avant la décision du 1er décembre 2026, celui des 539 assets Unreal alors inventoriés ; c'est une règle de suivi, pas un contrôle d'accès. Au 26 décembre 2026, les 650 paquets du manifeste sont classés ; le statut `BLOCKED_PENDING_VERIFICATION` ne s'applique plus qu'à tout nouveau paquet non encore examiné. Tant que ces fichiers restent versionnés dans ce dépôt public, ils sont accessibles au clonage et au téléchargement ; la CI ne bloque pas cette exposition. Leur présence publique n'établit pas à elle seule une violation, mais elle ne doit pas être confondue avec une interdiction technique de redistribution. Aucun asset ni historique Git n'est supprimé ou réécrit dans le cadre de cet audit.

## Architecture de licences retenue

- **Logiciel et code source RIXE originaux : PolyForm Noncommercial 1.0.0**, dans le périmètre strict de `THIRD_PARTY_NOTICES.md` et du fichier `LICENSE`.
- **Œuvres artistiques et documentation RIXE originales : CC BY-NC 4.0**, dans le périmètre strict de `THIRD_PARTY_NOTICES.md` et du fichier `LICENSE-ARTWORK.md`.
- Les deux régimes sont « source available » / non commerciaux, pas des licences open source OSI. Ils permettent la consultation, l'étude, la modification et le partage non commercial dans leurs périmètres respectifs, mais aucun droit commercial n'est accordé aux utilisateurs.
- Le titulaire conserve la possibilité d'exploiter commercialement les seuls droits qu'il possède ou contrôle et peut accorder une autorisation commerciale distincte par écrit. Aucune licence n'attribue au titulaire les droits d'un contributeur tiers sans cession ou autorisation valable.
- Cette séparation est plus adaptée que l'usage de PolyForm seul pour tous les fichiers : le texte officiel PolyForm accorde des droits sur le « software », tandis que Creative Commons indique que ses licences conviennent aux éléments artistiques séparés d'un jeu (art et musique) et à la documentation, mais recommande des licences spécialisées pour les logiciels.
- Aucun droit d'Epic, d'un contributeur externe ou d'un tiers n'est transféré par ces décisions.

## Compatibilité Unreal / Epic

L'EULA Unreal actuelle (consultée le 28 novembre 2026) :

- Définit les « Examples » comme le code, les illustrations et les autres contenus situés dans les dossiers Samples et Templates de l'installation (§1).
- Autorise la distribution des Examples, y compris modifiés, en code source ou objet à tout tiers (§5(b)).
- La section 6(c) interdit d'utiliser, de combiner ou de distribuer la Licensed Technology avec du code/contenu dont la licence imposerait directement ou indirectement d'autres termes à tout ou partie de cette technologie. Elle ne dit pas que tout contenu non commercial est automatiquement incompatible.
- Les exemples cités sont GPL, LGPL (sauf simple liaison dynamique de bibliothèque partagée) et CC BY-SA. Elle ne nomme ni PolyForm Noncommercial ni CC BY-NC 4.0 : cette absence n'est ni une approbation expresse ni une interdiction nominative.
- Point important pour Fab : l'EULA §1 exclut explicitement les assets téléchargés depuis une marketplace opérée par Epic, Fab compris, de la définition de Licensed Technology. Ils relèvent de la licence de contenu affichée sur la fiche. Pour les ressources gratuites Standard ou CC BY, conserver cette licence distincte et ne jamais appliquer PolyForm/CC BY-NC à l'asset Fab.
- Pour un produit distribué incorporant la Licensed Technology, impose que celle-ci soit en code objet et fasse partie intégrante/inséparable du produit (§4). Les conditions de l'EULA imposent également certaines clauses à l'accord utilisateur final et aux crédits.

Le README indique que le projet provient du modèle « First Person / Arena Shooter ». Il faut encore prouver, pour les fichiers réellement présents, qu'ils proviennent bien de la distribution Samples/Templates d'Unreal 5.8 et sont des « Examples » au sens de l'EULA. Ne pas étendre automatiquement cette autorisation aux assets Starter Content, Fab, Learn, Quixel, plugins ou packs externes.

### Frais Unreal Engine — indépendants de Fab

- Les développeurs qui utilisent Unreal uniquement pour créer des jeux proposés au grand public n'ont pas besoin de sièges pour cet usage (§6(a)). Pour les autres usages, l'exception personnelle/indie dispense de sièges tant que l'individu et son groupe de sociétés ont généré moins de 1 000 000 USD de chiffre d'affaires brut au cours des 12 derniers mois (§6(b)).
- Les royalties d'un Royalty Product ne sont dues qu'au-delà de 1 000 000 USD de revenus bruts cumulés sur la durée de vie du produit ; un trimestre civil sous 10 000 USD de revenus du produit est également exclu. Taux standard : 5 % des Royalty Revenue applicables ; 3,5 % si les conditions « Launch Everywhere with Epic Release » sont remplies.
- Les ventes du produit sur Fab Marketplace ou Epic Games Store sont exclues du calcul des Royalty Revenue selon l'addendum. Les seuils de Fab à 100 000 USD et d'Unreal à 1 000 000 USD sont des mécanismes distincts.

## Fab — usage exclusif de ressources gratuites

Le périmètre retenu n'inclut ni la vente de ressources sur Fab ni l'achat d'assets payants. RIXE utilise uniquement des fiches gratuites et vérifie leur licence exacte.

Fab indique actuellement deux familles de licences gratuites :
1. **Fab Standard** : disponible en gratuit ou payant. Le résumé officiel permet d'utiliser/modifier le contenu et de distribuer un projet avec l'asset intégré. Il interdit de redistribuer l'asset brut à titre autonome. Le résumé est explicitement non contraignant ; le texte complet du Fab EULA prévaut.
2. **CC BY** : licence gratuite soumise aux conditions Creative Commons et à l'attribution de l'auteur selon la version affichée.

**Règle de sélection :** ne télécharger que les fiches affichant explicitement Fab Standard ou CC BY. Les fiches qui conservent l'ancienne licence UE Marketplace, ou qui affichent des termes différents, restent exclues jusqu'à examen distinct.

**Règle de stockage :**
- Les archives et sources Fab Standard restent localement dans FabPrivate/ et les imports Unreal dans Content/FabPrivate/. Ces chemins sont ignorés par Git.
- Le build peut intégrer ces ressources comme composants du jeu dans les limites du Fab EULA.
- Les sources Standard ne doivent pas être publiées seules dans le dépôt public. Le partage avec les véritables collaborateurs du projet doit suivre le workflow privé autorisé par la licence.
- Les assets CC BY peuvent être suivis dans le dépôt public lorsque la fiche l'autorise, avec attribution, URL de la fiche, version de licence et indication des modifications dans THIRD_PARTY_NOTICES.md.
- Ne jamais étendre PolyForm ou CC BY-NC aux assets tiers importés.

La procédure détaillée, les sources et la séparation avec l'EULA Unreal sont décrites dans FAB_UNREAL_LICENSE_DECISION_2026-11-28.md.

## Périmètres des licences

| Catégorie | Licence | Périmètre provisoire | Exclusions / contrôle |
|---|---|---|---|
| Code/outils RIXE | PolyForm Noncommercial 1.0.0 | Outils Python/DSL, code web original, Blueprints de gameplay, Blueprints d'armes, mappings d'entrée, logique des widgets UI | Exclure les dépendances tierces, les fichiers de provenance incertaine et les ressources Epic |
| Art RIXE | CC BY-NC 4.0 | Modèles, meshes, textures, matériaux visuels, skins, UI textures, sons, musiques, animations, autres œuvres graphiques originales | Auteur, source, droits et attribution vérifiés asset par asset |
| Documentation RIXE | CC BY-NC 4.0 | Markdown racine, cahier des charges, sections `spec/**` | Vérifier les contributions rédactionnelles et conserver les attributions |
| Assets mixtes / non classés | Aucune licence RIXE déclarée | Tout nouveau paquet non encore inscrit au manifeste | Auditer les dépendances avant toute classification |
| Epic / tiers | Licence d'origine | Engine, Examples, Starter Content, Fab/Learn/Quixel, plugins, assets téléchargés | Respecter strictement les conditions propres à chaque fournisseur |

Les chemins proposés dans `THIRD_PARTY_NOTICES.md` sont des périmètres candidats, pas une preuve que chaque fichier est détenu ou librement redistribuable.

## Inventaire fichier par fichier — état au 28 novembre 2026

Le dépôt contient 539 fichiers `.uasset` / `.umap` dans l'arbre Git audité : 251 candidats au template Epic, 75 candidats RIXE et 213 données de maps externalisées. Ces catégories sont fondées sur les chemins, pas sur l'inspection interne des paquets. Le manifeste `ASSET_PROVENANCE_MANIFEST.json` conserve le chemin, la taille et l'empreinte Git de chaque fichier ; `ASSET_PROVENANCE_AUDIT.md` décrit la méthode et les preuves requises. Audit binaire du 1er décembre 2026 (voir `THIRD_PARTY_NOTICES.md` section 4) : 333 fichiers sont identiques octet pour octet au template UE 5.8 First Person BP + Arena Shooter et sont classés Examples Epic soumis uniquement à l'EULA Unreal ; 123 sont des Examples Epic modifiés et 8 des acteurs de carte ajoutés (EULA Unreal uniquement, redistribuables comme Examples modifiés, §5(b)) ; 75 sont des créations RIXE (30 PolyForm Noncommercial, 45 CC BY-NC 4.0). Owner decision of 1 Dec 2026; no RIXE licence is applied to any Epic file. La CI vérifie que le manifeste couvre tous les paquets binaires et qu'aucun contenu n'a changé sans réexamen. **Inventaire courant (4 déc. 2026) : 547 paquets, soit 331 Examples Epic exacts, 124 modifiés, 16 données de carte ajoutées et 76 créations RIXE (31 PolyForm, 45 CC BY-NC)** ; les chiffres 539/333/123/8/75 ci-dessus sont un instantané historique (voir `ASSET_PROVENANCE_AUDIT.md`).

## Project configuration and repository automation — scope pending classification

The current explicit RIXE licence path lists do not separately classify `fps.uproject`, `Config/**`, `.github/**`, `.gitattributes`, `.gitignore` or `ASSET_PROVENANCE_MANIFEST.json`. These files may mix owner-authored project changes with Unreal/template defaults, generated metadata or third-party material. Do not assume the PolyForm or CC BY-NC grant covers them solely because they are committed in this repository. Their provenance and rights must be classified before a downstream redistribution or a broader licence claim. See `THIRD_PARTY_NOTICES.md`.

## Règles de distribution à appliquer

1. **Dépôt source :** PolyForm pour le code RIXE d'origine, CC BY-NC pour l'art et la documentation RIXE d'origine ; chaque fichier doit être classé et droits vérifiés. Les contenus Epic/tiers restent sous leurs licences propres.
2. **Examples Unreal :** leur redistribution source est possible uniquement si la source depuis Samples/Templates et leur statut d'Example sont établis pour la version utilisée (§5(b)).
3. **Starter Content et contenus provenant d'autres canaux :** appliquer leur licence propre. Ne pas assimiler ces contenus aux Examples.
4. **Build du jeu :** les éléments Epic intégrés doivent être distribués dans les formats et conditions autorisés, notamment en code objet comme partie inséparable du produit. Prévoir un EULA utilisateur final approprié et les crédits/avis requis.
5. **Fab :** télécharger uniquement des assets gratuits dont la fiche affiche Fab Standard ou CC BY ; conserver les sources Standard localement hors du dépôt public et attribuer les assets CC BY, conformément à `FAB_UNREAL_LICENSE_DECISION_2026-11-28.md`.
6. **Contributions :** ne pas considérer l'ouverture d'une PR comme une cession de droits. Aucune contribution externe ne doit entrer dans une release commerciale sans accord écrit distinct et examiné juridiquement, définissant les droits commerciaux nécessaires au propriétaire.
7. **Parité :** le contenu officiel et le catalogue cosmétique doivent être identiques et accessibles selon les mêmes règles à tous les joueurs ; aucune vente de skins exclusifs par des tiers ou avantage payant.
8. **Contrôle final :** refaire l'inventaire et le contrôle de licence sur l'artefact exact à publier, pas uniquement sur le dépôt de développement.

## Conclusion et portée de la décision

Le workflow Fab RIXE est limité aux ressources gratuites : Fab Standard ou CC BY uniquement, avec stockage privé des sources Standard et attribution CC BY. Aucun achat ni aucune vente de ressources Fab n'est prévu. Cette règle ne modifie pas les licences RIXE approuvées et ne s'applique pas rétroactivement aux paquets déjà classés par la décision du 1er décembre 2026.

Cela ne vaut ni approbation d'Epic des licences RIXE ni clearance juridique de la build complète. Les plugins, le package et l'interaction réelle avec l'EULA Unreal §6(c) doivent encore être vérifiés avant distribution publique ou commerciale. Pour les nouveaux modèles Fab gratuits, la vérification porte sur la fiche, la licence Standard ou CC BY, l'auteur, les dépendances et les conditions d'intégration.
