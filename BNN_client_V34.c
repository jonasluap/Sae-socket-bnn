/* Client BNN V34 : plusieurs parties simultanées, avec des joueurs et des spectateurs
   Le port choisi indique ce que l'on veut faire :
     PORT du serveur (5000) : jouer, le serveur forme les paires de joueurs
     PORT + n (5001, 5002...) : observer la partie n
   Le serveur attribue le rôle avec "start 1", "start 2" ou "start 3"
   Les deux joueurs conservent le cycle de la V2
   Un spectateur reçoit les tirs confirmés sans pouvoir jouer
   Protocole détaillé : PROTOCOLE_V34.md */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <errno.h>
#include "jeux/bnn_jeu.h"

#define LG_MESSAGE 64 // Taille maximale d'une ligne échangée
#define ROLE_SPECTATEUR 3 // Numéro attribué à tous les observateurs

// État de la partie renvoyé par chaque étape du jeu
typedef enum {
    EN_COURS,        // La partie continue
    GAGNE,           // J'ai gagné
    PERDU,           // Ma flotte est coulée
    ADVERSAIRE_PARTI, // L'adversaire a quitté ou s'est déconnecté
    QUITTE,          // J'ai quitté la partie
    ERREUR           // Erreur réseau ou message inattendu
} EtatPartie;

// Données du client pendant une partie
typedef struct {
    int socket;   // Socket connectée au serveur arbitre
    int joueur;   // Mon rôle : joueur 1, joueur 2 ou spectateur 3
    Grille flotte; // Mes bateaux et les tirs reçus de l'adversaire
    Grille tirs;   // Mes tirs sur la flotte adverse
} Partie;

// Envoie une ligne complète, même si send ne transmet pas tout en une fois
static int envoyer_ligne(int descripteur, const char *message)
{
    char ligne[LG_MESSAGE];
    int longueur = snprintf(ligne, sizeof(ligne), "%s\n", message);
    if (longueur < 0 || longueur >= LG_MESSAGE)
        return 0;

    size_t envoyes = 0;
    while (envoyes < (size_t)longueur)
    {
        ssize_t n = send(descripteur, ligne + envoyes, (size_t)longueur - envoyes, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return 0;
        envoyes += (size_t)n;
    }
    return 1;
}

// Lit un message jusqu'au séparateur réseau '\n'
// Retourne 0 si la connexion est fermée ou si le message est invalide
static int recevoir_ligne(int descripteur, char *message, size_t taille)
{
    size_t lus = 0;
    while (1)
    {
        char caractere;
        ssize_t n = recv(descripteur, &caractere, 1, 0);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return 0;
        if (caractere == '\n')
        {
            message[lus] = '\0';
            return 1;
        }
        if (caractere == '\r')
            continue;
        if (caractere == '\0' || lus + 1 >= taille)
            return 0;
        message[lus++] = caractere;
    }
}

// Reçoit un message du serveur et traite les cas communs à toutes les étapes :
// connexion fermée (ERREUR) et départ de l'adversaire (ADVERSAIRE_PARTI).
// Retourne EN_COURS si le message est à traiter par l'appelant.
static EtatPartie recevoir_message_jeu(Partie *p, char *message, size_t taille)
{
    if (!recevoir_ligne(p->socket, message, taille))
    {
        fprintf(stderr, "\nConnexion avec le serveur perdue\n");
        return ERREUR;
    }
    if (strcmp(message, "abandon") == 0)
    {
        printf("\nVotre adversaire a quitté la partie.\n");
        return ADVERSAIRE_PARTI;
    }
    return EN_COURS;
}

// Attend le début de la partie et identifie le rôle attribué par le serveur
// Un "start" sans numéro (serveur V1) est traité comme "start 1"
// Retourne 1 si la session peut commencer, 0 sinon
static int attendre_debut(Partie *p)
{
    char message[LG_MESSAGE];
    while (1)
    {
        if (!recevoir_ligne(p->socket, message, sizeof(message)))
        {
            fprintf(stderr, "Connexion fermée avant le début de la partie\n");
            return 0;
        }
        // Le serveur signale au joueur 1 qu'il attend le second joueur
        if (strcmp(message, "attente") == 0)
        {
            printf("En attente d'un adversaire...\n");
            continue;
        }
        if (strcmp(message, "start") == 0 || strcmp(message, "start 1") == 0)
        {
            p->joueur = 1;
            return 1;
        }
        if (strcmp(message, "start 2") == 0)
        {
            p->joueur = 2;
            return 1;
        }
        if (strcmp(message, "start 3") == 0)
        {
            p->joueur = ROLE_SPECTATEUR;
            return 1;
        }
        if (strcmp(message, "indisponible") == 0)
        {
            fprintf(stderr, "Cette partie n'est pas encore active, réessayez plus tard\n");
            return 0;
        }
        if (strcmp(message, "complet") == 0)
        {
            fprintf(stderr, "Connexion refusée : plus de place disponible, réessayez plus tard\n");
            return 0;
        }
        fprintf(stderr, "Message de démarrage invalide : %s\n", message);
        return 0;
    }
}

// Mon tour : saisie d'une case, envoi au serveur, réception du résultat "touche" ou "eau".
// Si le serveur répond "erreur", le tir est refusé et une autre case est demandée.
static EtatPartie jouer_mon_tir(Partie *p)
{
    char message[LG_MESSAGE];
    char texte[LG_CASE_TEXTE];
    Case tir;

    while (1)
    {
        // Saisie d'une case pas encore jouée, ou "q" pour quitter
        if (!saisir_case(&p->tirs, &tir))
        {
            envoyer_ligne(p->socket, "q"); // Prévient le serveur, qui préviendra l'adversaire
            return QUITTE;
        }

        case_vers_texte(tir, texte);
        if (!envoyer_ligne(p->socket, texte))
        {
            fprintf(stderr, "Erreur d'envoi du tir\n");
            return ERREUR;
        }

        EtatPartie etat = recevoir_message_jeu(p, message, sizeof(message));
        if (etat != EN_COURS)
            return etat;

        // Tir refusé par l'arbitre : on redemande une case
        if (strcmp(message, "erreur") == 0)
        {
            printf("Tir %s refusé par le serveur, choisissez une autre case.\n", texte);
            continue;
        }

        if (strcmp(message, "touche") != 0 && strcmp(message, "eau") != 0)
        {
            fprintf(stderr, "Résultat du tir invalide : %s\n", message);
            return ERREUR;
        }

        // Le tir n'est marqué qu'une fois accepté, puis son résultat est enregistré
        int touche = strcmp(message, "touche") == 0; // 1 si mon tir a touché
        grille_marquer_tir(&p->tirs, tir);
        grille_resultat_tir(&p->tirs, tir, touche);
        printf("\nVotre tir en %s : %s\n", texte, touche ? "touché !" : "à l'eau.");
        grille_afficher(&p->tirs, "Mes tirs");
        return EN_COURS;
    }
}

// Tour de l'adversaire : réception de "continue <case>" (ou de ma victoire),
// tir appliqué sur ma flotte, envoi du résultat, puis annonce de défaite si ma flotte est coulée.
static EtatPartie subir_tir_adverse(Partie *p)
{
    char message[LG_MESSAGE];
    char texte[LG_CASE_TEXTE];
    char victoire_moi[LG_MESSAGE];       // "1wins" ou "2wins" : message de ma victoire
    char victoire_adversaire[LG_MESSAGE]; // Message que j'envoie si ma flotte est coulée
    Case tir;

    snprintf(victoire_moi, sizeof(victoire_moi), "%dwins", p->joueur);
    snprintf(victoire_adversaire, sizeof(victoire_adversaire), "%dwins", 3 - p->joueur);

    printf("\nAu tour de l'adversaire...\n");

    EtatPartie etat = recevoir_message_jeu(p, message, sizeof(message));
    if (etat != EN_COURS)
        return etat;

    // Mon dernier tir a coulé la flotte adverse
    if (strcmp(message, victoire_moi) == 0)
        return GAGNE;

    // "continue" suivi de la case visée par l'adversaire (ex : "continue B7")
    if (strncmp(message, "continue ", 9) != 0 || !case_depuis_texte(message + 9, &tir))
    {
        fprintf(stderr, "Message inattendu du serveur : %s\n", message);
        return ERREUR;
    }

    int touche = appliquer_tir(&p->flotte, tir); // 1 si un de mes bateaux est touché
    case_vers_texte(tir, texte);
    printf("\nL'adversaire tire en %s : %s\n", texte, touche ? "touché !" : "à l'eau.");

    if (!envoyer_ligne(p->socket, touche ? "touche" : "eau"))
    {
        fprintf(stderr, "Erreur d'envoi du résultat du tir adverse\n");
        return ERREUR;
    }

    grille_afficher(&p->flotte, "Mes bateaux");
    grille_afficher(&p->tirs, "Mes tirs");

    // Ma flotte est coulée : j'annonce la victoire de l'adversaire
    if (grille_flotte_coulee(&p->flotte))
    {
        if (!envoyer_ligne(p->socket, victoire_adversaire))
        {
            fprintf(stderr, "Erreur d'envoi de %s\n", victoire_adversaire);
            return ERREUR;
        }
        return PERDU;
    }
    return EN_COURS;
}

/* ======================= Mode spectateur V3 ======================= */

// Données publiques reçues par un spectateur
typedef struct {
    Grille tirs[NB_JOUEURS]; // Grille des tirs effectués par chacun des deux joueurs
    int touches[NB_JOUEURS]; // Nombre de tirs réussis de chaque joueur
} Observation;

// Initialise les deux grilles publiques sans placer de bateaux
static void observation_init(Observation *o)
{
    for (int j = 0; j < NB_JOUEURS; j++)
    {
        grille_init(&o->tirs[j]);
        o->touches[j] = 0;
    }
}

// Affiche les tirs des deux joueurs et le nombre de cases de bateaux touchées
static void observation_afficher(const Observation *o)
{
    grille_afficher(&o->tirs[0], "Tirs du joueur 1 (sur joueur 2)");
    grille_afficher(&o->tirs[1], "Tirs du joueur 2 (sur joueur 1)");
    printf("Joueur 1 : %d / %d touches | Joueur 2 : %d / %d touches\n",
           o->touches[0], NB_CASES_FLOTTE, o->touches[1], NB_CASES_FLOTTE);
}

// Traite une ligne publique au format "tir 1 B7 touche" ou "tir 2 C4 eau"
// Retourne 1 si le tir est valide et enregistré, 0 sinon
static int observation_tir(Observation *o, const char *message)
{
    char numero[2]; // Numéro du tireur sous forme de chaîne
    char coord[LG_CASE_TEXTE]; // Coordonnées du tir (A1 à J10)
    char resultat[7]; // Résultat "touche" ou "eau"
    char extra[2]; // Détecte un champ supplémentaire inattendu
    char canonique[LG_MESSAGE]; // Message reconstruit pour vérifier les séparateurs
    Case tir; // Indices internes de la case visée

    // Les tailles maximales de lecture protègent les tampons
    if (sscanf(message, "tir %1s %3s %6s %1s", numero, coord, resultat, extra) != 3)
        return 0;
    if (strcmp(numero, "1") != 0 && strcmp(numero, "2") != 0)
        return 0;
    if (!case_depuis_texte(coord, &tir))
        return 0;
    if (strcmp(resultat, "touche") != 0 && strcmp(resultat, "eau") != 0)
        return 0;

    // Le serveur envoie toujours les coordonnées et les espaces sous forme canonique
    case_vers_texte(tir, coord);
    snprintf(canonique, sizeof(canonique), "tir %s %s %s", numero, coord, resultat);
    if (strcmp(canonique, message) != 0)
        return 0;

    int j = numero[0] - '1'; // Indice de la grille du tireur (0 ou 1)
    int touche = strcmp(resultat, "touche") == 0; // 1 si le tir est réussi
    if (touche && o->touches[j] >= NB_CASES_FLOTTE)
        return 0;
    if (!grille_marquer_tir(&o->tirs[j], tir))
        return 0;
    if (!grille_resultat_tir(&o->tirs[j], tir, touche))
        return 0;
    if (touche)
        o->touches[j]++;

    printf("Joueur %d tire en %s : %s\n", j + 1, coord, touche ? "touché !" : "à l'eau.");
    return 1;
}

// Le spectateur reçoit l'état initial, puis les événements confirmés en direct
// Il ne lit pas le clavier et n'envoie aucun message de jeu au serveur
static int observer_partie(int socket_fd)
{
    Observation observation; // État public de la partie
    char message[LG_MESSAGE]; // Ligne reçue du serveur
    int initial = 1; // Le premier message tour termine l'historique initial

    observation_init(&observation);
    printf("\nVous êtes spectateur (rôle 3).\n");
    printf("Observation uniquement : Ctrl+C pour quitter.\n");
    printf("Récupération des tirs déjà effectués...\n");

    while (recevoir_ligne(socket_fd, message, sizeof(message)))
    {
        if (strncmp(message, "tir ", 4) == 0)
        {
            // Les tirs sont mémorisés avant l'affichage qui suit le message tour
            if (observation_tir(&observation, message))
                continue;
        }
        else if (strcmp(message, "tour 1") == 0 ||
                 strcmp(message, "tour 2") == 0 ||
                 strcmp(message, "tour 0") == 0)
        {
            // Le premier tour marque la fin de la reconstruction des grilles
            if (initial)
            {
                puts("État initial reçu.");
                initial = 0;
            }
            observation_afficher(&observation);
            if (message[5] == '0')
                puts("En attente de l'annonce de victoire...");
            else
                printf("Tour du joueur %c\n", message[5]);
            continue;
        }
        else if (strcmp(message, "1wins") == 0 || strcmp(message, "2wins") == 0)
        {
            printf("\nLe joueur %c a gagné ! (%s)\n", message[0], message);
            observation_afficher(&observation);
            return EXIT_SUCCESS;
        }
        else if (strcmp(message, "abandon") == 0)
        {
            printf("\nPartie interrompue (abandon d'un joueur).\n");
            observation_afficher(&observation);
            return EXIT_SUCCESS;
        }

        // Un message inconnu ou un tir public invalide indique une erreur de protocole
        fprintf(stderr, "Message spectateur invalide : %s\n", message);
        return EXIT_FAILURE;
    }
    fprintf(stderr, "Connexion fermée avant la fin de la partie\n");
    return EXIT_FAILURE;
}

// Connexion TCP au serveur ; retourne la socket ou -1 en cas d'erreur
static int connecter_serveur(const char *ip, const char *texte_port)
{
    struct sockaddr_in adresseServeur; // Adresse IPv4 et port du serveur
    char *finPort;
    long port;

    // Conversion et validation du port
    errno = 0;
    port = strtol(texte_port, &finPort, 10);
    if (errno != 0 || finPort == texte_port || *finPort != '\0' || port < 1 || port > 65535)
    {
        fprintf(stderr, "Port invalide\n");
        return -1;
    }

    memset(&adresseServeur, 0, sizeof(adresseServeur));
    adresseServeur.sin_family = AF_INET;
    adresseServeur.sin_port = htons((unsigned short)port);
    int e_inet_pton = inet_pton(AF_INET, ip, &adresseServeur.sin_addr);
    if (e_inet_pton == 0)
    {
        fprintf(stderr, "Adresse IP invalide\n");
        return -1;
    }
    if (e_inet_pton < 0)
    {
        perror("inet_pton");
        return -1;
    }

    // Création de la socket TCP du client
    int descripteur = socket(AF_INET, SOCK_STREAM, 0);
    if (descripteur < 0)
    {
        perror("Erreur de création de la socket");
        return -1;
    }

    // Établissement de la connexion TCP
    if (connect(descripteur, (struct sockaddr *)&adresseServeur, sizeof(adresseServeur)) < 0)
    {
        perror("Erreur de connexion");
        close(descripteur);
        return -1;
    }
    return descripteur;
}

int main(int argc, char *argv[])
{
    Partie partie; // État de la session lorsque le client joue
    EtatPartie etat = EN_COURS; // État de la partie du joueur

    // Affiche les lignes immédiatement, même lorsque la sortie est redirigée
    setvbuf(stdout, NULL, _IOLBF, 0);

    // Vérification des arguments
    if (argc != 3)
    {
        fprintf(stderr, "Usage : %s IP PORT\n", argv[0]);
        fprintf(stderr, "  Jouer : port du serveur (ex : 5000)\n");
        fprintf(stderr, "  Observer la partie n : port du serveur + n (ex : 5002 pour la partie 2)\n");
        return EXIT_FAILURE;
    }

    partie.socket = connecter_serveur(argv[1], argv[2]);
    if (partie.socket < 0)
        return EXIT_FAILURE;
    printf("\nConnexion au serveur réussie !\n");
    // Un spectateur doit rejoindre une partie déjà active
    printf("En attente du début de la partie...\n");

    // Attente de "start 1", "start 2" ou "start 3"
    if (!attendre_debut(&partie))
    {
        close(partie.socket);
        return EXIT_FAILURE;
    }
    // Le mode spectateur est indépendant de la boucle de jeu et ne place aucune flotte
    if (partie.joueur == ROLE_SPECTATEUR)
    {
        int resultat = observer_partie(partie.socket); // Bilan de la session d'observation
        close(partie.socket);
        printf("\nFin de la session\n");
        return resultat;
    }

    printf("\nLa partie commence : vous êtes le joueur %d (%s).\n", partie.joueur,
           partie.joueur == 1 ? "vous tirez en premier" : "l'adversaire tire en premier");

    // Préparation des grilles : ma flotte placée au hasard et ma grille de tirs vide
    jeu_init_aleatoire();
    placer_flotte_aleatoire(&partie.flotte);
    grille_init(&partie.tirs);
    grille_afficher(&partie.flotte, "Mes bateaux");
    grille_afficher(&partie.tirs, "Mes tirs");

    // Le joueur 2 commence par subir le tir du joueur 1
    if (partie.joueur == 2)
        etat = subir_tir_adverse(&partie);

    // Boucle de jeu : mon tir, puis le tir adverse, jusqu'à la fin de la partie
    while (etat == EN_COURS)
    {
        etat = jouer_mon_tir(&partie);
        if (etat != EN_COURS)
            break;
        etat = subir_tir_adverse(&partie);
    }

    // Affichage du résultat de la partie
    switch (etat)
    {
        case GAGNE: printf("\nVous avez gagné ! (%dwins)\n", partie.joueur); break;
        case PERDU: printf("\nVotre flotte est coulée, l'adversaire a gagné. (%dwins)\n", 3 - partie.joueur); break;
        case ADVERSAIRE_PARTI: printf("\nPartie interrompue.\n"); break;
        case QUITTE: printf("\nVous avez quitté la partie.\n"); break;
        default: break;
    }

    close(partie.socket);
    printf("\nFin de la session\n");
    return (etat == ERREUR) ? EXIT_FAILURE : EXIT_SUCCESS;
}
