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

/* ====================== Fonctions spécifiques V2 ======================
   Le serveur est l'arbitre : il ne connaît pas les flottes des joueurs,
   mais il fait respecter le tour de jeu, refuse les tirs invalides ou
   déjà joués et vérifie les annonces de victoire en comptant les touches. */

#define NB_JOUEURS 2
#define LG_VICTOIRE 6 // "1wins" ou "2wins" suivi de '\0'

typedef enum {
    ARBITRE_ATTENTE_TIR = 0,      // Le joueur courant doit envoyer une case
    ARBITRE_ATTENTE_RESULTAT,     // L'adversaire doit répondre touche ou eau
    ARBITRE_ATTENTE_ANNONCE,      // La flotte du joueur courant est coulée : il doit annoncer la victoire
    ARBITRE_TERMINEE              // Partie finie (victoire ou abandon)
} EtapeArbitre;

typedef struct {
    Grille tirs[NB_JOUEURS];   // Tirs effectués par chaque joueur (indice 0 = joueur 1)
    int touches[NB_JOUEURS];   // Nombre de cases de bateau touchées par chaque joueur
    int tour;                  // Numéro (1 ou 2) du joueur qui doit envoyer le prochain message
    Case tir_en_cours;         // Dernier tir accepté, en attente de son résultat
    EtapeArbitre etape;        // Message attendu par l'arbitre
    int gagnant;               // 0 tant que la partie continue, sinon 1 ou 2
} Arbitre;

// Prépare une nouvelle partie : le joueur 1 tire en premier
void arbitre_init(Arbitre *a);

// Numéro du joueur adverse (1 <-> 2)
int joueur_adverse(int joueur);

// Numéro (1 ou 2) du joueur dont l'arbitre attend le prochain message
int arbitre_joueur_attendu(const Arbitre *a);

// Vérifie le tir texte du joueur dont c'est le tour
// Retourne 1 et remplit c si le tir est accepté, 0 s'il faut répondre "erreur"
int arbitre_tir(Arbitre *a, const char *texte, Case *c);

// Enregistre la réponse "touche" ou "eau" de l'adversaire au tir en cours
// Retourne 1 pour touche, 0 pour eau, -1 si la réponse est invalide
// Après une réponse valide, c'est à l'adversaire du tireur de jouer
int arbitre_resultat(Arbitre *a, const char *texte);

// Vérifie l'annonce "1wins" ou "2wins" du joueur attendu
// Retourne le numéro du gagnant si l'annonce est correcte, 0 sinon
int arbitre_annonce_victoire(Arbitre *a, const char *texte);

// Termine la partie sur un abandon du joueur donné, retourne le gagnant
int arbitre_abandon(Arbitre *a, int joueur);

// Écrit "1wins" ou "2wins" pour le gagnant donné
void message_victoire(int gagnant, char texte[LG_VICTOIRE]);

#endif
