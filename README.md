# Bataille Navale Net - V34

Version combinant V3 (spectateurs) et V4 (parties simultanées). Le serveur utilise un processus fils indépendant par partie.

## Compiler et tester

```bash
make
make test-v34
```

## Démonstration

```bash
./serveur_v34
```

Lancer quatre clients sur `127.0.0.1 5000` pour former deux parties. Puis lancer `./client_v34 127.0.0.1 5001` pour observer la partie 1 ou `./client_v34 127.0.0.1 5002` pour la partie 2. Le port `0` permet au serveur de réserver neuf ports libres automatiquement ; lire les ports affichés.

[Protocole V34](PROTOCOLE_V34.md) · [Module de jeu](jeux/README.md) · [Ressources communes](https://github.com/jonasluap/Sae-socket-bnn/tree/main)

[Organigramme de communication V34 (PDF)](BNN_organigramme_V34.pdf)

Pour jouer depuis un autre ordinateur, utiliser l'adresse IPv4 réelle du serveur (`hostname -I`), et non `127.0.0.1`. Le réseau doit autoriser les échanges entre appareils.
