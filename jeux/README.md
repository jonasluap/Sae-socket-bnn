# Module de jeu BNN, version 0

Ce dossier contient la partie jeu partagée de la V0 (aucun code réseau).
Le client et le serveur appellent ces fonctions dans leur boucle de communication.

| Fichier | Rôle |
|---|---|
| `bnn_jeu.h` | Le contrat : constantes, types `Case` et `Grille`, liste des fonctions |
| `bnn_jeu.c` | L'implémentation commentée |
| `test_jeu.c` | Programme de test sans réseau (simulation V0 et tests automatiques) |
| `Makefile` | Compilation et tests |

## Compiler et tester

```bash
make test
```

```bash
./test_jeu
```

`make test` lance les tests automatiques. `./test_jeu` simule la partie V0 dans un seul terminal : vous jouez le client, l'ordinateur joue le serveur.

## Format d'une case sur le réseau

Une case circule en **texte** : une lettre de ligne (A à J) suivie d'un numéro de colonne (1 à 10).
Exemples : `"A1"`, `"B7"`, `"J10"`. Le plus long fait 3 caractères, donc 4 octets en mémoire avec le `'\0'` (constante `LG_CASE_TEXTE`). Sur le réseau, chaque message se termine par `\n` et le `\0` n'est pas transmis.

Envoyer : `case_vers_texte(c, texte)` puis envoyer `texte`.
Recevoir : recevoir dans un buffer puis `case_depuis_texte(buffer, &c)`, qui retourne 0 si le message n'est pas une case valide.

## Intégration dans le client (joueur 1)

```c
#include "bnn_jeu.h"

Grille tirs;          /* grille de tir du joueur 1 */
Case c;
char texte[LG_CASE_TEXTE];

grille_init(&tirs);
/* ... connexion, attente du message "start" ... */
grille_afficher(&tirs, "Grille de tir");

while (1) {
    if (grille_pleine(&tirs)) {
        grille_init(&tirs);
        grille_afficher(&tirs, "Grille de tir");
    }
    if (!saisir_case(&tirs, &c)) break;      /* "q" ou fin de l'entrée */
    grille_marquer_tir(&tirs, c);
    case_vers_texte(c, texte);
    /* ENVOI de texte au serveur */
    grille_afficher(&tirs, "Grille de tir");

    /* RÉCEPTION de la case du serveur dans buffer */
    if (case_depuis_texte(buffer, &c)) {
        case_vers_texte(c, texte);
        printf("Le serveur a tiré sur la case %s\n", texte);
    }
}
```

## Intégration dans le serveur (joueur 2)

```c
#include "bnn_jeu.h"

jeu_init_aleatoire();     /* une seule fois, au début du main */

/* À chaque nouveau client accepté : */
Grille tirs_serveur;      /* cases déjà tirées par le serveur */
Case c;
char texte[LG_CASE_TEXTE];

grille_init(&tirs_serveur);
/* ... envoi du message "start" ... */

while (1) {
    /* RÉCEPTION de la case du client dans buffer */
    if (case_depuis_texte(buffer, &c)) {
        case_vers_texte(c, texte);
        printf("Case jouée par le client : %s\n", texte);
    }

    if (grille_pleine(&tirs_serveur)) {
        grille_init(&tirs_serveur);
    }
    if (!case_aleatoire_libre(&tirs_serveur, &c)) break;   /* erreur de tirage */
    grille_marquer_tir(&tirs_serveur, c);
    case_vers_texte(c, texte);
    /* ENVOI de texte au client */
}
```

La grille du serveur doit être remise à zéro (`grille_init`) **à chaque nouveau client**, sinon le serveur garde les tirs de la partie précédente. Les deux grilles sont également réinitialisées lorsqu'elles sont pleines afin de poursuivre les échanges sans fermer la connexion.

## Compilation avec le réseau

```bash
gcc -Wall -Wextra ../BNN_serveur_V0.c bnn_jeu.c -o ../serveur_v0
```

```bash
gcc -Wall -Wextra ../BNN_client_V0.c bnn_jeu.c -o ../client_v0
```

Les livrables demandés sont deux fichiers `.c` par version. Si le professeur n'accepte pas de fichier `.h` à part, il faudra copier les fonctions utilisées dans `BNN_client_V0.c` et `BNN_serveur_V0.c` au moment du rendu.
