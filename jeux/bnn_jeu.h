#ifndef BNN_JEU_H
#define BNN_JEU_H

#define TAILLE_GRILLE 10 // Nombre de lignes et de colonnes
#define NB_CASES (TAILLE_GRILLE * TAILLE_GRILLE)
#define LG_CASE_TEXTE 4 // Coordonnées au format J10 suivies de '\0'
#define NB_CASES_FLOTTE 17 // Nombre total de cases occupées par les cinq bateaux

// États possibles des cases des deux types de grilles
typedef enum {
    CASE_VIDE = 0,
    CASE_TIREE = 1,
    CASE_BATEAU,
    CASE_TOUCHEE,
    CASE_EAU
} EtatCase;

// Coordonnées internes comprises entre 0 et 9
typedef struct {
    int ligne;
    int colonne;
} Case;

typedef struct {
    EtatCase cases[TAILLE_GRILLE][TAILLE_GRILLE]; // État de chaque case
    int nb_tirs; // Nombre de cases distinctes déjà visées
    int est_flotte; // 1 pour une grille de bateaux, 0 pour une grille de tirs
} Grille;

// Fonctions communes à la V0 et à la V1
void jeu_init_aleatoire(void);
void grille_init(Grille *g);
void grille_afficher(const Grille *g, const char *titre);
int case_depuis_texte(const char *texte, Case *c);
void case_vers_texte(Case c, char texte[LG_CASE_TEXTE]);
int case_valide(Case c);
int case_deja_jouee(const Grille *g, Case c);
int grille_pleine(const Grille *g);
int grille_marquer_tir(Grille *g, Case c);

// Enregistre le résultat d'un tir sortant déjà marqué, sans modifier le compteur
int grille_resultat_tir(Grille *g, Case c, int touche);
int saisir_case(const Grille *g, Case *c);
int case_aleatoire_libre(const Grille *g, Case *c);

// Initialise une grille de bateaux et place les cinq bateaux de tailles 5, 4, 3, 3 et 2
void placer_flotte_aleatoire(Grille *g);

// Applique un tir sur une flotte, retourne 1 si touché et 0 si à l'eau
// Un tir répété conserve son résultat sans modifier le compteur
// Une case invalide ou une grille de tirs retourne 0 sans modification
int appliquer_tir(Grille *g, Case c);

// Retourne 1 uniquement si les 17 cases de bateaux ont été touchées
int grille_flotte_coulee(const Grille *g);

#endif
