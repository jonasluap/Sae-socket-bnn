#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <stdbool.h>


#define LG_MESSAGE 256
#define NB_CASES 9
#define NB_COLONNES 3



void initialiserGrille(int grille[]) {   // Initialise toutes les cases de la grille à zéro (cases non jouées)
    memset(grille, 0, NB_CASES * sizeof(int));
}

void afficherGrille(const int grille[])
{
    for (int i = 0; i < NB_CASES; i++)
    {
        // Vérifier l'état de la case
        if (grille[i] == 1)
        {
            printf("X");  // Afficher X
        }
        else
        {
            printf("%d", i + 1);    // Afficher le numéro de la case
        }

        // Vérifier si nous sommes à la fin d'une ligne
        if ((i + 1) % NB_COLONNES == 0)
        {
            printf("\n");   // Passer à la ligne
        }
        else
        {
            printf(" | ");
        }
    }
}


int saisirTir(void) // Retourne le numéro de la case choisie par le joueur
{
    int choixCase; // Numéro de la case saisie
    int res; // Valeur de retour de scanf()
    bool caseInvalide = true; // Indique si la saisie est invalide

    do
    {
        printf("\nChoisissez une case (1-%d) : ", NB_CASES);
        res = scanf("%d", &choixCase);

        if (res == EOF)
        {
            return 0;
        }

        else if (res == 0)
        {
            fprintf(stderr, "Saisie incorrecte\n");

            int caractere;

            // Consomme les caractères restants jusqu'à la fin de la ligne ou de l'entrée
            while ((caractere = getchar()) != '\n' && caractere != EOF)
            {
            }
        }

        else if (choixCase < 1 || choixCase > NB_CASES)
        {
            fprintf(stderr, "Saisissez une case entre 1 et %d\n", NB_CASES);
        }

        else
        {
            caseInvalide = false;
        }

    } while (caseInvalide);

    return choixCase;
}


int main(int argc, char *argv[])
{

    int descripteurClient;             // Descripteur de la socket TCP du client
    struct sockaddr_in adresseServeur; // Structure contenant l'adresse IPv4 et le port du serveur distant
    int port;                          // Port du serveur récupéré depuis les arguments du programme

    int e_inet_pton;       // Valeur de retour de inet_pton()
    int e_connect;         // Valeur de retour de connect()
    ssize_t nbOctetsRecus; // Valeur de retour de recv()

    char messageRecu[LG_MESSAGE]; // Tampon de réception des messages du serveur

    int caseChoisie; // Numéro de la case choisie par le joueur
    int grille[NB_CASES]; // Tableau représentant l'état des cases de la grille de tirs


    // Vérification du nombre d'arguments
    if (argc != 3)
    {
        printf("Usage : %s IP PORT\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    port = atoi(argv[2]); // Conversion du port fourni en argument en nombre entier

    if (port < 1 || port > 65535)
    {
        fprintf(stderr, "\nPort invalide\n");
        exit(EXIT_FAILURE);
    }

    memset(&adresseServeur, 0, sizeof(adresseServeur)); // Initialisation de la structure d'adresse du serveur

    adresseServeur.sin_family = AF_INET; // Définition de la famille d'adresses IPv4

    adresseServeur.sin_port = htons(port); // Conversion du port vers l'ordre des octets réseau

    e_inet_pton = inet_pton(AF_INET, argv[1], &adresseServeur.sin_addr); // Conversion de l'adresse IPv4 textuelle en adresse IPv4 binaire

    // Vérification du résultat de la conversion de l'adresse IPv4
    if (e_inet_pton == 0)
    {
        fprintf(stderr, "\nAdresse IP invalide\n");
        exit(EXIT_FAILURE);
    }

    else if (e_inet_pton < 0)
    {
        perror("Erreur de famille d'adresses");
        exit(EXIT_FAILURE);
    }

    // Création de la socket TCP du client
    descripteurClient = socket(AF_INET, SOCK_STREAM, 0);

    if (descripteurClient < 0)
    {
        perror("Erreur lors de la création de la socket");
        exit(EXIT_FAILURE);
    }

    // Établissement de la connexion TCP avec le serveur distant
    e_connect = connect(descripteurClient, (struct sockaddr *)&adresseServeur, sizeof(adresseServeur));

    if (e_connect < 0)
    {
        perror("erreur de connexion");
        close(descripteurClient);
        exit(EXIT_FAILURE);
    }

    printf("\nConnexion au serveur réussie !\n");

    // Réception du message de démarrage envoyé par le serveur
    nbOctetsRecus = recv(descripteurClient, messageRecu, LG_MESSAGE - 1, 0);
    if (nbOctetsRecus < 0)
    {
        perror("erreur");
        close(descripteurClient);
        exit(EXIT_FAILURE);
    }

    else if (nbOctetsRecus == 0)
    {
        fprintf(stderr, "Le serveur a fermé la connexion\n");
        close(descripteurClient);
        exit(EXIT_FAILURE);
    }

    messageRecu[nbOctetsRecus] = '\0';

    // Vérification du message de démarrage reçu
    if (strcmp(messageRecu, "start") != 0)
    {
        fprintf(stderr, "\nMessage inattendu du serveur\n");
        close(descripteurClient);
        exit(EXIT_FAILURE);
    }

    else
    {
        printf("\nLa partie va commencer\n");
    }

    // Initialisation de la grille de tirs
    initialiserGrille(grille);
    afficherGrille(grille);

    // Saisie du tir du joueur
    caseChoisie = saisirTir();

    // Vérification de la fin de l'entrée utilisateur
    if (caseChoisie == 0)
    {
        printf("\nFin de la partie\n");
        close(descripteurClient);
        return EXIT_SUCCESS;
    }

    printf("Case choisie : %d\n", caseChoisie);

    close(descripteurClient);
    return EXIT_SUCCESS;    
        
    
}