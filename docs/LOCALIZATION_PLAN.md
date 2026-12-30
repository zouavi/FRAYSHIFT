# FRAYSHIFT — localisation de l’interface

La cible UE `FRAYSHIFT` utilise le français comme source et secours. Une installation sans préférence démarre en anglais. Le premier bouton de Paramètres → Graphismes passe d’English à Français puis à 简体中文, 日本語 et revient à English. Le choix reste local. La langue des voix et des sous-titres ne change pas.

## Chargement

- `Config/DefaultGame.ini` déclare le chemin des ressources, `Language=en` et le préréglage d’internationalisation EFIGSCJK. La liste de base du moteur inclut en, le projet ajoute fr, zh-Hans et ja.
- `UKismetInternationalizationLibrary::SetCurrentLanguage` applique la langue et écrit la préférence dans la section Internationalization de GameUserSettings.ini en jeu. Le moteur lit la préférence avant le défaut du projet. Les sessions PIE dans l’éditeur ne reproduisent pas nécessairement cette écriture. Tester en jeu autonome avec un UserDir dédié puis redémarrer sans argument de culture.
- Les noms des touches InputCore sont enregistrés pour leur propre culture. Les touches physiques, les commandes, les noms de joueurs, les identifiants des armes et les données de statistiques restent inchangés. Les intitulés de classes construits par le Blueprint avec des FString sont localisés sur les widgets de choix uniquement.
- Le texte de secours provient du littéral français des macros ou de l’asset. Conserver les clés en cas de révision, ainsi que les paramètres numérotés et la distinction entre nom affiché et identifiant.
- Le moteur fournit DroidSansFallback.ttf dans Slate/Fonts et l’associe à zh-Hans dans LegacySlateFontInfoCache.cpp. Le fichier DroidSans.tps désigne AndroidOpenSourceProject. La licence livrée par UE se trouve dans Engine/Source/ThirdParty/Licenses/AndroidOpenSourceProject_License.txt. Conserver les mentions requises lors de la diffusion.

## Actualiser les ressources

Depuis la racine du projet, compiler fpsEditor Win64 Development puis utiliser PowerShell.

```powershell
python Tools/localization_inventory.py --write
$ue = 'D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$project = (Resolve-Path fps.uproject).Path
& $ue $project -run=GatherText "-Config=$pwd\Config\Localization\FRAYSHIFT_Gather.ini" -unattended -nop4 -nullrhi
if ($LASTEXITCODE) { throw 'GatherText' }
python Tools/localization_inventory.py --normalize-po
if ($LASTEXITCODE) { throw 'Normalisation PO' }
```

La normalisation retire le commentaire d’identifiant redondant uniquement si le contexte PO porte le même identifiant. Le champ text_id de l’inventaire désigne ce même identifiant pour les textes C++.

Comparer le manifeste et les PO sous Content/Localization/FRAYSHIFT. Relire le contexte et la source de chaque changement. Mettre à jour les PO en, zh-Hans et ja et, pour les macros C++, le miroir Localization/Draft/translations.json. Ce miroir ne remplace pas le PO des assets. Ne pas importer de propositions fuzzy. Les paramètres {0}, {1} etc. doivent rester identiques en nombre et en identité. Les exemples de chemins contenant une barre oblique inverse suivie de R demandent un contrôle particulier à l’export UE.

```powershell
& $ue $project -run=GatherText "-Config=$pwd\Config\Localization\FRAYSHIFT_Compile.ini" -unattended -nop4 -nullrhi
if ($LASTEXITCODE) { throw 'Import / compile' }
python Tools/localization_inventory.py
python -m unittest discover -s Tools -p 'test_*localization*.py'
```

Versionner manifeste, PO, archives, locmeta et locres ensemble. Les tests comparent les archives aux textes C++ et contrôlent les paramètres. Ils ne mesurent pas la couverture de chaînes assemblées par des Blueprints, les textes réseau ni les coupures à l’écran.

## Contrôles de livraison

Rejouer les quatre langues depuis l’accueil et au redémarrage, à 960 × 600 et 1920 × 1080. Vérifier les touches, les réglages, les classes, les erreurs, le salon et le HUD. Inspecter le contenu du package et la police CJK, et tester le changement sans arguments de langue. Faire relire les traductions en contexte et contrôler l’IME. Ne pas déduire d’un test local la validation réseau ou la conformité d’une distribution publique.

Le japonais (`ja`) a passé les contrôles locaux du 30 décembre : deux compilations, 147 tests Unreal, sept parcours de menus et un parcours de match Development (voir SUIVI_PHASES_RIXE.md §285). La persistance, les glyphes et les noms de touches ont été observés ; le contrôle par un locuteur natif, l'IME, les chaînes dynamiques non parcourues, le paquet Shipping et la distribution publique restent à valider.
