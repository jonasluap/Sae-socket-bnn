#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <errno.h>
#include "jeux/bnn_jeu.h"

#define LG_MESSAGE 64 // Taille maximale du tampon des messages réseau

// Envoie une ligne complète, même si send ne transmet pas tout en une fois
static int envoyer_ligne(int descripteur, const char *message)
{
    char ligne[LG_MESSAGE]; // Tampon contenant le message et le séparateur réseau
    int longueur = snprintf(ligne, sizeof(ligne), "%s\n", message); // Longueur du message avec le séparateur, sans compter le '\0'
    // Vérification du résultat de la conversion et de la taille du message
    if (longueur < 0 || longueur >= LG_MESSAGE)
        return 0;

    size_t envoyes = 0; // Nombre total d'octets déjà envoyés
    while (envoyes < (size_t)longueur)
    {
        ssize_t n = send(descripteur, ligne + envoyes, (size_t)longueur - envoyes, MSG_NOSIGNAL); // Valeur de retour de send()
        // Relance l'appel si celui-ci a été interrompu par un signal
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return 0;
        // Comptabilisation des octets transmis pour reprendre au bon endroit
        envoyes += (size_t)n;
    }
    return 1;
}

// Lit un message jusqu'au séparateur réseau '\n'
static int recevoir_ligne(int descripteur, char *message, size_t taille)
{
    size_t lus = 0; // Nombre de caractères stockés dans le tampon de réception
    while (1)
    {
        char caractere; // Caractère reçu du serveur
        ssize_t n = recv(descripteur, &caractere, 1, 0); // Valeur de retour de recv()
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return 0;
        // Détection de la fin du message réseau
        if (caractere == '\n')
        {
            message[lus] = '\0'; // Terminaison de la chaîne de caractères reçue
            return 1;
        }
        // Ignore le retour chariot des messages au format Windows
        if (caractere == '\r')
            continue;
        // Refuse un message invalide ou trop long pour le tampon
        if (caractere == '\0' || lus + 1 >= taille)
            return 0;
        message[lus++] = caractere;
    }
}

int main(int argc, char *argv[])
{
    int descripteurClient; // Descripteur de la socket TCP du client
    struct sockaddr_in adresseServeur; // Structure contenant l'adresse IPv4 et le port du serveur distant
    int e_inet_pton; // Valeur de retour de inet_pton()
    int e_connect; // Valeur de retour de connect()
    char *finPort; // Pointeur vers le premier caractère non converti par strtol()
    long port; // Port du serveur récupéré depuis les arguments du programme

    char messageRecu[LG_MESSAGE]; // Tampon de réception des messages du serveur
    char messageEnvoye[LG_CASE_TEXTE]; // Tampon contenant le message à envoyer au serveur

    Grille grille; // Structure représentant l'état des cases de la grille de tirs
    Case caseChoisie; // Coordonnées de la case choisie par le joueur
    Case caseAdverse; // Coordonnées de la case jouée par le serveur
    
    int resultat = EXIT_SUCCESS; // Code de retour du programme

    // Vérification du nombre d'arguments
    if (argc != 3)
    {
        fprintf(stderr, "Usage : %s IP PORT\n", argv[0]);
        return EXIT_FAILURE;
    }

    // Conversion et validation du port
    errno = 0; // Remise à zéro pour détecter une erreur de conversion
    port = strtol(argv[2], &finPort, 10); // Conversion du port fourni en argument en nombre entier
    if (errno != 0 || finPort == argv[2] || *finPort != '\0' || port < 1 || port > 65535)
    {
        fprintf(stderr, "Port invalide\n");
        return EXIT_FAILURE;
    }

    memset(&adresseServeur, 0, sizeof(adresseServeur)); // Initialisation de la structure d'adresse du serveur
    adresseServeur.sin_family = AF_INET; // Définition de la famille d'adresses IPv4
    adresseServeur.sin_port = htons((unsigned short)port); // Conversion du port vers l'ordre des octets réseau
    e_inet_pton = inet_pton(AF_INET, argv[1], &adresseServeur.sin_addr); // Conversion de l'adresse IPv4 textuelle en adresse IPv4 binaire
    // Vérification du résultat de la conversion de l'adresse IPv4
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

    // Établissement de la connexion TCP avec le serveur distant
    e_connect = connect(descripteurClient, (struct sockaddr *)&adresseServeur, sizeof(adresseServeur));
    if (e_connect < 0)
    {
        perror("Erreur de connexion");
        close(descripteurClient);
        return EXIT_FAILURE;
    }
    printf("\nConnexion au serveur réussie !\n");

    // Réception et vérification du message de démarrage envoyé par le serveur
    if (!recevoir_ligne(descripteurClient, messageRecu, sizeof(messageRecu)) || strcmp(messageRecu, "start") != 0)
    {
        fprintf(stderr, "Message de démarrage absent ou invalide\n");
        close(descripteurClient);
        return EXIT_FAILURE;
    }
    printf("\nLa partie va commencer\n");
    // Initialisation de la grille de tirs
    grille_init(&grille);
    grille_afficher(&grille, "Grille de tirs");

    // Boucle de jeu avec le module partagé
    while (1)
    {
        // Réinitialisation de la grille lorsque toutes les cases ont été jouées
        if (grille_pleine(&grille))
        {
            grille_init(&grille);
            grille_afficher(&grille, "Grille de tirs");
        }

        // Saisie du tir du joueur et vérification de la fin de l'entrée utilisateur
        if (!saisir_case(&grille, &caseChoisie))
        {
            // Signale la fin de la session au serveur
            envoyer_ligne(descripteurClient, "q");
            break;
        }

        // Conversion des coordonnées de la case en chaîne de caractères
        case_vers_texte(caseChoisie, messageEnvoye);
        // Envoi du tir au serveur et vérification du résultat
        if (!envoyer_ligne(descripteurClient, messageEnvoye))
        {
            fprintf(stderr, "Erreur d'envoi du tir\n");
            resultat = EXIT_FAILURE;
            break;
        }

        // Mise à jour de la grille de tirs
        grille_marquer_tir(&grille, caseChoisie);
        // Affichage de la grille actualisée
        grille_afficher(&grille, "Grille de tirs");

        // Réception du tir joué par le serveur et vérification du résultat
        if (!recevoir_ligne(descripteurClient, messageRecu, sizeof(messageRecu)))
        {
            fprintf(stderr, "Connexion fermée ou erreur de réception\n");
            resultat = EXIT_FAILURE;
            break;
        }
        // Conversion et validation de la case reçue du serveur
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

    // Fermeture de la socket du client
    close(descripteurClient);
    printf("\nFin de la session\n");
    return resultat;
}
