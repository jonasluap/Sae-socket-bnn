#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>


#define PORT 5000 // port défini en dur
#define NB_CASES 9 // plateau supposé composé de 9 cases

int main(void) {
    int port = PORT; // port d'écoute
    int server_sock, client_socket; // socket d'écoute et socket du client
    socklen_t addr_size; // taille de l'adresse
    char buffer[1024]; // buffer de réception
    struct sockaddr_in server_addr;
    struct sockaddr_in client_addr;
    int n;
    int opt = 1;

    srand((unsigned int)time(NULL));

    printf("Démarrage du serveur...\n");

    // Création de la socket du serveur
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }
    printf("Socket créée (%d)\n", server_sock);

    /* Permet de relancer le serveur sans attendre la libération du port.*/ 
    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(server_sock);
        return EXIT_FAILURE;
    }

    /* Préparation de l'adresse du serveur. */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY); // écoute sur toutes les interfaces

    /* Attachement de la socket à l'adresse IP et au port. */
    n = bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr));
    if (n < 0) {
        perror("bind");
        close(server_sock);
        return EXIT_FAILURE;
    }
    printf("Socket attachée au port %d\n", port);

    /* Mise en écoute (5 connexions en attente au maximum). */
    if (listen(server_sock, 5) < 0) {
        perror("listen");
        close(server_sock);
        return EXIT_FAILURE;
    }
    printf("En écoute sur le port %d ...\n", port);

    /* Boucle d'attente et de traitement des clients. */
    while (1) {
        addr_size = sizeof(client_addr);
        client_socket = accept(server_sock, (struct sockaddr *)&client_addr, &addr_size);
        if (client_socket < 0) {
            perror("accept");
            continue; // on retourne attendre un autre client
        }

        printf("Connexion réussie avec %s:%d\n",
               inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));

        /* Le serveur annonce le début de la partie au client. */
        if (send(client_socket, "start", sizeof("start"), 0) < 0) {
            perror("send start");
            close(client_socket);
            continue;
        }

        /* Boucle de jeu : recevoir une case, puis répondre avec une case aléatoire. */
        while (1) {
            ssize_t lus = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
            if (lus <= 0) {
                if (lus < 0)
                    perror("recv");
                else
                    printf("Client déconnecté.\n");
                close(client_socket);
                break; // retour à accept()
            }

            buffer[lus] = '\0';
            printf("Case jouée par le client : %s\n", buffer);

            /* Le diagramme ne précise pas le nombre de cases : NB_CASES vaut 9. */
            int case_serveur = rand() % NB_CASES + 1;
            char reponse[16];
            int longueur = snprintf(reponse, sizeof(reponse), "%d", case_serveur);
            if (longueur < 0 || send(client_socket, reponse, (size_t)longueur + 1, 0) < 0) {
                perror("send case");
                close(client_socket);
                break;
            }
            printf("Case jouée par le serveur : %d\n", case_serveur);
        }
    }

    close(server_sock);
    return EXIT_SUCCESS;
}
