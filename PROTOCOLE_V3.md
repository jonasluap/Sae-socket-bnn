# Protocole BNN V3

## Connexions

Les deux premiers clients jouent, conformément à l'énoncé. Le premier reçoit
`attente` puis `start 1`, le deuxième reçoit `start 2`. Le serveur reste
l'arbitre V2. Les clients supplémentaires deviennent spectateurs de la partie
en cours, sans message d'inscription à envoyer. Le serveur accepte les
spectateurs pendant les tours grâce à `poll()`.

Le protocole des deux joueurs reste identique au [protocole V2](https://github.com/jonasluap/Sae-socket-bnn/blob/v2/PROTOCOLE_V2.md). Un client V2
peut donc servir à tester les rôles joueur 1 et joueur 2.

## Messages dédiés aux spectateurs

Chaque message est une ligne terminée par '\n', comme en V2. Un spectateur
ne reçoit jamais les positions des bateaux intacts et n'envoie aucun tir.

| Message serveur -> spectateur | Sens |
|---|---|
| `start 3` | Le client a le rôle spectateur (3 pour tous les spectateurs) |
| `tir 1 B7 touche` | Le joueur 1 a touché B7 sur la flotte du joueur 2 |
| `tir 2 C4 eau` | Le joueur 2 a manqué C4 sur la flotte du joueur 1 |
| `tour 1` / `tour 2` | Tireur courant ; au premier tour reçu, l'état initial est complet |
| `tour 0` | 17 touches, annonce de victoire attendue |
| `1wins` / `2wins` | Victoire du joueur indiqué |
| `abandon` | Partie interrompue (départ d'un joueur ou erreur de protocole) |
| `complet` | 32 spectateurs déjà connectés, connexion refusée |

Quand un spectateur arrive, il reçoit start 3, puis les résultats déjà confirmés
(`tir ...`, classés par joueur puis par ligne/colonne, pas chronologiquement),
puis un premier `tour ...`. Les événements suivants sont envoyés en direct.
Un tir en attente de réponse n'est pas encore public. Après chaque résultat,
le serveur diffuse le tir confirmé et le tour. Après une victoire ou un abandon,
les spectateurs reçoivent le message final et la connexion est fermée.
Une nouvelle partie débute avec deux nouvelles connexions joueurs.

## Implémentation du client V3

Le fichier BNN_client_V3.c reprend le [client V2](https://github.com/jonasluap/Sae-socket-bnn/blob/v2/BNN_client_V2.c) et reconnaît le rôle 3 dans
attendre_debut(). Le main sépare les rôles avant le placement de flotte :
- Joueurs 1 et 2 : cycle V2 inchangé
- Spectateur 3 : initialiser deux Grille de tirs vides, recevoir les lignes et
  ne jamais appeler saisir_case(), placer_flotte_aleatoire() ou appliquer_tir()
- Pour `tir J CASE RESULTAT`, parser et valider J, CASE et RESULTAT ; utiliser
  grille_marquer_tir(&tirs[J-1], c) puis grille_resultat_tir(&tirs[J-1], c, touche)
  où touche vaut 1 pour touche et 0 pour eau ; afficher les deux grilles
- `tour` : afficher le tireur courant ; `1wins`, `2wins`, `abandon` : afficher
  le bilan et sortir proprement
- Le client spectateur quitte avec Ctrl+C (il ne lit pas le clavier et ne transmet
  aucun message). Le serveur accepte aussi la fermeture ou l'envoi de q par un
  client de test. Un spectateur ne peut pas devenir joueur en cours de partie.

Exemple : les deux premiers clients jouent comme en V2, un troisième se connecte
après un premier tir et reçoit :
```text
start 3
tir 1 B7 touche
tour 2
tir 2 C4 eau
tour 1
```

## Compilation

`make serveur_v3`, puis `./serveur_v3` (port 5000) ou `./serveur_v3 0` (port libre).
`make client_v3` compile le client V3. La cible `make` compile uniquement les deux programmes V3. Lancer `./client_v3 127.0.0.1 5000` au moins trois fois : les deux
premiers clients jouent, les suivants observent.

## Limites

32 spectateurs par partie, une partie à la fois (la V4 traitera le multi-parties).
Les envois aux spectateurs ne bloquent pas le jeu ; un observateur trop lent
est déconnecté. Les grilles publiques ne contiennent que les résultats connus
de l'arbitre, qui fait toujours confiance aux réponses des deux joueurs comme en V2.

## Tests automatiques

`make test-v3` lance les tests unitaires du module partagé et `tests/test_v3.py`,
qui vérifie le serveur V3 avec des clients TCP de simulation. Le test démarre
son propre serveur sur un port libre, sans utiliser le port 5000. Il vérifie
les spectateurs simultanés et tardifs, les départs, les deux victoires, la
reconnexion, les messages invalides et la limite de 32 spectateurs. Trois
scénarios supplémentaires utilisent le véritable client C : victoire de chaque
joueur avec deux spectateurs (dont un retardataire), et abandon observé.
Le script couvre donc huit scénarios réseau et vérifie aussi que le spectateur
ne place aucune flotte et n'affiche aucun menu de tir.
