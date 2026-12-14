# Bataille Navale Net (BNN)

SAÉ 3.01 — BUT Informatique. Bataille navale en C, sockets TCP et architecture client-serveur.

## Versions

Chaque version possède sa propre branche autonome, ses sources, son module de jeu, son Makefile et ses tests. Les versions précédentes ne sont pas recopiées dans la suivante.

| Branche | Fonctionnalités |
|---|---|
| [v0](https://github.com/jonasluap/Sae-socket-bnn/tree/v0) | Grille de tirs et communication TCP |
| [v1](https://github.com/jonasluap/Sae-socket-bnn/tree/v1) | Bateaux, résultats des tirs et conditions de victoire |
| [v2](https://github.com/jonasluap/Sae-socket-bnn/tree/v2) | Deux clients joueurs et serveur arbitre |
| [v3](https://github.com/jonasluap/Sae-socket-bnn/tree/v3) | Spectateurs en temps réel |
| [V34 (branche v4)](https://github.com/jonasluap/Sae-socket-bnn/tree/v4) | Plusieurs parties simultanées et spectateurs |

## Ressources communes

- [Consigne](Consigne/) : énoncé de la SAÉ, cours et TP socket
- [Codes de base Unix et MultiOS](Codes%20des%20clients%20et%20serveurs%20de%20base%20pour%20Unix%20et%20MultiOS-20261207/) : exemples fournis
- Licence du projet : [LICENSE](LICENSE)

## Compiler et tester

```bash
git clone https://github.com/jonasluap/Sae-socket-bnn.git
cd Sae-socket-bnn
git switch v3
make
make test-v3
```

Pour changer de version, utiliser `git switch v0`, `v1`, `v2`, `v3` ou `v4` après avoir sauvegardé les modifications locales. Les commandes sont `make test-v0`, `make test-v1`, `make test-v2`, `make test-v3` et `make test-v34` (branche v4). La branche main est réservée à la présentation et aux ressources communes ; elle n'a pas d'exécutable BNN.

## Historique et sauvegarde

Les branches de travail [v0-integration](https://github.com/jonasluap/Sae-socket-bnn/tree/v0-integration) et [v0_jeux](https://github.com/jonasluap/Sae-socket-bnn/tree/v0_jeux) sont conservées.

L'[archive avant rangement](https://github.com/jonasluap/Sae-socket-bnn/tree/archive/avant-rangement-2026-12-13) référence les états complets des sept branches au 13 décembre 2026. Aucun historique n'a été réécrit. Les versions restent indépendantes ; ne pas fusionner automatiquement les fichiers d'une version précédente dans la suivante.

## Livrables et validation globale

Chaque version comporte le client, le serveur, le module de jeu, le Makefile, le PDF des communications et des tests réseau. Le workflow [Validation BNN](https://github.com/jonasluap/Sae-socket-bnn/actions) compile toutes les versions avec les avertissements traités comme des erreurs, lance les tests et produit un dossier de rendu téléchargeable dans ses artifacts après succès. La V34 combine V3 et V4.
