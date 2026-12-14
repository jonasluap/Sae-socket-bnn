/* Serveur BNN V34 : plusieurs parties simultanées, chacune avec ses spectateurs comme en V3

   Le processus père accepte les joueurs sur le port principal et les regroupe deux par deux.
   Pour chaque paire, fork() crée un processus fils qui arbitre cette partie seulement :
   un joueur lent ou qui se déconnecte n'a donc aucun effet sur les autres parties.

   Les messages sont ceux de PROTOCOLE_V34.md. Le port de connexion indique le rôle :
     PORT     : jouer (première place libre pour chaque paire)
     PORT + n : observer la partie n (de 1 à MAX_PARTIES) */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "jeux/bnn_jeu.h"

#define PORT 5000
#define LG_MESSAGE 64
#define MAX_PARTIES 8 // Nombre maximal de parties simultanées
#define MAX_SPECTATEURS 32 // Nombre maximal de spectateurs par partie

typedef struct {
    int sockets[MAX_SPECTATEURS]; // -1 pour une place libre
} Spectateurs;

// Une place de partie : elle est libre quand pid vaut 0
typedef struct {
    pid_t pid; // Processus fils qui arbitre la partie
    int ecoute; // Socket d'écoute réservée aux spectateurs de cette partie
} PlacePartie;

// Numéro de la partie gérée par ce processus fils, affiché dans le journal
static int numero_partie = 0;
static volatile sig_atomic_t arret = 0; // Demande d'arrêt du processus père

// Le gestionnaire de signal ne fait que modifier un indicateur
static void demander_arret(int sig)
{
    (void)sig;
    arret = 1;
}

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
    printf("[Partie %d] Spectateur connecté (place %d)\n", numero_partie, i + 1);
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
    printf("[Partie %d] Abandon ou erreur du joueur %d\n", numero_partie, perdu);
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
    printf("[Partie %d] Partie commencée : le joueur 1 tire en premier\n", numero_partie);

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
                printf("[Partie %d] Joueur %d tire en %s\n", numero_partie, joueur, texte);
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
                printf("[Partie %d] Joueur %d : %s (%d / %d touches)\n", numero_partie, adverse,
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
                printf("[Partie %d] Le joueur %d a gagné (%s)\n", numero_partie, gagnant, reponse);
                return;
            }

            case ARBITRE_TERMINEE:
                return;
        }
    }
}

// Crée une socket d'écoute TCP et indique dans port_obtenu le port réellement attribué
// Retourne la socket, ou -1 en cas d'erreur
static int creer_ecoute(long port, unsigned int *port_obtenu)
{
    int opt = 1; // Activation de SO_REUSEADDR
    struct sockaddr_in adresse; // Adresse IPv4 et port d'écoute
    socklen_t taille = sizeof(adresse);
    int ecoute = socket(AF_INET, SOCK_STREAM, 0);
    if (ecoute < 0)
    {
        perror("socket");
        return -1;
    }
    memset(&adresse, 0, sizeof(adresse));
    adresse.sin_family = AF_INET;
    adresse.sin_port = htons((unsigned short)port);
    adresse.sin_addr.s_addr = htonl(INADDR_ANY);
    if (setsockopt(ecoute, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0 ||
        bind(ecoute, (struct sockaddr *)&adresse, sizeof(adresse)) < 0 ||
        listen(ecoute, SOMAXCONN) < 0 ||
        getsockname(ecoute, (struct sockaddr *)&adresse, &taille) < 0)
    {
        fprintf(stderr, "Port %ld : %s\n", port, strerror(errno));
        close(ecoute);
        return -1;
    }
    *port_obtenu = ntohs(adresse.sin_port);
    return ecoute;
}

// Libère les places des parties dont le processus fils est terminé
static void liberer_places(PlacePartie places[MAX_PARTIES])
{
    pid_t pid; // Fils terminé, récupéré sans bloquer le serveur
    while ((pid = waitpid(-1, NULL, WNOHANG)) > 0)
        for (int i = 0; i < MAX_PARTIES; i++)
            if (places[i].pid == pid)
                places[i].pid = 0;
}

// Retourne l'indice de la première place libre, ou -1 si toutes les parties sont en cours
static int chercher_place(PlacePartie places[MAX_PARTIES])
{
    liberer_places(places);
    for (int i = 0; i < MAX_PARTIES; i++)
        if (places[i].pid == 0) return i;
    return -1;
}

// Code du processus fils : arbitre une seule partie, puis se termine
static void processus_partie(const int clients[NB_JOUEURS], int ecoute_joueurs,
                             const PlacePartie places[MAX_PARTIES], int place)
{
    Spectateurs spectateurs; // Observateurs de cette partie uniquement

    // Les fils doivent pouvoir être arrêtés par le père sans reprendre sa boucle
    signal(SIGINT, SIG_DFL);
    signal(SIGTERM, SIG_DFL);
    if (arret) _exit(EXIT_SUCCESS);

    // Le fils ne garde que ses deux joueurs et l'écoute de ses propres spectateurs
    close(ecoute_joueurs);
    for (int i = 0; i < MAX_PARTIES; i++)
        if (i != place) close(places[i].ecoute);

    numero_partie = place + 1;
    spectateurs_init(&spectateurs);
    jouer_partie(clients, places[place].ecoute, &spectateurs);
    for (int i = 0; i < MAX_SPECTATEURS; i++)
        spectateur_fermer(&spectateurs, i);
    close(clients[0]);
    close(clients[1]);
    printf("[Partie %d] Partie terminée, place libérée\n", numero_partie);
    exit(EXIT_SUCCESS);
}

int main(int argc, char *argv[])
{
    long port = PORT; // Port des joueurs, 0 laisse le système choisir des ports libres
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
        // Les MAX_PARTIES ports suivants sont réservés aux spectateurs
        if (errno != 0 || finPort == argv[1] || *finPort != '\0' ||
            port < 0 || port > 65535 - MAX_PARTIES)
        {
            fprintf(stderr, "Port invalide (0 à %d)\n", 65535 - MAX_PARTIES);
            return EXIT_FAILURE;
        }
    }

    PlacePartie places[MAX_PARTIES]; // Parties en cours et écoutes des spectateurs
    int clients[NB_JOUEURS] = {-1, -1}; // Joueur en attente puis paire prête
    unsigned int port_obtenu; // Port réellement attribué

    // Journal écrit ligne par ligne : évite qu'un fils hérite d'un tampon non vidé
    setvbuf(stdout, NULL, _IOLBF, 0);
    signal(SIGPIPE, SIG_IGN); // Empêche un arrêt du serveur sur un envoi vers un client parti
    struct sigaction action; // Interruption propre du serveur par Ctrl+C ou SIGTERM
    memset(&action, 0, sizeof(action));
    action.sa_handler = demander_arret;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) < 0 || sigaction(SIGTERM, &action, NULL) < 0)
    {
        perror("sigaction");
        return EXIT_FAILURE;
    }

    int ecoute = creer_ecoute(port, &port_obtenu); // Socket d'écoute des joueurs
    if (ecoute < 0) return EXIT_FAILURE;
    if (fcntl(ecoute, F_SETFL, O_NONBLOCK) < 0)
    {
        perror("fcntl");
        close(ecoute);
        return EXIT_FAILURE;
    }
    printf("Serveur BNN V34 en écoute sur le port %u (joueurs)\n", port_obtenu);
    for (int i = 0; i < MAX_PARTIES; i++)
    {
        places[i].pid = 0;
        places[i].ecoute = creer_ecoute(port == 0 ? 0 : port + i + 1, &port_obtenu);
        // Non bloquant : un spectateur reparti avant accept() ne doit pas figer la partie
        if (places[i].ecoute < 0 || fcntl(places[i].ecoute, F_SETFL, O_NONBLOCK) < 0)
            return EXIT_FAILURE;
        printf("Spectateurs de la partie %d : port %u\n", i + 1, port_obtenu);
    }

    // Le père surveille les joueurs, les places libres et les fins de processus
    // Le délai de poll permet de récupérer les fils même sans nouvelle connexion
    int statut = EXIT_SUCCESS; // Code de sortie du serveur
    while (!arret)
    {
        liberer_places(places);
        struct pollfd fds[2 + MAX_PARTIES]; // Écoute joueurs, joueur en attente, places libres
        fds[0] = (struct pollfd){ecoute, POLLIN, 0};
        fds[1] = (struct pollfd){clients[0], POLLIN | POLLRDHUP, 0};
        for (int i = 0; i < MAX_PARTIES; i++)
            fds[2 + i] = (struct pollfd){places[i].pid == 0 ? places[i].ecoute : -1, POLLIN, 0};

        int n = poll(fds, 2 + MAX_PARTIES, 100); // Réveil périodique pour waitpid
        if (n < 0 && errno == EINTR) continue;
        if (n < 0)
        {
            perror("poll");
            statut = EXIT_FAILURE;
            break;
        }
        if (arret) break;

        // Un spectateur d'une place inactive reçoit une réponse immédiate
        // Une écoute active est exclusivement traitée par son processus fils
        for (int i = 0; i < MAX_PARTIES; i++)
            if (fds[2 + i].revents & POLLIN)
            {
                int fd = accept(places[i].ecoute, NULL, NULL); // Client hors partie
                if (fd >= 0)
                {
                    spectateur_envoyer(fd, "indisponible");
                    close(fd);
                }
            }

        // Un joueur parti avant start ne doit pas bloquer la formation des paires
        if (clients[0] >= 0 && fds[1].revents != 0)
        {
            close(clients[0]);
            clients[0] = -1;
        }

        if (!(fds[0].revents & POLLIN)) continue;
        int nouveau = accept(ecoute, NULL, NULL); // Nouvelle connexion joueur
        if (nouveau < 0)
        {
            if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
                perror("accept");
            continue;
        }

        int place = chercher_place(places); // Récupère aussi les fils terminés depuis poll
        if (place < 0)
        {
            envoyer_ligne(nouveau, "complet");
            close(nouveau);
            continue;
        }

        if (clients[0] < 0)
        {
            clients[0] = nouveau;
            printf("Joueur en attente d'un adversaire\n");
            if (!envoyer_ligne(clients[0], "attente"))
            {
                close(clients[0]);
                clients[0] = -1;
            }
            continue;
        }

        clients[1] = nouveau;
        printf("[Partie %d] Deux joueurs connectés\n", place + 1);
        pid_t pid = fork(); // Un processus fils par partie
        if (pid == 0)
            processus_partie(clients, ecoute, places, place); // Ne revient jamais
        if (pid < 0)
        {
            perror("fork");
            envoyer_ligne(clients[0], "complet");
            envoyer_ligne(clients[1], "complet");
        }
        else
            places[place].pid = pid;

        // Le père ne conserve pas les sockets de dialogue des parties actives
        close(clients[0]);
        close(clients[1]);
        clients[0] = clients[1] = -1;
    }

    // Arrêt propre : libère les écoutes et termine tous les fils encore actifs
    if (clients[0] >= 0) close(clients[0]);
    close(ecoute);
    liberer_places(places);
    for (int i = 0; i < MAX_PARTIES; i++)
    {
        close(places[i].ecoute);
        if (places[i].pid > 0) kill(places[i].pid, SIGTERM);
    }
    for (int i = 0; i < MAX_PARTIES; i++)
        if (places[i].pid > 0)
            while (waitpid(places[i].pid, NULL, 0) < 0 && errno == EINTR) {}
    puts("Serveur arrêté, processus fils récupérés");
    return statut;
}
