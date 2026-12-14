# Bataille Navale Net - V1

Bataille navale entre un client et le serveur : placement des flottes, résultats des tirs et conditions de victoire.

## Compiler et tester

```bash
make
make test
```

## Lancer

Terminal serveur : `./serveur_v1`

Terminal client : `./client_v1 127.0.0.1 5000`

Voir [le module de jeu et le protocole V1](jeux/README.md).

## Ressources communes

Les consignes, le cours, le TP et les exemples fournis sont dans la [branche main](https://github.com/jonasluap/Sae-socket-bnn/tree/main). Les autres versions restent accessibles dans leurs branches respectives.

## Validation réseau

`make test-v1` exécute les tests du jeu et les tests TCP. `./serveur_v1 0` sélectionne un port libre. Le serveur valide `2wins` seulement après 17 touches confirmées.

[Organigramme des communications V1](BNN_organigramme_V1.pdf)
