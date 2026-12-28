# GPU Windows · UE 5.8.4

## Installation locale reproductible

Le module client Win64 x64 utilise le plugin Reflex 1.6 livré avec UE. Les deux plugins de mise à l’échelle sont facultatifs. Les répertoires ci-dessous sont exclus de Git. Fermer Unreal avant installation, puis recompiler le projet. Ne pas installer une deuxième copie dans le moteur.

| Archive officielle pour UE 5.8 | SHA-256 de la copie testée | Installation depuis la racine du dépôt |
| --- | --- | --- |
| [AMD FSR 4.1.2](https://gpuopen.com/learn/ue-fsr/) | 9D9B012CBD71CF72B2DD117B9F405CAB149AA0701EFD6D1D0B582ABB51DAEFE0 | Copier `UE-FSR-4_1_2/FSR-580/FSR` dans `Plugins/FSR` et le `LICENSE.txt` adjacent dans `Plugins/FSR/LICENSE.txt`. |
| [Intel XeSS 3.2.2](https://github.com/GameTechDev/XeSSUnrealPlugin/releases/tag/v3.2.2) | 4C1F8DEEC3FED0178036C103429A85FF954B0432701CF09D7D3EB40401DA7923 | Extraire `XeSS_UE5.8_Plugin_v3.2.2.zip` dans `Plugins/XeSS`, avec `XeSS.uplugin` et `Licenses` à ce niveau. |

Le chemin Unreal conserve l’anticrénelage du préréglage (TAA ou TSR) et son échelle. FSR et XeSS utilisent le mode Qualité en DX12. FSR choisit sa version selon le matériel. L’interpolation AMD utilise le chemin de présentation RHI sans remplacement DXGI asynchrone. Les images générées ne sont pas ajoutées au compteur moteur. Les options sont désactivées par défaut. XeLL et XeFG restent désactivés pour éviter qu’un deuxième gestionnaire de latence ou d’interpolation interfère.

## Redistribution

- [EULA Unreal, §§4 et 7](https://www.unrealengine.com/eula/unreal) et règles du dépôt dans THIRD_PARTY_NOTICES.md. Utiliser uniquement le composant Reflex intégré sous forme compilée dans le jeu. Ne pas extraire ni republier ses en-têtes ou le SDK. Le collecteur traite déjà NVAPI 615.
- Les plugins AMD et Intel ont une licence MIT. Les SDK binaires ont des conditions distinctes. Conserver les DLL officielles inchangées, toutes les notices, les exclusions de garantie et les restrictions des SDK. Le collecteur de licences lit le texte AMD du plugin et de FidelityFX, celui du plugin Intel, la licence Intel et les notices tierces XeSS. Une notice manquante bloque la collecte. Vérifier la sortie du collecteur sur les fichiers et les bibliothèques du véritable paquet Shipping avant diffusion.
- [DLSS pour UE 5.8](https://developer.nvidia.com/rtx/dlss) existe. Le téléchargement est soumis à la [licence RTX SDK](https://developer.download.nvidia.com/licenses/nvidia-rtx-sdk-license-2024.02.23.pdf). Aucun accord accepté pour le propriétaire, aucun binaire DLSS ou Streamline ajouté. Vérifier les redistribuables de production autorisés pour la version retenue, l’absence de double gestionnaire Reflex et la prise en charge annoncée par le SDK sur RTX avant intégration.

## Vérification

Sur une copie de test, lancer les tests `RIXE.GraphicsPresets` en NullRHI puis, avec les deux plugins et un profil jetable, démarrer UnrealEditor-Cmd sur `fps.uproject /Game/Variant_Shooter/Lvl_ArenaShooter -game -dx12 -windowed -ResX=1280 -ResY=720 -RixeGpuTest -ExecCmds="rixe.gfx.GpuCheck" -testexit="GPU check 6:"`. Ce test de développement écrit les réglages puis rétablit les modes initiaux. Vérifier chaque ligne `GPU check` et les erreurs des plugins. Une demande de mode ou un compteur de fenêtres Slate seul ne prouve ni le gain de latence ni la qualité visuelle. Contrôler aussi les transitions en combat, le HUD, le redimensionnement, le redémarrage et la version Shipping sur les matériels cibles.

Pour tester le repli, conserver un profil de test demandant XeSS et la génération AMD, puis ajouter `-DisablePlugins=XeSS,FSR` au lancement de l’éditeur. Le rendu doit rester sur Unreal et la génération indisponible. Éviter `-XeSSDisabled` avec XeSS 3.2.2 en mode jeu de l’éditeur. Ce commutateur interne a empêché le montage du shader ExtractUI.usf avant le démarrage du jeu.

Sur la GTX 1070 avec le pilote 582.78, le plugin AMD a initialisé FSR 3.1.6 pour la mise à l’échelle et l’interpolation. XeSS Qualité a fourni 58,83 % et FSR Qualité 66,67 % à 1 280 × 720. La sélection Unreal a rétabli 75 % pour le préréglage Équilibré. Le contrôle observe les états OFF, ON et ON + Boost du gestionnaire Reflex. Ces résultats ne valident pas les autres cartes ni une réduction de latence mesurée.

### Chargement dans le paquet Windows

Les versions ci-dessus ne fixent pas `EnabledByDefault`. UE 5.8 active donc chaque plugin de projet installé par découverte locale. Ne pas réintroduire de références `Optional` pour ces deux plugins dans `fps.uproject`. Dans le paquet Development monolithique, ces références empêchaient leur montage malgré la présence des DLL. La cible serveur les exclut explicitement. Les options de rendu restent désactivées au premier lancement. Pour une construction sans fournisseur tiers, omettre ses fichiers avant compilation. Conserver les dépendances du paquet produit.

Après chaque changement de version, tester le lanceur Windows Development sans `-EnablePlugins` avec les arguments de contrôle ci-dessus et un profil isolé. Vérifier le montage des deux plugins puis les sept étapes 0 à 6, y compris le retour à Unreal et la coupure de la génération. Répéter avec `-DisablePlugins=FSR,XeSS` et un profil demandant XeSS et la génération. La vue doit rester Unreal et les deux fournisseurs et la génération doivent être indisponibles. La commande de contrôle requiert une compilation avec FSR. Dans une construction sans FSR, vérifier le chargement de la carte et les réglages appliqués via les journaux du jeu.
