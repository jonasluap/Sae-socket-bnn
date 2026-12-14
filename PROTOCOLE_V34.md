# Protocole BNN V34

## Connexions et architecture

Le père écoute sur le port des joueurs (5000 par défaut). Il regroupe les joueurs
par deux dans la première place libre (1 à 8), puis crée un processus fils
avec `fork()`. Chaque fils possède son propre arbitre et ses spectateurs.
Le premier joueur reçoit `attente` puis `start 1`, le second `start 2`.
Si les huit parties sont occupées, la nouvelle connexion reçoit `complet`.

Les spectateurs choisissent le port de leur partie : 5001 pour la place 1,
5002 pour la place 2, jusqu'à 5008. Ils ne s'inscrivent pas sur le port joueurs.
Si la place est inactive, le père répond `indisponible` et ferme la connexion.
Dès qu'une partie commence, seul son fils traite cette écoute. Les places
sont récupérées par `waitpid(WNOHANG)` même sans nouvelle connexion.
Ctrl+C ou SIGTERM arrête le père et récupère tous les fils.

Avec `./serveur_v34 0`, les neuf ports sont attribués indépendamment par Linux :
utiliser les valeurs affichées (pas une addition au port joueurs).
Le protocole de jeu reste celui de la [V2](https://github.com/jonasluap/Sae-socket-bnn/blob/v2/PROTOCOLE_V2.md).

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
| `complet` | Capacité de spectateurs atteinte, connexion refusée |
| `indisponible` | Partie inactive, connexion refusée |

Quand un spectateur arrive, il reçoit start 3, puis les résultats déjà confirmés
(`tir ...`, classés par joueur puis par ligne/colonne, pas chronologiquement),
puis un premier `tour ...`. Les événements suivants sont envoyés en direct.
Un tir en attente de réponse n'est pas encore public. Après chaque résultat,
le serveur diffuse le tir confirmé et le tour. Après une victoire ou un abandon,
les spectateurs reçoivent le message final et la connexion est fermée.
Une nouvelle partie peut réutiliser la place avec deux nouveaux joueurs. Les autres parties continuent indépendamment.

## Implémentation du client V34

Le fichier BNN_client_V34.c reprend le [client V2](https://github.com/jonasluap/Sae-socket-bnn/blob/v2/BNN_client_V2.c) et reconnaît le rôle 3 dans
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

Exemple : deux clients jouent, un spectateur se connecte au port de leur partie
après un premier tir et reçoit :
```text
start 3
tir 1 B7 touche
tour 2
tir 2 C4 eau
tour 1
```

## Compilation

`make` compile `client_v34` et `serveur_v34`. Lancer `./serveur_v34`, puis deux clients sur le port 5000 pour jouer dans la partie 1, deux autres sur 5000 pour la partie 2, et des spectateurs sur 5001 ou 5002.

## Limites

8 parties simultanées, 32 spectateurs par partie. Les places sont réutilisées. Un observateur lent est déconnecté. Le serveur ne connaît pas les bateaux intacts et fait confiance aux résultats déclarés par les joueurs comme en V2/V3. Linux est requis pour les API utilisées (`fork`, `poll`, `POLLRDHUP`).

## Tests

`make test-v34` lance les tests unitaires et les scénarios réseau V34 sur des ports libres.
