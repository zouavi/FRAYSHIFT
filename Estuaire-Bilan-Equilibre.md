## Estuaire — Parties complètes et équilibre (25 décembre 2026)

Parties de 10 contre 10 entre bots, premier à 100, limite de 10 minutes. La carte est symétrique : les deux équipes ont les mêmes chemins et les mêmes départs.

| Partie | Rouge | Bleu | Durée | Apparitions | Touchés en moins de 3 s | Tués en moins de 5 s |
|---|---:|---:|---:|---:|---:|---:|
| Carte d’origine | 94 | 100 | 5 min 46 s | 209 | 4 | 1 |
| Finitions (`c1e59b7`) | 89 | 100 | environ 5 min 42 s | 207 | 18 | 0 |
| Version finale (`1370368`) | 100 | 96 | 5 min 42 s | 214 | 7 | 0 |

Passages au milieu de la carte, relevés par sondage (match suivant interrompu compris) :

| Relevé | Rouge : halle / quai / galerie | Bleu : halle / quai / galerie |
|---|---:|---:|
| Carte d’origine | 58 / 2 / 5 | 55 / 0 / 3 |
| Finitions (`c1e59b7`) | 36 / 14 / 2 | 33 / 12 / 1 |
| Version finale (`1370368`) | 46 / 4 / 1 | 43 / 7 / 0 |

**Constat** — Scores serrés, victoires des deux côtés, aucun bot bloqué, la partie suivante démarre sans déconnexion. Les bots passent surtout par la halle ; le quai et la galerie servent peu. Ce choix vient de leur recherche de position, commune à toutes les cartes : elle n’a pas été changée.

**Limites** — Trois parties entre bots ne prouvent pas l’équilibre entre joueurs. Les écarts entre parties peuvent venir du hasard. Estuaire reste hors rotation : la version 1.0 est approuvée avec Arène et Dépôt seulement.

**Fluidité** — Mesures du paquet : `docs/ESTUAIRE_PERFORMANCE.md`. Le bilan ci-dessous date d’avant ces finitions.

## Estuaire — Bilan de fluidité

Tests en **1080p, préréglage Équilibré, 19 bots actifs**.

| Zone | FPS moyens | 1 % les plus lents | Pic de temps d’image |
|---|---:|---:|---:|
| Quai | 75,4 | 42,9 | 26,5 ms |
| Halle | 71,6 | 40,2 | 44,9 ms |
| Galerie | 75,0 | 33,8 | 45,3 ms |

**Constat** — Aucune image au-delà de 50 ms. La galerie présente les baisses de fluidité les plus marquées, malgré une bonne moyenne.

**Limites** — Mesures courtes sur une seule machine, avec une traversée du quai, trois de la halle et une de la galerie. Les autres préréglages et la stabilité sur une partie prolongée restent à vérifier.
