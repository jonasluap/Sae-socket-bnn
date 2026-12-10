# Bataille Navale Net - V0

Client et serveur TCP en C avec le module de jeu partagé `jeux/bnn_jeu.c`.

## Compiler

```bash
make
make test
```

## Jouer

Terminal 1 : `./serveur_v0`

Terminal 2 : `./client_v0 127.0.0.1 5000`

Choisir une case de A1 à J10. Taper `q` pour quitter. La V0 ne gère ni bateaux ni victoire. Le module empêche les tirs répétés et arrête la session si la grille est pleine.

## Protocole

Chaque message est une ligne terminée par `\n` (sans envoyer `\0`). Le serveur envoie `start`, puis répond à chaque coordonnée par une coordonnée. `q` ferme la session, `erreur` signale un tir invalide et `fin` indique que le serveur ne dispose plus de case libre.
