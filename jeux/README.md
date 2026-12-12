# Module de jeu BNN V1

Grille 10 x 10, flotte de cinq bateaux (5, 4, 3, 3, 2 cases). Les bateaux sont placés horizontalement ou verticalement, sans chevauchement ni sortie de grille. Le contact entre bateaux est autorisé.

## API

- `jeu_init_aleatoire()` : une fois au démarrage du programme.
- `grille_init(&tirs)` : initialise une grille de tirs sortants.
- `placer_flotte_aleatoire(&bateaux)` : initialise et place une nouvelle flotte.
- `appliquer_tir(&bateaux, c)` : retourne 1 pour un bateau touché, 0 pour un tir à l'eau ou une case invalide. Un tir répété garde le même résultat et ne change pas le compteur.
- `grille_flotte_coulee(&bateaux)` : retourne 1 lorsque les 17 cases de bateau ont été touchées.
- `grille_afficher(&g, titre)` : affiche les deux types de grilles. B = bateau, X = tir effectué (grille de tirs) ou bateau touché (flotte), o = à l'eau, . = vide.

Les fonctions de coordonnées, de saisie et de tir aléatoire de la V0 sont conservées. Les grilles de tirs ne doivent pas être réinitialisées en cours de partie V1. La grille de tirs sortants ne distingue pas touché et manqué, car le protocole actuel ne transmet pas ce résultat.

## Compilation et tests

À la racine du dépôt : `make`, puis `make test`.
Le test du module ne nécessite aucun réseau. Il vérifie notamment 1000 flottes, 100000 tirs distincts, les doublons et la condition de victoire.
