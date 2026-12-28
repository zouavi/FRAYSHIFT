# FRAYSHIFT — localisation FR / EN / chinois simplifié (préparation)

Décision du 28 décembre 2026 : français (`fr`, langue source actuelle et secours), anglais (`en`, deuxième langue développée et futur défaut des nouvelles installations), chinois simplifié (`zh-Hans`, troisième langue). Une préférence locale déjà enregistrée doit rester prioritaire. Le choix de langue ne modifie ni les données de partie ni les mécaniques. La traduction des voix/sous-titres est une validation séparée.

## État vérifié de la source

- 485 clés littérales `LOCTEXT`/`NSLOCTEXT` distinctes (486 références), zéro appel non résolu dans l'inventaire statique. Le scan porte sur `Source/fps` hors fichiers de test; il ne constitue pas un gather Unreal ni une mesure de couverture du jeu.
- 74 appels `FText::FromString` à examiner (dont 9 littéraux directs). Des chaînes françaises restent intégrées au code, notamment dans `RixeGraphicsPanel`, `RixeMatchClock` et `RixeModeration`. Les `FString::Printf`, les autres usages de `TEXT`, descriptions et chaînes dynamiques doivent également être audités. Ne pas traduire les identifiants, protocoles, commandes ou noms techniques; remplacer uniquement les textes visibles au joueur par des `FText` localisables.
- 8 paquets UI sous `Content/Rixe/UI`, dont six `WBP_*`, sont listés mais non inspectés : recueillir leurs chaînes via Unreal, ainsi que les textes des autres assets admissibles. Aucun contenu binaire n'a été changé.
- `RixeKeyBindings::UseFrenchNames()` est appelé au démarrage hors éditeur (`fps.cpp`) et enregistre le français pour la langue courante de Windows; c'est un point à corriger lorsqu'un choix de langue existe. Conserver les noms moteur comme source et enregistrer les traductions pour leurs cultures réelles, avec secours FR. Vérifier la réactualisation au changement de langue.
- Le salon V4 (`RixeLobbyPanel.cpp`) a reçu 41 clés `NSLOCTEXT` nouvelles : onglets, libellés, état prêt, amis, code masqué et compteurs. Le véritable état prête/pas prête continue à commander les couleurs, et le cache compare aussi les booléens ; les identifiants, codes complets et pseudonymes ne sont pas traduits. Les textes statiques traversent `FText` jusque dans Slate. Les chaînes de résultat dynamique et le rafraîchissement lors d’un changement de culture doivent encore être revus. **Ce patch de source n’a pas été compilé ni exécuté.**
- Aucun sélecteur de langue ni ressource de localisation compilée n'est activé par ce lot.

## Catalogue de préparation (non activé)

`Localization/Draft/source_inventory.json` recense les clés et textes français avec références source. `Localization/Draft/translations.json` propose des traductions par culture (`en`, `zh-Hans`) pour les 485/485 clés littérales recensées, dont le menu (40), les réglages graphiques (179), les autres panneaux (225) et le salon V4 (41 nouvelles clés). Les deux ensembles correspondent exactement à ces clés; les placeholders sont conservés. Les chaînes hors macros et les assets ne sont pas inclus. Les traductions doivent être révisées par des locuteurs et testées dans leur contexte; ces chiffres ne représentent pas la couverture de l'interface entière.

```powershell
python Tools/localization_inventory.py         # vérifie snapshot, clés et placeholders
python Tools/localization_inventory.py --write # rafraîchit l'inventaire après modifications source
```

Les identifiants utilisent `namespace,key`. La correspondance avec les PO générés officiellement devra être vérifiée; ne pas injecter directement ces brouillons dans les fichiers runtime. Maintenir les placeholders (ex. `{0}`), marques, commandes, noms approuvés et catégories. Ne pas déduire une traduction d'une ressemblance entre deux clés.

### Glossaire initial (à faire réviser)

| FR | EN | Chinois simplifié |
|---|---|---|
| Jouer | Play | 开始游戏 |
| Paramètres | Settings | 设置 |
| Retour | Back | 返回 |
| Quitter | Quit | 退出 |
| Profil | Profile | 个人资料 |
| Amis | Friends | 好友 |
| Salon | Lobby | 大厅 |
| Rejoindre | Join | 加入 |
| Partie privée | Private match | 私人对局 |
| Code de connexion | Join code | 加入代码 |
| Prêt | Ready | 就绪 |
| Match à mort par équipe | Team Deathmatch | 团队死斗 |
| Jeu d'armes | Gun Game | 枪王模式 |
| Historique des parties | Match history | 对局记录 |
| Qualité graphique | Graphics quality | 画质 |
| Performance | Performance | 性能 |
| Enregistrer | Save | 保存 |
| Langue | Language | 语言 |
| Français | French | 法语 |
| Anglais | English | 英语 |
| Chinois simplifié | Simplified Chinese | 简体中文 |

## Polices et rendu du chinois simplifié

Le projet utilise notamment `FCoreStyle::GetDefaultFontStyle` (Roboto/Slate). Aucun fichier `.ttf` ou `.otf` propre au projet n'a été trouvé dans `Content`. L’inspection statique des tables cmap des polices TTF Slate de l’UE installé montre que `DroidSansFallback.ttf` couvre les 595/595 points de code Han et ponctuation CJK/pleine largeur du brouillon, tandis que les variantes Roboto n’en couvrent aucun. Cela ne prouve ni le rendu, ni la présence du fallback dans le paquet Windows. Ne pas dépendre d'une police système; vérifier la police composite et le fallback chinois simplifié effectivement empaquetés, y compris les glyphes locaux et styles gras. Si nécessaire, choisir une police redistribuable CJK SC (par exemple Noto Sans SC, sous réserve de vérification de la licence et de la source exacte), archiver la licence et contrôler le droit de redistribution. Contrôler les caractères Han, la ponctuation chinoise, la largeur, les retours à la ligne sans espaces, la saisie IME et le texte mixte FR/EN/zh-Hans. Aucun téléchargement, import ou changement de police n'a été fait ici.

## Cible de collecte Unreal 5.8 (préparée, non exécutée)

`Config/Localization/FRAYSHIFT_Gather.ini` reprend les étapes de gather source/asset, manifest/archive et export PO avec `NativeCulture=fr`, `CulturesToGenerate=fr/en/zh-Hans`. Le code de culture `zh-Hans` est également utilisé par la configuration de localisation Engine de l'UE installé; vérifier la correspondance avec les locales utilisateur `zh-CN` et `zh-SG` dans les tests. La langue native du gather reste le français (les textes sources sont français), indépendamment du futur défaut anglais dans l'interface. La collecte des assets vise `Content/Rixe`, `Content/Variant_Shooter` et `Content/FirstPerson`. `FRAYSHIFT_Compile.ini` prépare l'import PO officiel puis la génération de `.locres`. Les sorties seront dans `Content/Localization/FRAYSHIFT`; rien n'est généré actuellement. Ces configurations ne modifient pas `DefaultEngine.ini`, `DefaultGame.ini` ni les cultures du package. Elles doivent être testées sur la version du moteur utilisée :

```powershell
# À lancer plus tard sur un worktree de test, après disponibilité et autorisation.
$Project = (Resolve-Path .\fps.uproject).Path
$UE = 'D:\UE_5.8'
$Gather = (Resolve-Path .\Config\Localization\FRAYSHIFT_Gather.ini).Path
& "$UE\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $Project -run=GatherText "-Config=$Gather" -unattended -nop4
if ($LASTEXITCODE -ne 0) { throw 'Gather failed' }
```

Vérifier les conflits et le nombre de clés dans les PO officiels, notamment celles issues des Blueprints. Mettre les traductions révisées dans les PO officiels; importer et construire via le second INI avec le même commandlet. Ne pas publier des ressources partielles et ne pas ajouter de langues sélectionnables avant les validations ci-dessous. Le français reste le texte de secours natif et la langue actuellement disponible. Ne pas forcer l'anglais tant que ses ressources réelles ne sont pas validées.

## Ordre et critères de validation avant activation

1. Recenser les textes visibles C++/Blueprint/menus, puis migrer les littéraux vers `LOCTEXT`/`NSLOCTEXT` (ou String Tables) avec clés stables, sans traduire les identifiants internes. Contrôler que les sources natives sont FR et que les chaînes formatées utilisent `FText::Format`, pas un texte français reconstruit.
2. Traduire et réviser EN en premier puis chinois simplifié; vérifier placeholders, pluriels, nombres, accents et termes du glossaire. Garder les chaînes dont la traduction manque en FR.
3. Ajouter le réglage de langue indépendant des voix/sous-titres. Appliquer et persister la langue localement; redémarrer puis vérifier que le choix est conservé. Après validation EN, une nouvelle installation choisit EN par défaut indépendamment de Windows; respecter les choix locaux déjà enregistrés. FR si une ressource ou traduction manque; aucun texte vide ni clé technique visible. Rendre FR et zh-Hans sélectionnables lorsqu'ils sont effectivement validés.
4. Vérifier la police CJK réellement utilisée/redistribuable et le fallback de tous les widgets, HUD, notifications et messages. Faire vérifier caractères et ponctuation par un locuteur de chinois simplifié (p. ex. « 设置 », « 简体中文 », « 团队死斗 », « 语言：简体中文 »), composition IME, texte mixte, chiffres et placeholders.
5. Vérifier l'accueil, Lobby V4, paramètres, arsenal et historique, les messages d'échec/reconnexion, les textes du HUD, clavier/manette, retour du match et relance. Vérifier noms/valeurs/commandes inchangés. Tester les débordements aux échelles supportées, notamment 960×600 et 1920×1080; la traduction longue ne doit pas recouvrir les contrôles ni masquer le contenu.
6. Vérifier la vraie build Windows empaquetée avec les cultures et ressources effectivement incluses, y compris le démarrage sans Internet. Comparer captures FR/EN/zh-Hans et la persistance du choix, tester le secours FR à partir d'une traduction intentionnellement manquante. Valider chaque langue avant de la proposer. Ne déclarer les voix et sous-titres disponibles que selon leurs propres résultats.

Ce lot ne valide aucune langue supplémentaire, aucune traduction complète et aucun rendu Unreal. Le test d'inventaire vérifie seulement les clés littérales, conflits, références et placeholders du brouillon. Le moteur et les assets visuels restent inchangés.
