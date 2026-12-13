# Branche historique v0-integration

Cette branche conserve une étape de travail antérieure à la V0 finale. Pour jouer avec la version aboutie, utiliser [v0](https://github.com/jonasluap/Sae-socket-bnn/tree/v0). Les ressources communes se trouvent dans [main](https://github.com/jonasluap/Sae-socket-bnn/tree/main). L'[état original intégral](https://github.com/jonasluap/Sae-socket-bnn/tree/6dac19a9d7c5c71043eefdc7970574baa5eca97c) reste conservé dans l'historique et dans la branche d'archive.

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
