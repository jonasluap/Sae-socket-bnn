# Protocole BNN V2

En V2, les deux joueurs sont des clients. Le serveur ne joue pas : il est l'arbitre.
Il relaie les messages entre les deux joueurs, les fait jouer à tour de rôle et vérifie les règles.
Les messages de la V1 sont conservés. Seul le message `start` reçoit en plus le numéro du joueur.

## Répartition des rôles

Chaque client place sa propre flotte au hasard et ne l'envoie jamais sur le réseau.
Seul le client sait donc si un tir reçu touche un de ses bateaux : c'est lui qui répond `touche` ou `eau`.

Le serveur :

1. accepte un premier client (joueur 1), puis un second (joueur 2) ;
2. envoie `start 1` au premier et `start 2` au second quand les deux sont connectés ;
3. ne lit que le joueur dont c'est le tour ;
4. refuse un tir invalide ou déjà joué par ce joueur en répondant `erreur` ;
5. relaie chaque tir à l'adversaire sous la forme `continue <case>`, puis relaie le résultat au tireur ;
6. compte les `touche` reçus pour chaque joueur et peut ainsi vérifier une annonce de victoire (17 cases touchées) ;
7. prévient le joueur restant par `abandon` si l'autre quitte ou se déconnecte.

Limite connue : comme le serveur ne connaît pas les flottes, il ne peut pas détecter un client qui ment sur `touche` ou `eau`.

## Messages

Chaque message est une ligne de texte terminée par `\n`. Une case s'écrit lettre puis numéro : `A1` à `J10`.

Serveur vers client :

| Message | Sens |
|---|---|
| `attente` | facultatif : le joueur 1 attend un adversaire |
| `start 1` ou `start 2` | la partie commence, le nombre donne le numéro du joueur |
| `touche` ou `eau` | résultat de ton tir |
| `continue <case>` | l'adversaire a tiré sur `<case>` ; tu réponds, puis c'est ton tour |
| `1wins` ou `2wins` | le joueur 1 ou le joueur 2 a gagné, fin de partie |
| `erreur` | ton tir est refusé (case invalide ou déjà jouée), envoie un autre tir |
| `abandon` | l'adversaire a quitté ou s'est déconnecté, fin de partie |

Client vers serveur :

| Message | Sens |
|---|---|
| `<case>` | mon tir |
| `touche` ou `eau` | résultat du tir adverse sur ma flotte |
| `1wins` ou `2wins` | ma flotte est coulée : j'annonce la victoire de l'adversaire, juste après `touche` |
| `q` | je quitte la partie |

## Déroulement

Le joueur 1 tire en premier. Les deux joueurs suivent ensuite exactement le même cycle,
décalé d'un demi tour : le joueur 2 commence par subir le tir du joueur 1.

```
Joueur 1                  Serveur (arbitre)               Joueur 2
connexion        ──►      accept (joueur 1)
"attente"        ◄──
                          accept (joueur 2)        ◄──    connexion
"start 1"        ◄──                               ──►    "start 2"

B7               ──►      vérifie B7               ──►    "continue B7"
                                                   ◄──    "touche" ou "eau"
"touche"/"eau"   ◄──      relaie (et compte)
                                                   ◄──    C3   (ou "1wins" si flotte coulée)
"continue C3"    ◄──      vérifie C3
"touche"/"eau"   ──►      relaie (et compte)       ──►    "touche"/"eau"
D5               ──►      vérifie D5               ──►    "continue D5"
(ou "2wins" si flotte coulée)
...
```

Fin de partie : quand la flotte d'un joueur est coulée, il envoie `touche` puis le message de victoire
de l'adversaire (`2wins` si c'est le joueur 1 qui est coulé, `1wins` si c'est le joueur 2).
Le serveur relaie ces deux lignes au gagnant, puis ferme les deux connexions.

Abandon : si un joueur envoie `q` ou se déconnecte, le serveur envoie `abandon` à l'autre joueur
puis ferme les deux connexions.

## Compatibilité

Le client V2 traite un `start` sans numéro comme `start 1`. Il peut donc aussi jouer contre le [serveur V1](https://github.com/jonasluap/Sae-socket-bnn/tree/v1), compilé séparément,
qui utilise exactement les mêmes échanges pour le joueur 1.

## Port d'écoute

`./serveur_v2` utilise toujours le port 5000 par défaut. `./serveur_v2 5001` choisit un port explicite et `./serveur_v2 0` demande au système un port libre. Le port réellement attribué est affiché dès le démarrage. Cela permet d'exécuter des tests sans arrêter un serveur déjà en cours.

Les clients utilisent une graine issue de `/dev/urandom` sous Linux (secours : heure et PID) pour éviter les placements identiques dus à une initialisation dans la même seconde.
