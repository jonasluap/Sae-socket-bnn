/* Serveur BNN V3 : deux joueurs et des spectateurs, une partie à la fois */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "jeux/bnn_jeu.h"

#define PORT 5000
#define LG_MESSAGE 64
#define MAX_SPECTATEURS 32 // Nombre maximal de spectateurs simultanés

typedef struct {
    int sockets[MAX_SPECTATEURS]; // -1 pour une place libre
} Spectateurs;

// Envoie une ligne complète terminée par '\n', même en cas d'envoi partiel
static int envoyer_ligne(int socket_fd, const char *message)
{
    char ligne[LG_MESSAGE]; // Tampon contenant le message et son séparateur
    int longueur = snprintf(ligne, sizeof(ligne), "%s\n", message);
    size_t envoyes = 0; // Nombre d'octets déjà transmis
    if (longueur < 0 || longueur >= LG_MESSAGE) return 0;
    while (envoyes < (size_t)longueur)
    {
        ssize_t n = send(socket_fd, ligne + envoyes, (size_t)longueur - envoyes, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        envoyes += (size_t)n;
    }
    return 1;
}

// Initialise les emplacements des spectateurs
static void spectateurs_init(Spectateurs *sp)
{
    for (int i = 0; i < MAX_SPECTATEURS; i++)
        sp->sockets[i] = -1;
}

// Retire un spectateur sans toucher aux sockets des deux joueurs
static void spectateur_fermer(Spectateurs *sp, int i)
{
    if (sp->sockets[i] >= 0)
    {
        close(sp->sockets[i]);
        sp->sockets[i] = -1;
    }
}

// Envoi non bloquant : un spectateur lent ne doit jamais bloquer la partie
static int spectateur_envoyer(int fd, const char *message)
{
    char ligne[LG_MESSAGE]; // Message terminé par un retour à la ligne
    int longueur = snprintf(ligne, sizeof(ligne), "%s\n", message);
    if (longueur < 0 || longueur >= LG_MESSAGE) return 0;
    size_t envoyes = 0;
    while (envoyes < (size_t)longueur)
    {
        ssize_t n = send(fd, ligne + envoyes, (size_t)longueur - envoyes,
                         MSG_DONTWAIT | MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        envoyes += (size_t)n;
    }
    return 1;
}

// Diffuse un événement à tous les spectateurs encore connectés
static void diffuser(Spectateurs *sp, const char *message)
{
    for (int i = 0; i < MAX_SPECTATEURS; i++)
        if (sp->sockets[i] >= 0 && !spectateur_envoyer(sp->sockets[i], message))
            spectateur_fermer(sp, i);
}

// Prépare un message de tir public, avec son résultat définitif
static void message_tir(char message[LG_MESSAGE], int joueur, Case tir, int touche)
{
    char texte[LG_CASE_TEXTE]; // Coordonnées du tir
    case_vers_texte(tir, texte);
    snprintf(message, LG_MESSAGE, "tir %d %s %s", joueur, texte, touche ? "touche" : "eau");
}

// Indique le tireur courant, ou 0 lorsque la victoire doit être annoncée
static void message_tour(char message[LG_MESSAGE], const Arbitre *a)
{
    int joueur = 0;
    if (a->etape == ARBITRE_ATTENTE_TIR) joueur = a->tour;
    else if (a->etape == ARBITRE_ATTENTE_RESULTAT) joueur = joueur_adverse(a->tour);
    snprintf(message, LG_MESSAGE, "tour %d", joueur);
}

// Accueille un spectateur, puis reconstitue ses deux grilles de tirs
static void accueillir_spectateur(int ecoute, Spectateurs *sp, const Arbitre *a)
{
    int fd = accept(ecoute, NULL, NULL); // Socket du nouveau spectateur
    if (fd < 0) return;
    int i = 0;
    while (i < MAX_SPECTATEURS && sp->sockets[i] >= 0) i++;
    if (i == MAX_SPECTATEURS)
    {
        spectateur_envoyer(fd, "complet");
        close(fd);
        return;
    }
    sp->sockets[i] = fd;
    if (!spectateur_envoyer(fd, "start 3"))
    {
        spectateur_fermer(sp, i);
        return;
    }
    char message[LG_MESSAGE]; // Événements de l'état initial
    for (int j = 0; j < NB_JOUEURS; j++)
        for (int l = 0; l < TAILLE_GRILLE; l++)
            for (int c = 0; c < TAILLE_GRILLE; c++)
            {
                EtatCase etat = a->tirs[j].cases[l][c]; // Seuls les résultats confirmés sont publics
                if (etat != CASE_TOUCHEE && etat != CASE_EAU) continue;
                message_tir(message, j + 1, (Case){l, c}, etat == CASE_TOUCHEE);
                if (!spectateur_envoyer(fd, message))
                {
                    spectateur_fermer(sp, i);
                    return;
                }
            }
    // Ce message marque aussi la fin de la reconstitution initiale
    message_tour(message, a);
    if (!spectateur_envoyer(fd, message))
    {
        spectateur_fermer(sp, i);
        return;
    }
    printf("Spectateur connecté (place %d)\n", i + 1);
}

// Lit uniquement le joueur attendu et surveille la déconnexion de l'autre
// En cas d'échec, perdu contient le numéro du joueur déconnecté ou fautif
static int recevoir_ligne(const int sockets[NB_JOUEURS], int joueur,
                          char message[LG_MESSAGE], int *perdu,
                          int ecoute, Spectateurs *sp, const Arbitre *a)
{
    size_t lus = 0; // Nombre de caractères déjà reçus
    int courant = joueur - 1; // Indice du joueur attendu
    int autre = 1 - courant; // Indice de son adversaire
    struct pollfd fds[NB_JOUEURS + 1 + MAX_SPECTATEURS]; // Joueurs, écoute et spectateurs
    fds[NB_JOUEURS] = (struct pollfd){ecoute, POLLIN, 0};
    fds[courant] = (struct pollfd){sockets[courant], POLLIN | POLLRDHUP, 0};
    fds[autre] = (struct pollfd){sockets[autre], POLLRDHUP, 0};
    *perdu = joueur;

    while (1)
    {
        // Reconstruit les entrées pour tenir compte des arrivées et départs
        for (int i = 0; i < MAX_SPECTATEURS; i++)
            fds[NB_JOUEURS + 1 + i] = (struct pollfd){sp->sockets[i], POLLIN | POLLRDHUP, 0};
        int n = poll(fds, NB_JOUEURS + 1 + MAX_SPECTATEURS, -1);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return 0;

        // Un spectateur est passif : q, toute autre donnée ou déconnexion le retire
        for (int i = 0; i < MAX_SPECTATEURS; i++)
            if (fds[NB_JOUEURS + 1 + i].revents != 0)
                spectateur_fermer(sp, i);

        // Les nouvelles connexions sont acceptées pendant toute la partie
        if (fds[NB_JOUEURS].revents & POLLIN)
            accueillir_spectateur(ecoute, sp, a);

        // Priorité aux données du joueur attendu, même s'il vient de fermer sa socket
        if (fds[courant].revents & POLLIN)
        {
            char caractere;
            ssize_t recu = recv(sockets[courant], &caractere, 1, 0);
            if (recu < 0 && errno == EINTR) continue;
            if (recu <= 0) return 0;
            if (caractere == '\n')
            {
                message[lus] = '\0';
                return 1;
            }
            if (caractere == '\r') continue;
            if (caractere == '\0' || lus + 1 >= LG_MESSAGE) return 0;
            message[lus++] = caractere;
        }
        else if (fds[courant].revents & (POLLERR | POLLHUP | POLLRDHUP | POLLNVAL))
            return 0;
        else if (fds[autre].revents & (POLLERR | POLLHUP | POLLRDHUP | POLLNVAL))
        {
            *perdu = autre + 1;
            return 0;
        }
    }
}

// Termine la partie et avertit le joueur restant
static void abandonner(Arbitre *a, const int sockets[NB_JOUEURS], int perdu, Spectateurs *sp)
{
    int restant = arbitre_abandon(a, perdu); // Numéro du joueur restant
    printf("Abandon ou erreur du joueur %d\n", perdu);
    envoyer_ligne(sockets[restant - 1], "abandon");
    diffuser(sp, "abandon");
}

// Boucle de communication : l'arbitre indique quel joueur doit parler
static void jouer_partie(const int sockets[NB_JOUEURS], int ecoute, Spectateurs *sp)
{
    Arbitre arbitre; // État de la partie, grilles de tirs et compteur de touches
    char message[LG_MESSAGE]; // Message reçu du joueur attendu
    char reponse[LG_MESSAGE]; // Message à transmettre à l'adversaire
    char texte[LG_CASE_TEXTE]; // Coordonnées d'un tir au format A1 à J10
    Case tir; // Case validée par l'arbitre
    int perdu; // Joueur déconnecté ou fautif

    arbitre_init(&arbitre);
    for (int j = 1; j <= NB_JOUEURS; j++)
    {
        snprintf(reponse, sizeof(reponse), "start %d", j);
        if (!envoyer_ligne(sockets[j - 1], reponse))
        {
            abandonner(&arbitre, sockets, j, sp);
            return;
        }
    }
    puts("Partie commencée : le joueur 1 tire en premier");

    while (arbitre.etape != ARBITRE_TERMINEE)
    {
        int joueur = arbitre_joueur_attendu(&arbitre); // Numéro du joueur attendu
        int adverse = joueur_adverse(joueur); // Numéro du destinataire
        if (!recevoir_ligne(sockets, joueur, message, &perdu, ecoute, sp, &arbitre))
        {
            abandonner(&arbitre, sockets, perdu, sp);
            return;
        }

        if (strcmp(message, "q") == 0 || strcmp(message, "Q") == 0)
        {
            abandonner(&arbitre, sockets, joueur, sp);
            return;
        }

        switch (arbitre.etape)
        {
            case ARBITRE_ATTENTE_TIR:
                // Vérification des coordonnées et refus des tirs répétés
                if (!arbitre_tir(&arbitre, message, &tir))
                {
                    if (!envoyer_ligne(sockets[joueur - 1], "erreur"))
                    {
                        abandonner(&arbitre, sockets, joueur, sp);
                        return;
                    }
                    break; // Le même joueur doit recommencer
                }
                case_vers_texte(tir, texte);
                printf("Joueur %d tire en %s\n", joueur, texte);
                snprintf(reponse, sizeof(reponse), "continue %s", texte);
                if (!envoyer_ligne(sockets[adverse - 1], reponse))
                {
                    abandonner(&arbitre, sockets, adverse, sp);
                    return;
                }
                break;

            case ARBITRE_ATTENTE_RESULTAT:
            {
                // Le joueur visé transmet le résultat au tireur via l'arbitre
                int touche = arbitre_resultat(&arbitre, message);
                if (touche < 0)
                {
                    abandonner(&arbitre, sockets, joueur, sp);
                    return;
                }
                printf("Joueur %d : %s (%d / %d touches)\n", adverse,
                       touche ? "touché" : "à l'eau",
                       arbitre.touches[adverse - 1], NB_CASES_FLOTTE);
                if (!envoyer_ligne(sockets[adverse - 1], touche ? "touche" : "eau"))
                {
                    abandonner(&arbitre, sockets, adverse, sp);
                    return;
                }
                // Diffuse le tir confirmé et le prochain tour, sans dévoiler les bateaux intacts
                message_tir(reponse, adverse, arbitre.tir_en_cours, touche);
                diffuser(sp, reponse);
                message_tour(reponse, &arbitre);
                diffuser(sp, reponse);
                break; // L'arbitre attend maintenant un tir ou une annonce de victoire
            }

            case ARBITRE_ATTENTE_ANNONCE:
            {
                // Seule l'annonce attendue après la 17e touche est acceptée
                int gagnant = arbitre_annonce_victoire(&arbitre, message);
                if (gagnant == 0)
                {
                    abandonner(&arbitre, sockets, joueur, sp);
                    return;
                }
                message_victoire(gagnant, reponse);
                envoyer_ligne(sockets[gagnant - 1], reponse);
                diffuser(sp, reponse);
                printf("Le joueur %d a gagné (%s)\n", gagnant, reponse);
                return;
            }

            case ARBITRE_TERMINEE:
                return;
        }
    }
}

// Accepte une connexion TCP, en réessayant si un signal interrompt accept
static int accepter(int ecoute)
{
    int client;
    do
    {
        client = accept(ecoute, NULL, NULL);
    } while (client < 0 && errno == EINTR);
    return client;
}

// Attend le second client tout en surveillant le départ du premier
static int attendre_second(int ecoute, int premier)
{
    struct pollfd fds[2] = {{ecoute, POLLIN, 0}, {premier, POLLIN | POLLRDHUP, 0}};
    while (1)
    {
        int n = poll(fds, 2, -1);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return -1;
        // Aucun tir n'est autorisé avant les messages start
        if (fds[1].revents != 0) return -1;
        if (fds[0].revents & POLLIN) return accepter(ecoute);
        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) return -1;
    }
}

int main(int argc, char *argv[])
{
    long port = PORT; // Port par défaut, 0 laisse le système choisir un port libre
    if (argc > 2)
    {
        fprintf(stderr, "Usage : %s [PORT]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 2)
    {
        char *finPort; // Premier caractère non converti
        errno = 0;
        port = strtol(argv[1], &finPort, 10);
        if (errno != 0 || finPort == argv[1] || *finPort != '\0' || port < 0 || port > 65535)
        {
            fprintf(stderr, "Port invalide (0 à 65535)\n");
            return EXIT_FAILURE;
        }
    }

    int ecoute; // Descripteur de la socket d'écoute
    int opt = 1; // Activation de SO_REUSEADDR
    int clients[NB_JOUEURS]; // Sockets de dialogue des joueurs 1 et 2
    struct sockaddr_in adresse; // Adresse IPv4 et port d'écoute

    signal(SIGPIPE, SIG_IGN); // Empêche un arrêt du serveur sur un envoi vers un client parti
    ecoute = socket(AF_INET, SOCK_STREAM, 0);
    if (ecoute < 0)
    {
        perror("socket");
        return EXIT_FAILURE;
    }
    if (setsockopt(ecoute, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
    {
        perror("setsockopt");
        close(ecoute);
        return EXIT_FAILURE;
    }

    memset(&adresse, 0, sizeof(adresse));
    adresse.sin_family = AF_INET;
    adresse.sin_port = htons((unsigned short)port);
    adresse.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(ecoute, (struct sockaddr *)&adresse, sizeof(adresse)) < 0 ||
        listen(ecoute, 5) < 0)
    {
        perror("bind/listen");
        close(ecoute);
        return EXIT_FAILURE;
    }
    // Récupération du port réellement attribué, notamment lorsque port vaut 0
    socklen_t taille_adresse = sizeof(adresse);
    if (getsockname(ecoute, (struct sockaddr *)&adresse, &taille_adresse) < 0)
    {
        perror("getsockname");
        close(ecoute);
        return EXIT_FAILURE;
    }
    printf("Serveur BNN V3 en écoute sur le port %u\n", (unsigned int)ntohs(adresse.sin_port));
    fflush(stdout); // Permet au script de test de lire immédiatement le port

    // Une partie à la fois : retour à accept après chaque victoire ou abandon
    while (1)
    {
        clients[0] = accepter(ecoute);
        if (clients[0] < 0)
        {
            perror("accept");
            continue;
        }
        puts("Joueur 1 connecté");
        if (!envoyer_ligne(clients[0], "attente"))
        {
            close(clients[0]);
            continue;
        }

        clients[1] = attendre_second(ecoute, clients[0]);
        if (clients[1] < 0)
        {
            puts("Attente interrompue, retour à accept");
            close(clients[0]);
            continue;
        }
        puts("Joueur 2 connecté");
        Spectateurs spectateurs; // Liste des observateurs de cette partie
        spectateurs_init(&spectateurs);
        jouer_partie(clients, ecoute, &spectateurs);
        for (int i = 0; i < MAX_SPECTATEURS; i++)
            spectateur_fermer(&spectateurs, i);
        close(clients[0]);
        close(clients[1]);
        puts("Partie terminée, attente de deux nouveaux joueurs");
    }
}
