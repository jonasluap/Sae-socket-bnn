/*
 * bnn_jeu.h : module de jeu de la Bataille Navale Net (BNN), version 0
 *
 * Ce fichier est le "contrat" entre la partie jeu et la partie réseau.
 * Il ne contient AUCUN code réseau : le client et le serveur appellent
 * ces fonctions pour gérer la grille, la saisie et le tirage des cases.
 *
 * Rappel V0 (énoncé) :
 *   . seule la grille de TIR est gérée (pas encore de bateaux) ;
 *   . pas de règles, pas de fin de partie ;
 *   . chacun son tour, une case est choisie puis cochée.
 *
 * Format d'une case échangée sur le réseau : une chaîne de texte
 * "lettre + nombre", par exemple "A1", "B7", "J10".
 *   . la lettre (A à J) donne la ligne ;
 *   . le nombre (1 à 10) donne la colonne.
 * La chaîne la plus longue est "J10" : 3 caractères + '\0' = 4 octets.
 */

#ifndef BNN_JEU_H
#define BNN_JEU_H

/* Taille de la grille : 10 x 10 comme dans la règle classique. */
#define TAILLE_GRILLE 10

/* Nombre total de cases de la grille (10 x 10 = 100). */
#define NB_CASES (TAILLE_GRILLE * TAILLE_GRILLE)

/* Taille du tableau de char qui reçoit une case au format texte ("J10" + '\0'). */
#define LG_CASE_TEXTE 4

/* État d'une case de la grille de tir. */
typedef enum {
    CASE_VIDE = 0,  /* case pas encore visée */
    CASE_TIREE = 1  /* case déjà visée par un tir */
} EtatCase;

/*
 * Une case de la grille, repérée par ses indices internes :
 *   ligne   : 0 à 9  (0 = A, 9 = J)
 *   colonne : 0 à 9  (0 = colonne 1, 9 = colonne 10)
 */
typedef struct {
    int ligne;
    int colonne;
} Case;

/*
 * La grille de tir d'un joueur.
 * On utilise une structure (et non un simple tableau) pour pouvoir
 * la passer par adresse, et garder le compteur de tirs avec elle.
 */
typedef struct {
    EtatCase cases[TAILLE_GRILLE][TAILLE_GRILLE];
    int nb_tirs; /* nombre de cases déjà tirées */
} Grille;

/* ---------- Initialisation ---------- */

/* Initialise le générateur aléatoire (à appeler UNE seule fois au début du main). */
void jeu_init_aleatoire(void);

/* Met toutes les cases de la grille à CASE_VIDE et le compteur de tirs à 0. */
void grille_init(Grille *g);

/* ---------- Affichage ---------- */

/* Affiche la grille dans le terminal, précédée du titre donné. */
void grille_afficher(const Grille *g, const char *titre);

/* ---------- Conversions texte <-> case ---------- */

/*
 * Convertit un texte ("B7", "b7", "J10", avec éventuellement des espaces
 * ou un '\n' autour) en Case.
 * Retourne 1 si le texte est une case valide (et remplit *c), 0 sinon.
 * À utiliser pour : la saisie clavier ET le message reçu du réseau.
 */
int case_depuis_texte(const char *texte, Case *c);

/*
 * Convertit une Case en texte ("B7"). Le tableau texte doit faire au
 * moins LG_CASE_TEXTE octets. À utiliser avant d'envoyer une case au réseau.
 */
void case_vers_texte(Case c, char texte[LG_CASE_TEXTE]);

/* ---------- Tests sur la grille ---------- */

/* Retourne 1 si les indices de la case sont dans la grille, 0 sinon. */
int case_valide(Case c);

/* Retourne 1 si la case a déjà été tirée, 0 sinon. */
int case_deja_jouee(const Grille *g, Case c);

/* Retourne 1 si toutes les cases de la grille ont été tirées, 0 sinon. */
int grille_pleine(const Grille *g);

/* ---------- Actions de jeu ---------- */

/*
 * Coche la case c dans la grille (elle passe à CASE_TIREE).
 * Retourne 1 si la case a été cochée, 0 si elle est invalide ou déjà tirée.
 */
int grille_marquer_tir(Grille *g, Case c);

/*
 * CÔTÉ CLIENT : demande une case au joueur au clavier.
 * Redemande tant que la saisie est invalide ou que la case est déjà jouée.
 * Retourne 1 si une case a été saisie (dans *c),
 *          0 si le joueur veut quitter ("q"), si l'entrée est fermée
 *            ou si la grille est pleine.
 * La case n'est PAS cochée : appeler grille_marquer_tir ensuite.
 */
int saisir_case(const Grille *g, Case *c);

/*
 * CÔTÉ SERVEUR : choisit au hasard une case pas encore tirée.
 * Retourne 1 si une case a été choisie (dans *c), 0 si la grille est pleine.
 * La case n'est PAS cochée : appeler grille_marquer_tir ensuite.
 */
int case_aleatoire_libre(const Grille *g, Case *c);

#endif /* BNN_JEU_H */
