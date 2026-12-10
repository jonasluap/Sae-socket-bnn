/*
 * bnn_jeu.c : implémentation du module de jeu BNN, version 0
 *
 * Toutes les fonctions sont décrites dans bnn_jeu.h.
 * Ce fichier n'utilise que la bibliothèque standard du C :
 * il compile donc sous Linux, macOS et Windows.
 */

#include <stdio.h>   /* printf, fgets */
#include <stdlib.h>  /* rand, srand */
#include <string.h>  /* strlen */
#include <ctype.h>   /* toupper, isdigit, isspace */
#include <time.h>    /* time (graine du hasard) */

#include "bnn_jeu.h"

/* Taille du buffer de saisie clavier (large pour absorber les saisies trop longues). */
#define LG_SAISIE 64

/* ======================================================================
 * Initialisation
 * ====================================================================== */

void jeu_init_aleatoire(void)
{
    /* La graine dépend de l'heure : les tirages changent à chaque lancement. */
    srand((unsigned int)time(NULL));
}

void grille_init(Grille *g)
{
    int l, col;

    for (l = 0; l < TAILLE_GRILLE; l++) {
        for (col = 0; col < TAILLE_GRILLE; col++) {
            g->cases[l][col] = CASE_VIDE;
        }
    }
    g->nb_tirs = 0;
}

/* ======================================================================
 * Affichage
 * ====================================================================== */

void grille_afficher(const Grille *g, const char *titre)
{
    int l, col;

    printf("\n  %s\n", titre);

    /* Ligne d'en-tête avec les numéros de colonnes 1 à 10. */
    printf("    ");
    for (col = 0; col < TAILLE_GRILLE; col++) {
        printf("%3d", col + 1);
    }
    printf("\n");

    /* Une ligne par lettre A à J. */
    for (l = 0; l < TAILLE_GRILLE; l++) {
        printf("  %c ", 'A' + l);
        for (col = 0; col < TAILLE_GRILLE; col++) {
            /* '.' = case vide, 'X' = case déjà tirée (caractères ASCII simples
               pour un affichage correct dans tous les terminaux, Windows compris). */
            printf("%3c", g->cases[l][col] == CASE_TIREE ? 'X' : '.');
        }
        printf("\n");
    }
    printf("  Tirs effectués : %d / %d\n\n", g->nb_tirs, NB_CASES);
}

/* ======================================================================
 * Conversions texte <-> case
 * ====================================================================== */

int case_depuis_texte(const char *texte, Case *c)
{
    const char *p = texte;
    char lettre;
    int nombre = 0;
    int nb_chiffres = 0;

    if (texte == NULL || c == NULL) {
        return 0;
    }

    /* 1. On saute les espaces de début (et un éventuel '\n' resté d'une saisie). */
    while (*p != '\0' && isspace((unsigned char)*p)) {
        p++;
    }

    /* 2. La lettre de ligne : A à J, minuscule acceptée. */
    lettre = (char)toupper((unsigned char)*p);
    if (lettre < 'A' || lettre >= 'A' + TAILLE_GRILLE) {
        return 0;
    }
    p++;

    /* 3. Le numéro de colonne : 1 ou 2 chiffres, collés à la lettre. */
    while (isdigit((unsigned char)*p)) {
        nombre = nombre * 10 + (*p - '0');
        nb_chiffres++;
        if (nb_chiffres > 2) {
            return 0; /* "A100" ou plus : refusé */
        }
        p++;
    }
    if (nb_chiffres == 0 || nombre < 1 || nombre > TAILLE_GRILLE) {
        return 0; /* pas de chiffre, "A0" ou "A11" : refusé */
    }

    /* 4. Il ne doit rester que des espaces (ou rien) après le nombre. */
    while (*p != '\0') {
        if (!isspace((unsigned char)*p)) {
            return 0; /* "B7x" : refusé */
        }
        p++;
    }

    /* 5. Conversion vers les indices internes (qui commencent à 0). */
    c->ligne = lettre - 'A';
    c->colonne = nombre - 1;
    return 1;
}

void case_vers_texte(Case c, char texte[LG_CASE_TEXTE])
{
    int numero = c.colonne + 1; /* colonne 0 -> 1, ..., colonne 9 -> 10 */

    /* Case hors grille : on renvoie une chaîne vide plutôt qu'un texte faux. */
    if (!case_valide(c)) {
        texte[0] = '\0';
        return;
    }

    /* Construction caractère par caractère ; exemple : {1, 6} -> "B7". */
    texte[0] = (char)('A' + c.ligne);
    if (numero < 10) {
        texte[1] = (char)('0' + numero);
        texte[2] = '\0';
    } else {               /* seul cas à 2 chiffres : 10 */
        texte[1] = '1';
        texte[2] = '0';
        texte[3] = '\0';
    }
}

/* ======================================================================
 * Tests sur la grille
 * ====================================================================== */

int case_valide(Case c)
{
    return c.ligne >= 0 && c.ligne < TAILLE_GRILLE
        && c.colonne >= 0 && c.colonne < TAILLE_GRILLE;
}

int case_deja_jouee(const Grille *g, Case c)
{
    /* On vérifie d'abord les indices pour ne jamais lire hors du tableau. */
    return case_valide(c) && g->cases[c.ligne][c.colonne] == CASE_TIREE;
}

int grille_pleine(const Grille *g)
{
    return g->nb_tirs >= NB_CASES;
}

/* ======================================================================
 * Actions de jeu
 * ====================================================================== */

int grille_marquer_tir(Grille *g, Case c)
{
    if (!case_valide(c) || case_deja_jouee(g, c)) {
        return 0;
    }
    g->cases[c.ligne][c.colonne] = CASE_TIREE;
    g->nb_tirs++;
    return 1;
}

int saisir_case(const Grille *g, Case *c)
{
    char saisie[LG_SAISIE];
    size_t lg;

    if (grille_pleine(g)) {
        printf("La grille est pleine : plus aucune case à jouer.\n");
        return 0;
    }

    while (1) {
        printf("Votre tir (ex : B7, q pour quitter) : ");
        fflush(stdout);

        /* fgets plutôt que scanf : lit toute la ligne, sans débordement. */
        if (fgets(saisie, sizeof(saisie), stdin) == NULL) {
            return 0; /* fin de l'entrée (Ctrl-D / Ctrl-Z) : on quitte */
        }

        /* Si la ligne était trop longue, on vide le reste pour ne pas
           le relire au tour suivant. */
        lg = strlen(saisie);
        if (lg > 0 && saisie[lg - 1] != '\n') {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {
                /* on jette les caractères en trop */
            }
        }

        /* "q" ou "Q" : le joueur veut quitter. */
        if (toupper((unsigned char)saisie[0]) == 'Q'
            && (saisie[1] == '\n' || saisie[1] == '\0')) {
            return 0;
        }

        if (!case_depuis_texte(saisie, c)) {
            printf("Case invalide : lettre A à J puis nombre 1 à 10 (ex : B7).\n");
        } else if (case_deja_jouee(g, *c)) {
            printf("Case déjà jouée, choisissez-en une autre.\n");
        } else {
            return 1; /* saisie correcte */
        }
    }
}

int case_aleatoire_libre(const Grille *g, Case *c)
{
    int libres = NB_CASES - g->nb_tirs;
    int rang, l, col;

    if (libres <= 0) {
        return 0; /* grille pleine */
    }

    /* On tire un rang au hasard parmi les cases libres, puis on parcourt
       la grille jusqu'à cette case. Avantages : chaque case libre a la même
       chance d'être choisie, et on ne boucle jamais indéfiniment
       (contrairement à "tirer au hasard jusqu'à tomber sur une case libre"). */
    rang = rand() % libres;

    for (l = 0; l < TAILLE_GRILLE; l++) {
        for (col = 0; col < TAILLE_GRILLE; col++) {
            if (g->cases[l][col] == CASE_VIDE) {
                if (rang == 0) {
                    c->ligne = l;
                    c->colonne = col;
                    return 1;
                }
                rang--;
            }
        }
    }
    return 0; /* jamais atteint si nb_tirs est cohérent avec la grille */
}
