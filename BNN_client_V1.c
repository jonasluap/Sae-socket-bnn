#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <errno.h>
#include "jeux/bnn_jeu.h"

#define LG_MESSAGE 64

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

/* ---------- Grille des bateaux du joueur 1 (V1) ---------- */

#define NB_BATEAUX 5
static const int TAILLES_BATEAUX[NB_BATEAUX] = {5, 4, 3, 3, 2};

typedef struct
{
    int bateau[TAILLE_GRILLE][TAILLE_GRILLE]; // 1 si un bateau occupe la case
    int tir[TAILLE_GRILLE][TAILLE_GRILLE];    // 1 si le serveur a tiré sur la case
    int cases_restantes;                      // cases de bateau pas encore touchées
} Flotte;

// Place les bateaux au hasard, sans chevauchement
static void flotte_placer(Flotte *f)
{
    memset(f, 0, sizeof(*f));
    for (int b = 0; b < NB_BATEAUX; b++)
    {
        int taille = TAILLES_BATEAUX[b];
        int place = 0;
        while (!place)
        {
            int horizontal = rand() % 2;
            int l = rand() % (horizontal ? TAILLE_GRILLE : TAILLE_GRILLE - taille + 1);
            int c = rand() % (horizontal ? TAILLE_GRILLE - taille + 1 : TAILLE_GRILLE);
            int libre = 1;
            for (int i = 0; i < taille && libre; i++)
                if (f->bateau[l + (horizontal ? 0 : i)][c + (horizontal ? i : 0)])
                    libre = 0;
            if (!libre)
                continue;
            for (int i = 0; i < taille; i++)
                f->bateau[l + (horizontal ? 0 : i)][c + (horizontal ? i : 0)] = 1;
            f->cases_restantes += taille;
            place = 1;
        }
    }
}

// Enregistre le tir du serveur ; retourne 1 si un bateau est touché
static int flotte_recevoir_tir(Flotte *f, Case c)
{
    if (!case_valide(c) || f->tir[c.ligne][c.colonne])
        return 0;
    f->tir[c.ligne][c.colonne] = 1;
    if (f->bateau[c.ligne][c.colonne])
    {
        f->cases_restantes--;
        return 1;
    }
    return 0;
}

// Retourne 1 si tous les bateaux sont coulés
static int flotte_coulee(const Flotte *f)
{
    return f->cases_restantes <= 0;
}

// Affiche la grille des bateaux : B = bateau, X = touché, o = à l'eau, . = vide
static void flotte_afficher(const Flotte *f, const char *titre)
{
    printf("\n  %s\n    ", titre);
    for (int c = 0; c < TAILLE_GRILLE; c++)
        printf("%3d", c + 1);
    printf("\n");
    for (int l = 0; l < TAILLE_GRILLE; l++)
    {
        printf("  %c ", 'A' + l);
        for (int c = 0; c < TAILLE_GRILLE; c++)
        {
            char s = '.';
            if (f->bateau[l][c])
                s = f->tir[l][c] ? 'X' : 'B';
            else if (f->tir[l][c])
                s = 'o';
            printf("%3c", s);
        }
        printf("\n");
    }
    printf("  Cases de bateau restantes : %d\n", f->cases_restantes);
}

int main(int argc, char *argv[])
{
    int descripteurClient; // Descripteur de la socket TCP du client
    struct sockaddr_in adresseServeur; // Adresse IPv4 et port du serveur distant
    int e_inet_pton;
    int e_connect;
    char *finPort;
    long port;
    char messageRecu[LG_MESSAGE];
    char messageEnvoye[LG_CASE_TEXTE];
    Grille grille;
    Case caseChoisie;
    Case caseAdverse;
    Flotte flotte;
    int resultat = EXIT_SUCCESS;

    // Vérification des arguments
    if (argc != 3)
    {
        fprintf(stderr, "Usage : %s IP PORT\n", argv[0]);
        return EXIT_FAILURE;
    }

    // Conversion et validation du port
    errno = 0;
    port = strtol(argv[2], &finPort, 10);
    if (errno != 0 || finPort == argv[2] || *finPort != '\0' || port < 1 || port > 65535)
    {
        fprintf(stderr, "Port invalide\n");
        return EXIT_FAILURE;
    }

    memset(&adresseServeur, 0, sizeof(adresseServeur));
    adresseServeur.sin_family = AF_INET;
    adresseServeur.sin_port = htons((unsigned short)port);
    e_inet_pton = inet_pton(AF_INET, argv[1], &adresseServeur.sin_addr);
    if (e_inet_pton == 0)
    {
        fprintf(stderr, "Adresse IP invalide\n");
        return EXIT_FAILURE;
    }
    else if (e_inet_pton < 0)
    {
        perror("inet_pton");
        return EXIT_FAILURE;
    }

    // Création de la socket TCP du client
    descripteurClient = socket(AF_INET, SOCK_STREAM, 0);
    if (descripteurClient < 0)
    {
        perror("Erreur de création de la socket");
        return EXIT_FAILURE;
    }

    // Établissement de la connexion TCP
    e_connect = connect(descripteurClient, (struct sockaddr *)&adresseServeur, sizeof(adresseServeur));
    if (e_connect < 0)
    {
        perror("Erreur de connexion");
        close(descripteurClient);
        return EXIT_FAILURE;
    }
    printf("\nConnexion au serveur réussie !\n");

    // Attente du message de démarrage
    if (!recevoir_ligne(descripteurClient, messageRecu, sizeof(messageRecu)) || strcmp(messageRecu, "start") != 0)
    {
        fprintf(stderr, "Message de démarrage absent ou invalide\n");
        close(descripteurClient);
        return EXIT_FAILURE;
    }
    printf("\nLa partie va commencer\n");
    jeu_init_aleatoire();
    flotte_placer(&flotte);
    grille_init(&grille);
    flotte_afficher(&flotte, "Mes bateaux");
    grille_afficher(&grille, "Grille de tirs");

    // Boucle de jeu avec le module partagé
    while (1)
    {
        if (!saisir_case(&grille, &caseChoisie))
        {
            // Signale la fin de la session au serveur
            envoyer_ligne(descripteurClient, "q");
            break;
        }

        case_vers_texte(caseChoisie, messageEnvoye);
        if (!envoyer_ligne(descripteurClient, messageEnvoye))
        {
            fprintf(stderr, "Erreur d'envoi du tir\n");
            resultat = EXIT_FAILURE;
            break;
        }

        // Marque le tir en attente du résultat transmis par le serveur
        grille_marquer_tir(&grille, caseChoisie);

        // Réception du résultat de notre tir : "touche" ou "eau"
        if (!recevoir_ligne(descripteurClient, messageRecu, sizeof(messageRecu)) ||
            (strcmp(messageRecu, "touche") != 0 && strcmp(messageRecu, "eau") != 0))
        {
            fprintf(stderr, "Résultat du tir absent ou invalide\n");
            resultat = EXIT_FAILURE;
            break;
        }
        int touche = strcmp(messageRecu, "touche") == 0; // 1 si notre tir a touché
        if (!grille_resultat_tir(&grille, caseChoisie, touche))
        {
            fprintf(stderr, "Impossible de mettre à jour le tir\n");
            resultat = EXIT_FAILURE;
            break;
        }
        printf("\nVotre tir en %s : %s\n", messageEnvoye, touche ? "touché !" : "à l'eau.");
        grille_afficher(&grille, "Grille de tirs");

        if (!recevoir_ligne(descripteurClient, messageRecu, sizeof(messageRecu)))
        {
            fprintf(stderr, "Connexion fermée ou erreur de réception\n");
            resultat = EXIT_FAILURE;
            break;
        }
        // "1wins" : le client (joueur 1) a coulé toute la flotte du serveur
        if (strcmp(messageRecu, "1wins") == 0)
        {
            printf("\nVous avez gagné ! (1wins)\n");
            break;
        }

        // "continue" + case jouée par le serveur (ex : "continue B7")
        if (strncmp(messageRecu, "continue", 8) != 0
            || !case_depuis_texte(messageRecu + 8, &caseAdverse))
        {
            fprintf(stderr, "Réponse inattendue du serveur : %s\n", messageRecu);
            resultat = EXIT_FAILURE;
            break;
        }

        // Mise à jour des données du client avec le tir du serveur
        case_vers_texte(caseAdverse, messageEnvoye);
        int toucheAdverse = flotte_recevoir_tir(&flotte, caseAdverse); // Résultat du tir du serveur
        printf("\nLe serveur tire en %s : %s\n", messageEnvoye, toucheAdverse ? "touché !" : "à l'eau.");

        // Transmission du résultat avant le prochain tir ou le message 2wins
        if (!envoyer_ligne(descripteurClient, toucheAdverse ? "touche" : "eau"))
        {
            fprintf(stderr, "Erreur d'envoi du résultat du tir adverse\n");
            resultat = EXIT_FAILURE;
            break;
        }

        flotte_afficher(&flotte, "Mes bateaux");
        grille_afficher(&grille, "Grille de tirs");

        // Vérification de fin de partie : le serveur a-t-il coulé tous nos bateaux ?
        if (flotte_coulee(&flotte))
        {
            if (!envoyer_ligne(descripteurClient, "2wins"))
            {
                fprintf(stderr, "Erreur d'envoi de 2wins\n");
                resultat = EXIT_FAILURE;
            }
            printf("\nLe serveur a gagné ! (2wins)\n");
            break;
        }
        // Sinon la boucle continue : le client rejoue
    }

    close(descripteurClient);
    printf("\nFin de la session\n");
    return resultat;
}
