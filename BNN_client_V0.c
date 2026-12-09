#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>


int main (int argc, char *argv[]) {

    int descripteurClient;  // Descripteur de la socket TCP du client
    struct sockaddr_in adresseServeur;  // Structure contenant l'adresse IPv4 et le port du serveur distant

    int e_inet_pton;    // gestion des erreur de inet_pton()
    int port;   // Port du serveur récupéré depuis les arguments du programme
    

    // Vérification du nombre d'arguments
    if (argc != 3) 
    {
        printf("Usage : %s IP PORT\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    

    port = atoi(argv[2]);   // Conversion du port fourni en argument en nombre entier
    
    if (port < 1 || port > 65535)
        {
            fprintf(stderr, "\nPort invalide\n");
            exit(EXIT_FAILURE);

        }
    
    memset(&adresseServeur, 0, sizeof(adresseServeur));     // Initialisation de la structure d'adresse du serveur
    
    adresseServeur.sin_family = AF_INET;    // Définition de la famille d'adresses IPv4

    adresseServeur.sin_port = htons(port);      // Conversion du port vers l'ordre des octets réseau
    
    e_inet_pton = inet_pton(AF_INET, argv[1], &adresseServeur.sin_addr);    // Valeur de retour de inet_pton()


    // gestion des erreurs de l'adresse ip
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
    
    

    

}