# Bataille Navale Net - V2

Deux clients joueurs et serveur arbitre : alternance, validation des tirs et annonces de victoire.

## Compiler et tester

```bash
make
make test
```

## Lancer

Serveur : `./serveur_v2` (port 5000 par défaut ; `./serveur_v2 0` pour un port libre).

Deux terminaux joueurs : `./client_v2 127.0.0.1 5000`.

## Documentation

[Protocole V2](PROTOCOLE_V2.md) · [Module de jeu](jeux/README.md) · [Consignes et ressources communes](https://github.com/jonasluap/Sae-socket-bnn/tree/main).

Les autres versions sont conservées dans leurs branches respectives.

## Validation réseau

`make test-v2` exécute les tests unitaires et les six scénarios TCP, sur un port libre.

[Organigramme des communications V2](Organigramme_BNN_V2.pdf)
