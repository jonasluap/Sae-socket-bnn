/*
 * test_jeu.c : programme de test du module de jeu BNN V0, SANS réseau
 *
 * Deux modes :
 *   ./test_jeu        : simule la boucle de jeu V0 dans un seul terminal.
 *                       Vous jouez le client, l'ordinateur joue le serveur.
 *   ./test_jeu auto   : tests automatiques des fonctions du module
 *                       (affiche OK / ECHEC et retourne 0 si tout passe).
 *
 * Le mode interactif montre aussi aux développeurs réseau OÙ appeler
 * chaque fonction du module dans leur client et leur serveur.
 */

#include <stdio.h>
#include <string.h>

#include "bnn_jeu.h"

/* ======================================================================
 * Mode interactif : simulation de la boucle V0 sans réseau
 * ====================================================================== */

static void simulation_v0(void)
{
    Grille tirs_client;  /* grille de tir du joueur 1 (le client) */
    Grille tirs_serveur; /* cases déjà tirées par le joueur 2 (le serveur) */
    Case c;
    char texte[LG_CASE_TEXTE];

    jeu_init_aleatoire();
    grille_init(&tirs_client);
    grille_init(&tirs_serveur);

    /* Dans la vraie V0, le client attend ici le message "start" du serveur. */
    printf("start : la partie commence !\n");
    grille_afficher(&tirs_client, "Grille de tir (joueur 1)");

    while (1) {
        /* ---- Tour du client ---- */
        if (grille_pleine(&tirs_client)) {
            grille_init(&tirs_client);
            grille_afficher(&tirs_client, "Grille de tir (joueur 1)");
        }
        if (!saisir_case(&tirs_client, &c)) {
            printf("Fin de la simulation.\n");
            return;
        }
        grille_marquer_tir(&tirs_client, c);
        case_vers_texte(c, texte);
        /* Réseau : le client enverrait ici `texte` au serveur. */
        grille_afficher(&tirs_client, "Grille de tir (joueur 1)");

        /* ---- Tour du serveur ---- */
        /* Réseau : le serveur recevrait `texte`, le relirait avec
           case_depuis_texte() et l'afficherait. */
        printf("[serveur] case jouée par le client : %s\n", texte);

        if (grille_pleine(&tirs_serveur)) {
            grille_init(&tirs_serveur);
        }
        if (!case_aleatoire_libre(&tirs_serveur, &c)) {
            printf("[serveur] erreur lors du choix de la case\n");
            return;
        }
        grille_marquer_tir(&tirs_serveur, c);
        case_vers_texte(c, texte);
        /* Réseau : le serveur enverrait ici `texte` au client. */

        printf("Le serveur a tiré sur la case %s\n\n", texte);
    }
}

/* ======================================================================
 * Mode automatique : tests unitaires simples
 * ====================================================================== */

static int nb_echecs = 0;

/* Affiche le résultat d'un test et compte les échecs. */
static void verifier(int condition, const char *description)
{
    printf("[%s] %s\n", condition ? " OK  " : "ECHEC", description);
    if (!condition) {
        nb_echecs++;
    }
}

/* Vérifie que `texte` est accepté et donne la case (ligne, colonne). */
static void tester_texte_valide(const char *texte, int ligne, int colonne)
{
    Case c = { -1, -1 };
    char description[80];

    snprintf(description, sizeof(description), "\"%s\" -> ligne %d, colonne %d",
             texte, ligne, colonne);
    verifier(case_depuis_texte(texte, &c) && c.ligne == ligne && c.colonne == colonne,
             description);
}

/* Vérifie que `texte` est refusé. */
static void tester_texte_invalide(const char *texte)
{
    Case c;
    char description[80];

    snprintf(description, sizeof(description), "\"%s\" refusé", texte);
    verifier(!case_depuis_texte(texte, &c), description);
}

static int tests_automatiques(void)
{
    Grille g;
    Case c;
    char texte[LG_CASE_TEXTE];
    int i, l, col, toutes_tirees, doublon;

    printf("== Conversion texte -> case ==\n");
    tester_texte_valide("A1", 0, 0);
    tester_texte_valide("B7", 1, 6);
    tester_texte_valide("b7", 1, 6);
    tester_texte_valide("J10", 9, 9);
    tester_texte_valide("  c3\n", 2, 2);
    tester_texte_invalide("");
    tester_texte_invalide("K3");
    tester_texte_invalide("A0");
    tester_texte_invalide("A11");
    tester_texte_invalide("A100");
    tester_texte_invalide("B");
    tester_texte_invalide("7B");
    tester_texte_invalide("B7x");
    tester_texte_invalide("B 7");

    printf("\n== Conversion case -> texte ==\n");
    c.ligne = 1; c.colonne = 6;
    case_vers_texte(c, texte);
    verifier(strcmp(texte, "B7") == 0, "{1, 6} -> \"B7\"");
    c.ligne = 9; c.colonne = 9;
    case_vers_texte(c, texte);
    verifier(strcmp(texte, "J10") == 0, "{9, 9} -> \"J10\"");

    c.ligne = 10; c.colonne = 0;
    case_vers_texte(c, texte);
    verifier(texte[0] == '\0', "case hors grille -> chaîne vide");

    /* Aller-retour sur toutes les cases : case -> texte -> case. */
    doublon = 0;
    for (l = 0; l < TAILLE_GRILLE; l++) {
        for (col = 0; col < TAILLE_GRILLE; col++) {
            Case lue;
            c.ligne = l; c.colonne = col;
            case_vers_texte(c, texte);
            if (!case_depuis_texte(texte, &lue) || lue.ligne != l || lue.colonne != col) {
                doublon = 1;
            }
        }
    }
    verifier(!doublon, "aller-retour case -> texte -> case sur les 100 cases");

    printf("\n== Grille ==\n");
    grille_init(&g);
    verifier(g.nb_tirs == 0 && !grille_pleine(&g), "grille vide après grille_init");
    c.ligne = 1; c.colonne = 6;
    verifier(grille_marquer_tir(&g, c) == 1, "premier tir sur B7 accepté");
    verifier(case_deja_jouee(&g, c), "B7 marquée comme déjà jouée");
    verifier(grille_marquer_tir(&g, c) == 0, "second tir sur B7 refusé");
    verifier(g.nb_tirs == 1, "compteur de tirs = 1");
    c.ligne = 10; c.colonne = 0;
    verifier(grille_marquer_tir(&g, c) == 0, "tir hors grille refusé");

    printf("\n== Tirage aléatoire (serveur) ==\n");
    jeu_init_aleatoire();
    grille_init(&g);
    doublon = 0;
    for (i = 0; i < NB_CASES; i++) {
        if (!case_aleatoire_libre(&g, &c) || !grille_marquer_tir(&g, c)) {
            doublon = 1; /* case non libre proposée : erreur */
        }
    }
    verifier(!doublon, "100 tirages successifs : toujours une case libre");

    toutes_tirees = 1;
    for (l = 0; l < TAILLE_GRILLE; l++) {
        for (col = 0; col < TAILLE_GRILLE; col++) {
            if (g.cases[l][col] != CASE_TIREE) {
                toutes_tirees = 0;
            }
        }
    }
    verifier(toutes_tirees && grille_pleine(&g), "les 100 cases sont tirées, grille pleine");
    verifier(case_aleatoire_libre(&g, &c) == 0, "grille pleine : plus de tirage possible");

    /* Vérification de la reprise des tirs après réinitialisation */
    grille_init(&g);
    verifier(g.nb_tirs == 0 && !grille_pleine(&g), "grille réinitialisée après un cycle complet");
    toutes_tirees = 1;
    for (l = 0; l < TAILLE_GRILLE; l++) {
        for (col = 0; col < TAILLE_GRILLE; col++) {
            if (g.cases[l][col] != CASE_VIDE) {
                toutes_tirees = 0;
            }
        }
    }
    verifier(toutes_tirees, "toutes les cases redeviennent libres");
    verifier(case_aleatoire_libre(&g, &c) && grille_marquer_tir(&g, c) && g.nb_tirs == 1,
             "nouveau tir possible après réinitialisation");

    printf("\n%s (%d échec(s))\n", nb_echecs == 0 ? "TOUS LES TESTS PASSENT" : "DES TESTS ECHOUENT",
           nb_echecs);
    return nb_echecs == 0 ? 0 : 1;
}

int main(int argc, char *argv[])
{
    if (argc > 1 && strcmp(argv[1], "auto") == 0) {
        return tests_automatiques();
    }
    simulation_v0();
    return 0;
}
