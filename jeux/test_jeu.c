#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bnn_jeu.h"

int main(void)
{
    Grille g;
    Case c;
    char texte[LG_CASE_TEXTE];
    grille_init(&g);
    assert(!grille_flotte_coulee(&g));
    assert(case_depuis_texte(" j10\n", &c) && c.ligne == 9 && c.colonne == 9);
    case_vers_texte(c, texte);
    assert(strcmp(texte, "J10") == 0);
    assert(!case_depuis_texte("A11", &c));
    assert(!case_depuis_texte("K1", &c));
    assert(grille_marquer_tir(&g, c));
    assert(!grille_marquer_tir(&g, c));
    assert(grille_resultat_tir(&g, c, 1));
    assert(grille_resultat_tir(&g, c, 1));
    assert(!grille_resultat_tir(&g, c, 0));
    assert(g.cases[c.ligne][c.colonne] == CASE_TOUCHEE && g.nb_tirs == 1);
    assert(!grille_resultat_tir(&g, (Case){0, 0}, 0));
    assert(!grille_resultat_tir(&g, (Case){-1, 0}, 1));
    for (int i = 1; i < NB_CASES; i++)
    {
        assert(case_aleatoire_libre(&g, &c));
        assert(grille_marquer_tir(&g, c));
        assert(grille_resultat_tir(&g, c, 0));
        assert(g.cases[c.ligne][c.colonne] == CASE_EAU && g.nb_tirs == i + 1);
    }
    assert(grille_pleine(&g) && !case_aleatoire_libre(&g, &c));
    puts("OK : fonctions de la grille de tirs");

    // Teste plusieurs flottes et vérifie chaque case avant et après un tir
    for (unsigned int graine = 0; graine < 1000; graine++)
    {
        srand(graine);
        placer_flotte_aleatoire(&g);
        assert(g.est_flotte && g.nb_tirs == 0 && !grille_flotte_coulee(&g));
        assert(!grille_resultat_tir(&g, (Case){0, 0}, 1));
        int bateaux = 0;
        for (int l = 0; l < TAILLE_GRILLE; l++)
            for (int col = 0; col < TAILLE_GRILLE; col++)
            {
                EtatCase etat = g.cases[l][col];
                assert(etat == CASE_VIDE || etat == CASE_BATEAU);
                bateaux += etat == CASE_BATEAU;
            }
        assert(bateaux == NB_CASES_FLOTTE);
        assert(!appliquer_tir(&g, (Case){-1, 0}) && g.nb_tirs == 0);
        int touches = 0;
        for (int l = 0; l < TAILLE_GRILLE; l++)
            for (int col = 0; col < TAILLE_GRILLE; col++)
            {
                c = (Case){l, col};
                int attendu = g.cases[l][col] == CASE_BATEAU;
                int avant = g.nb_tirs;
                assert(appliquer_tir(&g, c) == attendu);
                assert(g.nb_tirs == avant + 1);
                assert(g.cases[l][col] == (attendu ? CASE_TOUCHEE : CASE_EAU));
                assert(case_deja_jouee(&g, c));
                assert(appliquer_tir(&g, c) == attendu && g.nb_tirs == avant + 1);
                touches += attendu;
                assert(grille_flotte_coulee(&g) == (touches == NB_CASES_FLOTTE));
            }
        assert(g.nb_tirs == NB_CASES && grille_flotte_coulee(&g));
    }
    puts("OK : 1000 flottes, 100000 tirs distincts, tirs répétés et victoire");
    puts("TOUS LES TESTS PASSENT (0 échec(s))");
    return 0;
}
