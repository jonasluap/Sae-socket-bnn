#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include "bnn_jeu.h"

#define LG_SAISIE 64 // Taille du tampon de saisie clavier

void jeu_init_aleatoire(void)
{
    unsigned int graine = (unsigned int)time(NULL) ^ (unsigned int)getpid(); // Solution de secours
    FILE *source = fopen("/dev/urandom", "rb"); // Source aléatoire du système sous Linux
    if (source != NULL)
    {
        unsigned int alea; // Graine issue du système
        if (fread(&alea, sizeof(alea), 1, source) == 1)
            graine = alea;
        fclose(source);
    }
    srand(graine);
}

// Initialise une grille de tirs vide
void grille_init(Grille *g)
{
    for (int l = 0; l < TAILLE_GRILLE; l++)
        for (int col = 0; col < TAILLE_GRILLE; col++)
            g->cases[l][col] = CASE_VIDE;
    g->nb_tirs = 0;
    g->est_flotte = 0;
}

// Affiche les deux types de grilles avec les symboles adaptés
void grille_afficher(const Grille *g, const char *titre)
{
    int restantes = 0; // Nombre de cases de bateaux non touchées
    printf("\n  %s\n    ", titre);
    for (int col = 0; col < TAILLE_GRILLE; col++)
        printf("%3d", col + 1);
    printf("\n");
    for (int l = 0; l < TAILLE_GRILLE; l++)
    {
        printf("  %c ", 'A' + l);
        for (int col = 0; col < TAILLE_GRILLE; col++)
        {
            char symbole = '.'; // Symbole de la case affichée
            switch (g->cases[l][col])
            {
                case CASE_BATEAU: symbole = 'B'; restantes++; break;
                case CASE_TIREE: symbole = '?'; break;
                case CASE_TOUCHEE: symbole = 'X'; break;
                case CASE_EAU: symbole = 'o'; break;
                case CASE_VIDE: break;
            }
            printf("%3c", symbole);
        }
        printf("\n");
    }
    if (g->est_flotte)
        printf("  B = bateau, X = touché, o = à l'eau, . = vide\n  Cases de bateau restantes : %d / %d\n\n", restantes, NB_CASES_FLOTTE);
    else
        printf("  X = touché, o = à l\'eau, ? = en attente, . = non visé\n  Tirs effectués : %d / %d\n\n", g->nb_tirs, NB_CASES);
}

// Convertit les coordonnées textuelles en indices de tableau
int case_depuis_texte(const char *texte, Case *c)
{
    const char *p = texte; // Pointeur utilisé pour parcourir la chaîne
    int nombre = 0; // Numéro de colonne lu
    int nb_chiffres = 0; // Nombre de chiffres lus
    if (texte == NULL || c == NULL)
        return 0;
    while (isspace((unsigned char)*p)) p++;
    int lettre = toupper((unsigned char)*p); // Lettre de la ligne
    if (lettre < 'A' || lettre >= 'A' + TAILLE_GRILLE)
        return 0;
    p++;
    while (isdigit((unsigned char)*p))
    {
        if (++nb_chiffres > 2) return 0;
        nombre = nombre * 10 + (*p++ - '0');
    }
    if (nb_chiffres == 0 || nombre < 1 || nombre > TAILLE_GRILLE)
        return 0;
    while (isspace((unsigned char)*p)) p++;
    if (*p != '\0') return 0;
    c->ligne = lettre - 'A';
    c->colonne = nombre - 1;
    return 1;
}

// Convertit les indices internes en coordonnées comme B7 ou J10
void case_vers_texte(Case c, char texte[LG_CASE_TEXTE])
{
    if (!case_valide(c))
    {
        texte[0] = '\0';
        return;
    }
    int numero = c.colonne + 1; // Numéro de colonne visible par le joueur
    texte[0] = (char)('A' + c.ligne);
    if (numero == 10)
    {
        texte[1] = '1';
        texte[2] = '0';
        texte[3] = '\0';
    }
    else
    {
        texte[1] = (char)('0' + numero);
        texte[2] = '\0';
    }
}

int case_valide(Case c)
{
    return c.ligne >= 0 && c.ligne < TAILLE_GRILLE &&
           c.colonne >= 0 && c.colonne < TAILLE_GRILLE;
}

int case_deja_jouee(const Grille *g, Case c)
{
    if (!case_valide(c)) return 0;
    EtatCase etat = g->cases[c.ligne][c.colonne]; // État actuel de la case
    return etat == CASE_TIREE || etat == CASE_TOUCHEE || etat == CASE_EAU;
}

int grille_pleine(const Grille *g)
{
    return g->nb_tirs >= NB_CASES;
}

// Marque un tir sortant sans connaître le résultat sur la flotte adverse
int grille_marquer_tir(Grille *g, Case c)
{
    if (g->est_flotte || !case_valide(c) || case_deja_jouee(g, c)) return 0;
    g->cases[c.ligne][c.colonne] = CASE_TIREE;
    g->nb_tirs++;
    return 1;
}

// Remplace l'état en attente par le résultat reçu de l'adversaire
int grille_resultat_tir(Grille *g, Case c, int touche)
{
    if (g->est_flotte || !case_valide(c) || (touche != 0 && touche != 1))
        return 0;
    EtatCase *etat = &g->cases[c.ligne][c.colonne]; // Adresse de la case tirée
    EtatCase resultat = touche ? CASE_TOUCHEE : CASE_EAU; // Résultat du tir
    if (*etat == resultat) return 1; // Un résultat identique ne change rien
    if (*etat != CASE_TIREE) return 0; // Aucun tir en attente sur cette case
    *etat = resultat;
    return 1;
}

int saisir_case(const Grille *g, Case *c)
{
    char saisie[LG_SAISIE]; // Tampon contenant la saisie du joueur
    if (g->est_flotte || grille_pleine(g)) return 0;
    while (1)
    {
        printf("Votre tir (ex : B7, q pour quitter) : ");
        fflush(stdout);
        if (fgets(saisie, sizeof(saisie), stdin) == NULL) return 0;
        if (strchr(saisie, '\n') == NULL && !feof(stdin))
        {
            int ch; // Caractères restant à consommer
            while ((ch = getchar()) != '\n' && ch != EOF) {}
            puts("Saisie trop longue");
            continue;
        }
        if ((saisie[0] == 'q' || saisie[0] == 'Q') &&
            (saisie[1] == '\n' || saisie[1] == '\0')) return 0;
        if (!case_depuis_texte(saisie, c))
            puts("Case invalide : lettre A à J puis nombre 1 à 10 (ex : B7).");
        else if (case_deja_jouee(g, *c))
            puts("Case déjà jouée, choisissez-en une autre.");
        else return 1;
    }
}

// Sélectionne une case de tir encore libre sans boucler indéfiniment
int case_aleatoire_libre(const Grille *g, Case *c)
{
    int libres = NB_CASES - g->nb_tirs; // Nombre de cases non visées
    if (g->est_flotte || libres <= 0) return 0;
    int rang = rand() % libres; // Rang aléatoire parmi les cases disponibles
    for (int l = 0; l < TAILLE_GRILLE; l++)
        for (int col = 0; col < TAILLE_GRILLE; col++)
            if (g->cases[l][col] == CASE_VIDE && rang-- == 0)
            {
                c->ligne = l;
                c->colonne = col;
                return 1;
            }
    return 0;
}

/* ====================== Fonctions spécifiques V1 ====================== */

typedef struct {
    Case debut; // Coordonnées de la première case du bateau
    int horizontal; // 1 si horizontal, 0 si vertical
} Placement;

// Vérifie chaque case du bateau avant de le placer
static int placement_possible(const Grille *g, Placement p, int taille)
{
    for (int i = 0; i < taille; i++)
    {
        Case c = {p.debut.ligne + (p.horizontal ? 0 : i),
                  p.debut.colonne + (p.horizontal ? i : 0)}; // Case occupée par le bateau
        if (!case_valide(c) || g->cases[c.ligne][c.colonne] != CASE_VIDE)
            return 0;
    }
    return 1;
}

// Place les cinq bateaux sans chevauchement ni dépassement de la grille
void placer_flotte_aleatoire(Grille *g)
{
    const int tailles[] = {5, 4, 3, 3, 2}; // Longueur de chacun des cinq bateaux
    grille_init(g);
    g->est_flotte = 1;
    for (size_t b = 0; b < sizeof(tailles) / sizeof(tailles[0]); b++)
    {
        Placement possibles[2 * NB_CASES]; // Toutes les positions valides pour ce bateau
        int nb_possibles = 0; // Nombre de placements disponibles
        int taille = tailles[b]; // Longueur du bateau courant
        // Recherche des placements horizontaux et verticaux disponibles
        for (int h = 0; h <= 1; h++)
            for (int l = 0; l < TAILLE_GRILLE; l++)
                for (int col = 0; col < TAILLE_GRILLE; col++)
                {
                    Placement p = {{l, col}, h}; // Position et orientation à vérifier
                    if (placement_possible(g, p, taille))
                        possibles[nb_possibles++] = p;
                }
        // Sur une grille 10x10 avec cette flotte, au moins une position reste disponible
        Placement choisi = possibles[rand() % nb_possibles]; // Placement tiré au hasard
        for (int i = 0; i < taille; i++)
        {
            int l = choisi.debut.ligne + (choisi.horizontal ? 0 : i);
            int col = choisi.debut.colonne + (choisi.horizontal ? i : 0);
            g->cases[l][col] = CASE_BATEAU;
        }
    }
}

// Applique un tir entrant sur la grille des bateaux
int appliquer_tir(Grille *g, Case c)
{
    if (!g->est_flotte || !case_valide(c)) return 0;
    EtatCase *etat = &g->cases[c.ligne][c.colonne]; // Adresse de la case visée
    // Les tirs répétés ne modifient pas le compteur ni l'état de la grille
    if (*etat == CASE_TOUCHEE) return 1;
    if (*etat != CASE_BATEAU && *etat != CASE_VIDE) return 0;
    g->nb_tirs++;
    if (*etat == CASE_BATEAU)
    {
        *etat = CASE_TOUCHEE;
        return 1;
    }
    *etat = CASE_EAU;
    return 0;
}

// Vérifie que les 17 cases de bateaux sont toutes touchées
int grille_flotte_coulee(const Grille *g)
{
    if (!g->est_flotte) return 0;
    int touches = 0; // Nombre de cases de bateaux touchées
    for (int l = 0; l < TAILLE_GRILLE; l++)
        for (int col = 0; col < TAILLE_GRILLE; col++)
        {
            if (g->cases[l][col] == CASE_BATEAU) return 0;
            if (g->cases[l][col] == CASE_TOUCHEE) touches++;
        }
    return touches == NB_CASES_FLOTTE;
}
