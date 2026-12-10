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
    grille_init(&grille);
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

        // Actualisation de la grille après l'envoi du tir
        grille_marquer_tir(&grille, caseChoisie);
        grille_afficher(&grille, "Grille de tirs");

        if (!recevoir_ligne(descripteurClient, messageRecu, sizeof(messageRecu)))
        {
            fprintf(stderr, "Connexion fermée ou erreur de réception\n");
            resultat = EXIT_FAILURE;
            break;
        }
        if (strcmp(messageRecu, "fin") == 0)
            break;
        if (!case_depuis_texte(messageRecu, &caseAdverse))
        {
            fprintf(stderr, "Réponse inattendue du serveur : %s\n", messageRecu);
            resultat = EXIT_FAILURE;
            break;
        }

        // Le tir adverse est affiché sans modifier la grille du joueur
        case_vers_texte(caseAdverse, messageEnvoye);
        printf("\nCase jouée par le serveur : %s\n", messageEnvoye);
    }

    close(descripteurClient);
    printf("\nFin de la session\n");
    return resultat;
}
