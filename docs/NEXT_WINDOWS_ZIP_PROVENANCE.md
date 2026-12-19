# FRAYSHIFT — provenance à vérifier avant le prochain ZIP Windows

Relevé de la source au 19 décembre 2026 : [`main be09d93`](https://github.com/zouavi/FRAYSHIFT/tree/be09d9356a91ed9ac089deaa7b16c9182f4bdf5d). Ce n’est ni un inventaire du ZIP final, ni un avis juridique, ni une nouvelle autorisation de diffusion.

## Versions sources couvertes par les notices existantes

Le [manifeste source figé](https://github.com/zouavi/FRAYSHIFT/blob/be09d9356a91ed9ac089deaa7b16c9182f4bdf5d/ASSET_PROVENANCE_MANIFEST.json) donne la liste fichier par fichier. Les 578 paquets Unreal de `Content/` correspondent à leur chemin, taille et empreinte : 471 soumis aux conditions d’Epic, séparément de 31 entrées PolyForm Noncommercial et 76 entrées CC BY-NC 4.0. Ces références ne couvrent que les octets répertoriés. Toute différence par rapport à cette base doit être examinée.

### Dépôt : les 16 versions déjà consignées

Les entrées ci-dessous sont classées CC BY-NC 4.0 dans la base, avec l’attribution **FRAYSHIFT by zouavi**. Les contenus référencés qui relèvent d’Epic conservent leurs propres conditions. Ne pas réutiliser cette liste pour les modifications du hall.

| Paquet sous `Content/Rixe/Maps/` | Empreinte Git sur la base |
|---|---|
| `Depot/MI_Depot_Asphalt.uasset` | `a41653cf9e9018eddced82197824c25c5eed6c2c` |
| `Depot/MI_Depot_Blue.uasset` | `f42d9d10f4f615b0e4471cdd81cd3629e0ea5a8a` |
| `Depot/MI_Depot_Concrete.uasset` | `04c357423c9b26e3e1699930b52818f768ef7f46` |
| `Depot/MI_Depot_ConcreteDark.uasset` | `43a508528ba9faf9259feb2bbe4e0c71eddc8749` |
| `Depot/MI_Depot_Far.uasset` | `6f7d96fc2b718f57692b5f35258c60c6aeb1c9e8` |
| `Depot/MI_Depot_Lamp.uasset` | `e6720d807fad3b31c1a63afb6a365ba177417668` |
| `Depot/MI_Depot_Olive.uasset` | `625eecf53b71b3489f3e58a1466357677af36657` |
| `Depot/MI_Depot_Red.uasset` | `953e57488e684aeb8e24005be62a0082af6b7d0d` |
| `Depot/MI_Depot_Rust.uasset` | `7a2d28217fdbccc8e4704152a68c90b749f6d7c0` |
| `Depot/MI_Depot_Steel.uasset` | `056942769ca21ec58782b2015a4a3f96fa73707a` |
| `Depot/MI_Depot_SteelDark.uasset` | `0ebd2707a36779ac13f59ac9bdb79d3f24f817e6` |
| `Depot/MI_Depot_Teal.uasset` | `58a9e42b7fc137b9681f3c9bb872272ec4a23907` |
| `Depot/MI_Depot_Wood.uasset` | `b05370df7f4d48387c48cfc574151582468ecc24` |
| `Depot/MI_Depot_Wrap.uasset` | `96c54f4e3542ed31a58d514d84a71bc9e2bff81f` |
| `Depot/MI_Depot_Yellow.uasset` | `28aa7cec9e9205d3ab0751acb1d265d8f9720104` |
| `Lvl_RixeDepot.umap` | `0ed15e49dbd66bb47c1c9539ab9a7d1f919b405a` |

## Versions à garder hors du ZIP en attendant le contrôle

Les versions suivantes de la [PR #319](https://github.com/zouavi/FRAYSHIFT/pull/319), tête `02d7fd7ef5ed68a792b0185cd1189406f04d16b1`, ne correspondent pas aux entrées portant le même nom dans le manifeste :

| Paquet sous `Content/Rixe/Weapons/Materials/` | Empreinte Git de la variante dans #319 |
|---|---|
| `MI_Skin1_Body.uasset` | `557ddf58dd5b81bd5b674ec167ee8e2673eccb23` |
| `MI_Skin2_Body.uasset` | `4bedb03019036dc8ff79c64fad6d1338a3e952e8` |
| `MI_Skin3_Body.uasset` | `69dbff6289c03d0a0ceffb3cf41c7b9a49d33a1e` |
| `MI_Skin4_Body.uasset` | `eb9b071d4adb5d5ddb3021dfe17f271148f6a797` |
| `MI_Skin5_Body.uasset` | `a692592d2a3bb33a3c13b8fec8a0b6cfa59ae201` |
| `MI_Skin6_Body.uasset` | `40e7629a0b46fe5f4d0361a126e50177c76b55fc` |

`MI_Skin0_Body.uasset` correspond au manifeste : il ne fait pas partie des six variantes à écarter. Garder hors du paquet public les révisions locales non vérifiables ici : les ajouts du hall de Dépôt, FieldGloves et les finitions locales de STANDARD. Ne pas intégrer Estuaire par défaut au prochain ZIP : c’est un lot séparé, dont les éventuelles décisions antérieures doivent être rattachées aux fichiers exacts avant inclusion. Ne pas déduire d’un nom, d’une PR ouverte ou d’un succès de CI qu’un fichier est autorisé.

## Avant la publication

1. Identifier le commit du candidat et l’empreinte SHA-256 du ZIP. Conserver une copie privée.
2. Vérifier les différences de source par rapport à la base : nouveaux chemins, tailles et empreintes modifiées, et dépendances des paquets retenus. Ne rien réutiliser d’une version non classée sans preuve et décision correspondant à ses fichiers exacts.
3. [Inventorier le contenu exact destiné aux joueurs](PACKAGE_PROVENANCE_CHECK.md), y compris IoStore si présent, les plugins et les notices. Les empreintes Git servent à identifier la source, pas à comparer directement des paquets cuits.
4. Conserver l’inventaire et les décisions associées à ce ZIP. Une preuve absente ou inconclusive bloque la publication ; ni une archive de test précédente ni une validation statique ne remplace ce contrôle.

Voir aussi le [registre des licences](../LICENCE_DISTRIBUTION.md) et les [notices](../THIRD_PARTY_NOTICES.md).
