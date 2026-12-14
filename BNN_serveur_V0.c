/* Serveur BNN V0 : attend un client, puis on joue tour par tour
   (le client tire, le serveur répond avec un tir aléatoire). */

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "jeux/bnn_jeu.h"

#define PORT 5000        /* port d'écoute du serveur */
#define LG_MESSAGE 64    /* taille max d'un message échangé */

/* Envoie un message en ajoutant '\n' à la fin (notre protocole = une ligne par message).
   Retourne 1 si tout est envoyé, 0 en cas d'erreur. */
static int envoyer_ligne(int socket_fd, const char *message)
{
    size_t longueur = strlen(message);
    size_t envoyes = 0;
    char ligne[LG_MESSAGE];

    /* On vérifie que le message + '\n' tient dans le buffer */
    if (longueur + 2 > sizeof(ligne)) {
        return 0;
    }
    memcpy(ligne, message, longueur);
    ligne[longueur++] = '\n';

    /* send peut ne pas tout envoyer d'un coup, donc on boucle jusqu'à la fin */
    while (envoyes < longueur) {
        ssize_t n = send(socket_fd, ligne + envoyes, longueur - envoyes, 0);
        if (n < 0) {
            if (errno == EINTR) continue;  /* interrompu par un signal : on réessaie */
            return 0;
        }
        if (n == 0) return 0;
        envoyes += (size_t)n;
    }
    return 1;
}

/* Lit une ligne caractère par caractère jusqu'au '\n'.
   Utile car TCP peut découper un message en plusieurs morceaux.
   Retourne 0 si le client s'est déconnecté ou en cas d'erreur. */
static int recevoir_ligne(int socket_fd, char *buffer, size_t taille)
{
    size_t lus = 0;
    while (1) {
        char caractere;
        ssize_t n = recv(socket_fd, &caractere, 1, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            return 0;
        }
        if (n == 0) return 0;                   /* connexion fermée par le client */
        if (caractere == '\n') break;           /* fin du message */
        if (caractere == '\r') continue;
        if (caractere == '\0' || lus + 1 >= taille) return 0; /* message invalide ou trop long */
        buffer[lus++] = caractere;
    }
    buffer[lus] = '\0';
    return 1;
}

/* Déroulement d'une partie avec un client connecté */
static void jouer_avec_client(int client_socket)
{
    Grille tirs_serveur;      /* cases déjà jouées par le serveur */
    Case case_client, case_serveur;
    char message[LG_MESSAGE];
    char texte[LG_CASE_TEXTE];

    grille_init(&tirs_serveur);

    /* On prévient le client que la partie commence */
    if (!envoyer_ligne(client_socket, "start")) return;
    puts("Partie commencée.");

    while (1) {
        /* 1) On attend le tir du client */
        if (!recevoir_ligne(client_socket, message, sizeof(message))) {
            puts("Le client a fermé la connexion.");
            return;
        }

        /* "q" ou "Q" = le client veut quitter */
        if (strcmp(message, "q") == 0 || strcmp(message, "Q") == 0) {
            puts("Le client quitte la partie.");
            return;
        }

        /* On convertit le texte reçu (ex : "B4") en case ; si invalide on renvoie "erreur" */
        if (!case_depuis_texte(message, &case_client)) {
            if (!envoyer_ligne(client_socket, "erreur")) return;
            puts("Message invalide reçu du client.");
            continue;
        }

        case_vers_texte(case_client, texte);
        printf("Tir du client : %s\n", texte);

        /* Réinitialisation de la grille du serveur lorsque toutes les cases ont été jouées */
        if (grille_pleine(&tirs_serveur)) {
            grille_init(&tirs_serveur);
        }

        /* 2) Le serveur choisit une case au hasard pas encore jouée */
        if (!case_aleatoire_libre(&tirs_serveur, &case_serveur)) {
            fprintf(stderr, "Erreur lors du choix de la case\n");
            return;
        }
        grille_marquer_tir(&tirs_serveur, case_serveur);  /* pour ne pas rejouer la même case */

        /* 3) On envoie le tir du serveur au client */
        case_vers_texte(case_serveur, texte);
        if (!envoyer_ligne(client_socket, texte)) {
            perror("send");
            return;
        }
        printf("Tir du serveur : %s\n", texte);

    }
}

int main(int argc, char *argv[])
{
    long port = PORT; // 0 demande un port libre au système
    if (argc > 2) { fprintf(stderr, "Usage : %s [PORT]\n", argv[0]); return EXIT_FAILURE; }
    if (argc == 2) {
        char *fin; // Fin de la conversion du port
        errno = 0;
        port = strtol(argv[1], &fin, 10);
        if (errno || fin == argv[1] || *fin || port < 0 || port > 65535) {
            fprintf(stderr, "Port invalide\n"); return EXIT_FAILURE;
        }
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    int server_sock, opt = 1;
    struct sockaddr_in server_addr;

    /* On ignore SIGPIPE pour que le serveur ne plante pas
       si on écrit vers un client déjà déconnecté */
    signal(SIGPIPE, SIG_IGN);
    jeu_init_aleatoire();  /* initialise le générateur aléatoire */

    /* Création de la socket TCP */
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    /* SO_REUSEADDR : permet de relancer le serveur tout de suite sur le même port */
    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt");
        close(server_sock);
        return EXIT_FAILURE;
    }

    /* Adresse du serveur : toutes les interfaces, port PORT */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons((unsigned short)port);               /* conversion en ordre réseau */
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    /* On attache la socket à l'adresse et au port */
    if (bind(server_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        close(server_sock);
        return EXIT_FAILURE;
    }

    /* On passe en mode écoute (5 connexions max en attente) */
    if (listen(server_sock, 5) < 0) {
        perror("listen");
        close(server_sock);
        return EXIT_FAILURE;
    }
    socklen_t taille = sizeof(server_addr); // Taille de l'adresse réellement liée
    if (getsockname(server_sock, (struct sockaddr *)&server_addr, &taille) < 0) {
        perror("getsockname"); close(server_sock); return EXIT_FAILURE;
    }
    printf("Serveur BNN en écoute sur le port %u\n", (unsigned)ntohs(server_addr.sin_port));

    /* Boucle principale : on traite les clients un par un */
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t taille_adresse = sizeof(client_addr);

        /* accept bloque jusqu'à ce qu'un client se connecte */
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

        /* Partie terminée : on ferme la connexion et on attend le suivant */
        close(client_socket);
        puts("Connexion terminée; attente d'un autre client.");
    }

    close(server_sock);
    return EXIT_SUCCESS;
}
