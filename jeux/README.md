# Module de jeu BNN V1

Grille 10 x 10, flotte de cinq bateaux (5, 4, 3, 3, 2 cases). Les bateaux sont placés horizontalement ou verticalement, sans chevauchement ni sortie de grille. Le contact entre bateaux est autorisé.

## API

- `jeu_init_aleatoire()` : une fois au démarrage du programme.
- `grille_init(&tirs)` : initialise une grille de tirs sortants.
- `placer_flotte_aleatoire(&bateaux)` : initialise et place une nouvelle flotte.
- `appliquer_tir(&bateaux, c)` : retourne 1 pour un bateau touché, 0 pour un tir à l'eau ou une case invalide. Un tir répété garde le même résultat et ne change pas le compteur.
- `grille_flotte_coulee(&bateaux)` : retourne 1 lorsque les 17 cases de bateau ont été touchées.
- `grille_afficher(&g, titre)` : affiche les deux types de grilles. B = bateau, X = touché, o = à l'eau, ? = tir en attente de résultat, . = vide ou non visé.
- `grille_resultat_tir(&tirs, c, touche)` : transforme une case déjà tirée en touché (1) ou à l'eau (0), sans incrémenter à nouveau le compteur.

Les fonctions de coordonnées, de saisie et de tir aléatoire de la V0 sont conservées. Les grilles de tirs ne doivent pas être réinitialisées en cours de partie V1. La grille des tirs sortants distingue maintenant les tirs touchés et à l'eau grâce aux résultats transmis par le réseau.

## Protocole V1

Les messages sont des lignes terminées par `\n`. Les messages `start`, `continue <case>`, `1wins` et `2wins` sont conservés. Une ligne `touche` ou `eau` est ajoutée après chaque tir pour informer le tireur de son résultat.

1. Serveur -> client : `start`.
2. Client -> serveur : coordonnée, par exemple `B7`.
3. Serveur -> client : `touche` ou `eau`.
4. Serveur -> client : `1wins` si la flotte est coulée, sinon `continue <case>`.
5. Client -> serveur (si continue) : `touche` ou `eau` pour le tir du serveur.
6. Client -> serveur : `2wins` si sa flotte est coulée, sinon prochaine coordonnée ou `q`.

Recompiler les deux programmes ensemble : les anciennes versions ne comprennent pas les lignes de résultat.

## Compilation et tests

À la racine du dépôt : `make`, puis `make test`.
Le test du module ne nécessite aucun réseau. Il vérifie notamment 1000 flottes, 100000 tirs distincts, les doublons et la condition de victoire.
