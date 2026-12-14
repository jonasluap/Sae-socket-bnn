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

Choisir une case de A1 à J10. Taper `q` pour quitter. La V0 ne gère ni bateaux ni victoire. Les tirs répétés sont refusés au cours d'un même cycle. Quand une grille est pleine, elle est réinitialisée avant le prochain tir, sans fermer la connexion TCP. Ce choix d'implémentation permet de continuer sans condition de victoire ni de défaite.

## Protocole

Chaque message est une ligne terminée par `\n` (sans envoyer `\0`). Le serveur envoie `start`, puis répond à chaque coordonnée par une coordonnée. `q` ferme volontairement la session et `erreur` signale un tir invalide. Aucun message de fin de partie n'est envoyé lorsque les grilles sont pleines.

## Ressources communes

Les consignes, le cours, le TP et les exemples fournis sont dans la [branche main](https://github.com/jonasluap/Sae-socket-bnn/tree/main). Les autres versions restent accessibles dans leurs branches respectives.

## Validation réseau

`make test-v0` exécute les tests du jeu et les tests TCP. `./serveur_v0 0` sélectionne un port libre, le port par défaut reste 5000.

[Organigramme des communications V0](BNN_organigramme_V0.pdf)
