/*
SAE Sockets
Version : V4 - Client

Auteur :
  - AMEDRO Louis (TPC)
  - CIUFFA Enzo (TPC)
  - HERBAUX Jules (TPD)
  - MINNEBO Valentin (TPC)

Compilation : gcc PN_client_V4.c -o PN_client_V4
Execution : ./PN_client_V4 <ip> <port>
Exemple : ./PN_client_V4 127.0.0.1 5000

Maker : C1, le client faisant deviner le mot
Guesser : C2, le client devinant le mot du Maker
*/

#include <arpa/inet.h>
#include <ctype.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define LG_MESSAGE 2048

// --- Fonctions --- //

void afficher_pendu(int nb_coups) {
  printf("\n_____________________");
  printf("\n||___________________|");
  printf("\n|| //              |");
  printf("\n||//               |");
  if (nb_coups <= 5)
    printf("\n||/              (x_x)");
  else
    printf("\n||/");
  if (nb_coups == 4)
    printf("\n||                 |");
  else if (nb_coups == 3)
    printf("\n||              ---|");
  else if (nb_coups <= 2)
    printf("\n||              ---|---");
  else
    printf("\n||");
  if (nb_coups <= 4)
    printf("\n||                 |");
  else
    printf("\n||");
  if (nb_coups == 1)
    printf("\n||               _|");
  else if (nb_coups <= 0)
    printf("\n||               _| |_");
  else
    printf("\n||");
  printf("\n||\\");
  printf("\n||_\\_________________");
  printf("\n||___________________|\n");
}

void generer_masque(const char* mot_mystere, const char* lettres_entrees,
                    char* masque) {
  int len = strlen(mot_mystere);
  for (int k = 0; k < len; k++) {
    if (strchr(lettres_entrees, mot_mystere[k]) != NULL) {
      masque[k] = mot_mystere[k];
    } else {
      masque[k] = '-';
    }
  }
  masque[len] = '\0';
}

// --- Programme Principal --- //

int main(int argc, char* argv[]) {
  int descripteurSocket;
  struct sockaddr_in sockaddrDistant;
  socklen_t longueurAdresse;

  char buffer[LG_MESSAGE];
  char ip_dest[16];
  int port_dest;
  int nb;

  // Vérification des arguments
  if (argc > 2) {
    strncpy(ip_dest, argv[1], 16);
    sscanf(argv[2], "%d", &port_dest);
  } else {
    printf("USAGE : %s <ip> <port>\n", argv[0]);
    exit(EXIT_FAILURE);
  }

  // Création de la socket
  descripteurSocket = socket(AF_INET, SOCK_STREAM, 0);
  if (descripteurSocket < 0) {
    perror("ERREUR création socket");
    exit(EXIT_FAILURE);
  }
  printf("Socket créée avec succès ! (Descripteur : %d)\n", descripteurSocket);

  // Connexion au serveur
  // Calcul de la taille de la structure (nécessaire pour connect/accept)
  longueurAdresse = sizeof(sockaddrDistant);

  memset(&sockaddrDistant, 0x00,
         longueurAdresse);  // Mise à zéro de la structure

  // 1. Famille d'adresse : AF_INET pour l'IPv4
  sockaddrDistant.sin_family = AF_INET;

  // 2. Port du serveur : Convertit l'entier du format du PC vers le format
  // réseau
  sockaddrDistant.sin_port = htons(port_dest);

  // 3. Adresse IP du serveur : inet_aton convertit la chaîne de caractères (ex:
  // "192.168.1.50") en format binaire réseau
  inet_aton(ip_dest, &sockaddrDistant.sin_addr);

  if (connect(descripteurSocket, (struct sockaddr*)&sockaddrDistant,
              longueurAdresse) == -1) {
    perror("ERREUR connect");
    close(descripteurSocket);
    exit(EXIT_FAILURE);
  }
  printf("Connexion réussie au serveur %s:%d !\n", ip_dest, port_dest);

  // --- Initialisation du Jeu ---

  // Le serveur envoie 'R' au Maker pour lui dire "C'est toi".
  // Si on reçoit autre chose (ou rien, car le serveur attend la taille
  // du Maker et l'envoie au Guesser), on devine le rôle. Dans le Serveur C1
  // reçoit "R", C2 reçoit la taille (transmise par C1).

  memset(buffer, 0, LG_MESSAGE);
  nb = recv(descripteurSocket, buffer, LG_MESSAGE, 0);
  if (nb <= 0) {
    perror("Erreur reception taille mot");
    close(descripteurSocket);
    exit(EXIT_FAILURE);
  }

  // --- ROLE MAKER ---
  if (buffer[0] == 'R') {
    printf("\nVous etes le MAKER ! (Joueur 1)\n");

    // --- Configuration Socket Maker (P2P) ---
    // Le Maker fait le rôle du serveur
    int socketEcouteMaker;
    struct sockaddr_in pointDeRencontreLocal;
    socklen_t longueurAdresseLocale;

    socketEcouteMaker = socket(AF_INET, SOCK_STREAM, 0);
    if (socketEcouteMaker < 0) {
      perror("ERREUR création socket Maker");
      close(descripteurSocket);
      exit(EXIT_FAILURE);
    }

    int opt = 1;
    setsockopt(socketEcouteMaker, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // Bind socket Maker
    memset(&pointDeRencontreLocal, 0, sizeof(pointDeRencontreLocal));
    pointDeRencontreLocal.sin_family = AF_INET;
    pointDeRencontreLocal.sin_addr.s_addr = htonl(INADDR_ANY);
    pointDeRencontreLocal.sin_port = htons(0);  // Port aléatoire

    if (bind(socketEcouteMaker, (struct sockaddr*)&pointDeRencontreLocal,
             sizeof(pointDeRencontreLocal)) < 0) {
      perror("ERREUR bind Maker");
      close(socketEcouteMaker);
      close(descripteurSocket);
      exit(EXIT_FAILURE);
    }

    longueurAdresseLocale = sizeof(pointDeRencontreLocal);
    getsockname(socketEcouteMaker, (struct sockaddr*)&pointDeRencontreLocal,
                &longueurAdresseLocale);
    int port_ecoute = ntohs(pointDeRencontreLocal.sin_port);

    // Listen socket Maker
    if (listen(socketEcouteMaker, 1) < 0) {
      perror("ERREUR listen Maker");
      close(socketEcouteMaker);
      close(descripteurSocket);
      exit(EXIT_FAILURE);
    }

    // Envoi adresse d'écoute au serveur
    char adresse_ecoute[LG_MESSAGE];
    sprintf(adresse_ecoute, "%d", port_ecoute);
    send(descripteurSocket, adresse_ecoute, strlen(adresse_ecoute), 0);
    close(descripteurSocket);  // Fin communication serveur

    // Attente connexion Guesser
    struct sockaddr_in sockaddrGuesser;
    socklen_t lenGuesser = sizeof(sockaddrGuesser);
    int socketJeu = accept(socketEcouteMaker,
                           (struct sockaddr*)&sockaddrGuesser, &lenGuesser);
    if (socketJeu < 0) {
      perror("ERREUR accept Maker");
      close(socketEcouteMaker);
      exit(EXIT_FAILURE);
    }
    close(socketEcouteMaker);
    printf("Connexion Guesser établie (P2P) !\n");

    // Suite du jeu comme V2...
    char mot_mystere[LG_MESSAGE];
    printf("Entrez le mot a faire deviner : ");
    scanf("%s", mot_mystere);

    // Nettoyer mot
    for (int i = 0; mot_mystere[i]; i++)
      mot_mystere[i] = tolower(mot_mystere[i]);

    // Envoi de la taille
    char msg_taille[LG_MESSAGE];
    sprintf(msg_taille, "%ld", strlen(mot_mystere));
    send(socketJeu, msg_taille, strlen(msg_taille), 0);
    printf("Taille envoyee (%ld). Attente du joueur devin...\n",
           strlen(mot_mystere));

    // --- Boucle Maker (Validation) ---
    int nb_coups = 6;
    char lettres_entrees[LG_MESSAGE] = "";
    char masque_actuel[LG_MESSAGE];

    while (1) {
      // 1. Recevoir proposition du Guesser
      memset(buffer, 0, LG_MESSAGE);
      nb = recv(socketJeu, buffer, LG_MESSAGE, 0);
      if (nb <= 0) break;

      // 2. Valider la lettre
      char lettre = buffer[0];
      char reponse[LG_MESSAGE * 2];
      char statut_jeu = 'C';

      if (strchr(lettres_entrees, lettre) != NULL) {
        // "U" + statut
        sprintf(reponse, "U%c", statut_jeu);
      } else {
        strncat(lettres_entrees, &lettre, 1);

        if (strchr(mot_mystere, lettre) == NULL) {
          // Faux
          nb_coups--;
          if (nb_coups <= 0) {
            statut_jeu = 'L';
            // Format: N<mot>L
            snprintf(reponse, sizeof(reponse), "N%s%c", mot_mystere,
                     statut_jeu);
          } else {
            statut_jeu = 'C';
            // Format: N<statut>
            sprintf(reponse, "N%c", statut_jeu);
          }
        } else {
          // Vrai
          generer_masque(mot_mystere, lettres_entrees, masque_actuel);

          // Vérifier Win
          if (strcmp(masque_actuel, mot_mystere) == 0) {
            statut_jeu = 'W';
          } else {
            statut_jeu = 'C';
          }

          // Format: Y<masque><statut>
          snprintf(reponse, sizeof(reponse), "Y%s%c", masque_actuel,
                   statut_jeu);
        }
      }

      // 3. Envoyer Résultat au Guesser
      send(socketJeu, reponse, strlen(reponse), 0);

      // 4. Affichage local Spectateur
      afficher_pendu(nb_coups);
      printf("\nMot : %s", (statut_jeu == 'W' || statut_jeu == 'L')
                               ? mot_mystere
                               : masque_actuel);
      printf("\nLettres essayees : %s\n", lettres_entrees);

      if (statut_jeu == 'W' || statut_jeu == 'L') {
        printf("\nFin de partie (%c) !\n", statut_jeu);
        break;
      }
    }
    close(socketJeu);
  }

  // --- ROLE GUESSER ---
  else {
    printf("\nVous etes le GUESSER ! (Joueur 2)\n");

    // --- Connexion P2P Maker ---
    buffer[nb] = '\0';
    char ip_maker[16];
    int port_maker;

    char* token_ip = strtok(buffer, ":");
    char* token_port = strtok(NULL, ":");

    strcpy(ip_maker, token_ip);
    port_maker = atoi(token_port);

    close(descripteurSocket);  // Fin serveur

    int socketJeu = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addrMaker;
    memset(&addrMaker, 0, sizeof(addrMaker));
    addrMaker.sin_family = AF_INET;
    addrMaker.sin_port = htons(port_maker);
    inet_aton(ip_maker, &addrMaker.sin_addr);

    if (connect(socketJeu, (struct sockaddr*)&addrMaker, sizeof(addrMaker)) <
        0) {
      perror("ERREUR connect Maker");
      exit(EXIT_FAILURE);
    }
    printf("Connecté au Maker %s:%d (P2P)\n", ip_maker, port_maker);

    // Suite du jeu comme V2...
    memset(buffer, 0, LG_MESSAGE);
    nb = recv(socketJeu, buffer, LG_MESSAGE, 0);  // Taille
    int taille = atoi(buffer);
    printf("Le mot mystere fait %d lettres.\n", taille);

    char mot[LG_MESSAGE];
    memset(mot, 0, LG_MESSAGE);
    for (int k = 0; k < taille; k++) mot[k] = '-';
    mot[taille] = '\0';

    char lettres_entrees[LG_MESSAGE] = "";
    int nb_coups = 6;
    char last_feedback[LG_MESSAGE] = "";

    while (1) {
      // 1. Affichage
      afficher_pendu(nb_coups);
      printf("\nMot : %s", mot);
      printf("\nLettres essayees : %s", lettres_entrees);
      if (strlen(last_feedback) > 0) printf("\nInfo : %s", last_feedback);

      char c;
      printf("\n\nVotre proposition : ");
      scanf(" %c", &c);
      c = tolower(c);

      // Envoi de la lettre
      char msg[2] = {c, '\0'};

      // On ajoute la lettre dans lettres_entrees si elle n'y est pas déjà
      if (strchr(lettres_entrees, c) == NULL) {
        strncat(lettres_entrees, &c, 1);
      }

      send(socketJeu, msg, 1, 0);

      // Recevoir le résultat
      memset(buffer, 0, LG_MESSAGE);
      nb = recv(socketJeu, buffer, LG_MESSAGE, 0);
      if (nb <= 0) break;

      // Analyser le résultat
      char code = buffer[0];
      int len = strlen(buffer);
      char status = buffer[len - 1];

      // Gestion des codes
      // U : Lettre deja jouee
      // N : Lettre non contenue
      // L : Lettre contenue
      if (code == 'U') {
        sprintf(last_feedback, "Lettre deja jouee !");
      } else if (code == 'N') {
        nb_coups--;
        if (status == 'L') {
          // Perdu
          afficher_pendu(nb_coups);
          // Extraire la solution
          char mot_final[LG_MESSAGE];
          if (len > 2) {
            strncpy(mot_final, buffer + 1, len - 2);
            mot_final[len - 2] = '\0';
          }
          printf("\n\nDEFAITE ! Le mot etait : %s\n", mot_final);
          break;
        } else {
          sprintf(last_feedback, "Lettre absente...");
        }
      } else if (code == 'Y') {
        sprintf(last_feedback, "Lettre trouvee !");
        // Extraire le masque
        for (int k = 0; k < len - 2; k++) {
          mot[k] = buffer[k + 1];
        }
        if (status == 'W') {
          afficher_pendu(nb_coups);
          printf("\nMot : %s", mot);
          printf("\n\nVICTOIRE ! Vous avez trouve le mot : %s\n", mot);
          break;
        }
      }
    }
    close(socketJeu);
  }

  printf("Partie terminee.\n");
  return EXIT_SUCCESS;
}