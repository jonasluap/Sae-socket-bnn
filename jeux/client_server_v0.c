#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "bnn_jeu.h"

#define PORT 5000
#define LG_MESSAGE 64

/* Les messages du protocole sont des lignes terminées par '\n'. */
static int envoyer_ligne(int socket_fd, const char *message)
{
    size_t longueur = strlen(message);
    size_t envoyes = 0;
    char ligne[LG_MESSAGE];

    if (longueur + 2 > sizeof(ligne)) {
        return 0;
    }
    memcpy(ligne, message, longueur);
    ligne[longueur++] = '\n';

    while (envoyes < longueur) {
        ssize_t n = send(socket_fd, ligne + envoyes, longueur - envoyes, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return 0;
        }
        if (n == 0) return 0;
        envoyes += (size_t)n;
    }
    return 1;
}

/* Lit une ligne même si TCP la reçoit en plusieurs morceaux. */
static int recevoir_ligne(int socket_fd, char *buffer, size_t taille)
{
    size_t lus = 0;
    while (lus + 1 < taille) {
        char caractere;
        ssize_t n = recv(socket_fd, &caractere, 1, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return 0;
        }
        if (n == 0) return 0;
        if (caractere == '\n') break;
        if (caractere != '\r') buffer[lus++] = caractere;
    }
    buffer[lus] = '\0';
    return 1;
}

static void jouer_avec_client(int client_socket)
{
    Grille tirs_serveur;
    Case case_client, case_serveur;
    char message[LG_MESSAGE];
    char texte[LG_CASE_TEXTE];

    grille_init(&tirs_serveur);
    if (!envoyer_ligne(client_socket, "start")) return;
    puts("Partie commencée.");

    while (1) {
        if (!recevoir_ligne(client_socket, message, sizeof(message))) {
            puts("Le client a fermé la connexion.");
            return;
        }
        if (strcmp(message, "q") == 0 || strcmp(message, "Q") == 0) {
            puts("Le client quitte la partie.");
            return;
        }
        if (!case_depuis_texte(message, &case_client)) {
            if (!envoyer_ligne(client_socket, "erreur")) return;
            puts("Message invalide reçu du client.");
            continue;
        }

        case_vers_texte(case_client, texte);
        printf("Tir du client : %s\n", texte);

        if (!case_aleatoire_libre(&tirs_serveur, &case_serveur)) {
            envoyer_ligne(client_socket, "fin");
            puts("Toutes les cases ont été jouées.");
            return;
        }
        grille_marquer_tir(&tirs_serveur, case_serveur);
        case_vers_texte(case_serveur, texte);
        if (!envoyer_ligne(client_socket, texte)) {
            perror("send");
            return;
        }
        printf("Tir du serveur : %s\n", texte);

        /* Le prochain appel à case_aleatoire_libre détectera la grille pleine
           si le client demande un tour supplémentaire. */
    }
}

int main(void)
{
    int server_sock, opt = 1;
    struct sockaddr_in server_addr;

    signal(SIGPIPE, SIG_IGN);
    jeu_init_aleatoire();

    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }
    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(server_sock);
        return EXIT_FAILURE;
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        close(server_sock);
        return EXIT_FAILURE;
    }
    if (listen(server_sock, 5) < 0) {
        perror("listen");
        close(server_sock);
        return EXIT_FAILURE;
    }
    printf("Serveur BNN en écoute sur le port %d...\n", PORT);

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t taille_adresse = sizeof(client_addr);
        int client_socket = accept(server_sock, (struct sockaddr *)&client_addr,
                                   &taille_adresse);
        if (client_socket < 0) {
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }
        printf("Connexion de %s:%d\n", inet_ntoa(client_addr.sin_addr),
               ntohs(client_addr.sin_port));
        jouer_avec_client(client_socket);
        close(client_socket);
        puts("Connexion terminée; attente d'un autre client.");
    }

    close(server_sock);
    return EXIT_SUCCESS;
}
