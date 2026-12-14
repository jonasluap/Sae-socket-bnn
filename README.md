# Bataille Navale Net - V3

Deux joueurs et jusqu'à 32 spectateurs par partie, avec reconstitution des tirs déjà effectués et diffusion en direct.

## Compiler et tester

```bash
make
make test-v3
```

## Lancer

Serveur : `./serveur_v3` (port 5000 par défaut ; `./serveur_v3 0` pour un port libre).

Clients : `./client_v3 127.0.0.1 5000`. Les deux premiers jouent, les suivants observent. Un spectateur quitte avec Ctrl+C.

## Documentation

[Protocole V3](PROTOCOLE_V3.md) · [Module de jeu](jeux/README.md) · [Consignes et ressources communes](https://github.com/jonasluap/Sae-socket-bnn/tree/main).

Les autres versions sont conservées dans leurs branches respectives.

[Organigramme des communications V3](BNN_organigramme_V3.pdf)
