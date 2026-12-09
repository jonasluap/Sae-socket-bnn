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


// Marque la case choisie par le joueur comme déjà jouée
void cocherCase(int grille[], int numeroCase)
{
    grille[numeroCase - 1] = 1;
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
    ssize_t nbOctetsEnvoyes; // Valeur de retour de send()

    char messageEnvoye[LG_MESSAGE]; // Tampon contenant le message à envoyer au serveur
    int longueurMessage; // Valeur de retour de snprintf(), sans compter le caractère '\0' en cas de conversion réussie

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

    while (1)
    {
        // Saisie du tir du joueur
        caseChoisie = saisirTir();

    
        // Vérification de la fin de l'entrée utilisateur
        if (caseChoisie == 0)
        {
            printf("\nFin de la partie\n");
            break;
        }

        printf("Case choisie : %d\n", caseChoisie);


        // Conversion du numéro de case en chaîne de caractères
        longueurMessage = snprintf(messageEnvoye, sizeof(messageEnvoye), "%d", caseChoisie);

        if (longueurMessage < 0 || longueurMessage >= LG_MESSAGE)
        {
            fprintf(stderr, "Erreur de conversion du tir\n");
            close(descripteurClient);
            return EXIT_FAILURE;
        }


        // Envoi du tir au serveur
        // Envoi du tir au serveur
        nbOctetsEnvoyes = send(descripteurClient, messageEnvoye, longueurMessage + 1, MSG_NOSIGNAL);

        // Vérification du résultat de l'envoi
        if (nbOctetsEnvoyes < 0)
        {
            perror("Erreur d'envoi du tir");
            close(descripteurClient);
            return EXIT_FAILURE;
        }

        // Vérification que le message a été entièrement envoyé
        if (nbOctetsEnvoyes != longueurMessage + 1)
        {
            fprintf(stderr, "Envoi incomplet du tir\n");
            close(descripteurClient);
            return EXIT_FAILURE;
        }

        // Mise à jour de la grille de tirs
        cocherCase(grille, caseChoisie);

        // Affichage de la grille actualisée
        printf("\nGrille de tirs :\n");
        afficherGrille(grille);


    // Réception du tir joué par le serveur
        nbOctetsRecus = recv(descripteurClient, messageRecu, LG_MESSAGE - 1, 0);

        // Vérification des erreurs de réception
        if (nbOctetsRecus < 0)
        {
            perror("Erreur de réception du tir adverse");
            close(descripteurClient);
            return EXIT_FAILURE;
        }

        // Vérification de la déconnexion du serveur
        if (nbOctetsRecus == 0)
        {
            printf("\nLe serveur a fermé la connexion\n");
            break;
        }

        // Terminaison de la chaîne de caractères reçue
        messageRecu[nbOctetsRecus] = '\0';

        // Affichage du tir adverse
        printf("\nCase jouée par le serveur : %s\n", messageRecu);
    }

    close(descripteurClient);
    return EXIT_SUCCESS;
}