/*
SAE Sockets
Version : V3 - Client

Auteur :
  - AMEDRO Louis (TPC)
  - CIUFFA Enzo (TPC)
  - HERBAUX Jules (TPD)
  - MINNEBO Valentin (TPC)

Compilation : gcc PN_client_V3.c -o PN_client_V3
Execution : ./PN_client_V3 <ip> <port>
Exemple : ./PN_client_V3 127.0.0.1 5000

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

// --- Fonction --- //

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
  longueurAdresse = sizeof(sockaddrDistant);
  memset(&sockaddrDistant, 0x00, longueurAdresse);
  sockaddrDistant.sin_family = AF_INET;
  sockaddrDistant.sin_port = htons(port_dest);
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
    char mot_mystere[LG_MESSAGE];
    printf("Entrez le mot a faire deviner : ");
    scanf("%s", mot_mystere);

    // Nettoyer mot
    for (int i = 0; mot_mystere[i]; i++)
      mot_mystere[i] = tolower(mot_mystere[i]);

    // Envoi de la taille au serveur (qui relai au Guesser)
    char msg_taille[LG_MESSAGE];
    sprintf(msg_taille, "%ld", strlen(mot_mystere));
    send(descripteurSocket, msg_taille, strlen(msg_taille), 0);
    printf("Taille envoyee (%ld). Attente du joueur devin...\n",
           strlen(mot_mystere));

    // --- Boucle Maker (Validation) ---
    int nb_coups = 6;
    char lettres_entrees[LG_MESSAGE] = "";
    char masque_actuel[LG_MESSAGE];

    while (1) {
      // 1. Recevoir proposition du Guesser (relayée par le serveur)
      memset(buffer, 0, LG_MESSAGE);
      nb = recv(descripteurSocket, buffer, LG_MESSAGE, 0);  // Reçoit lettre 'c'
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

      // 3. Envoyer Résultat au Serveur (qui relai après au Guesser)
      send(descripteurSocket, reponse, strlen(reponse), 0);

      // 4. Affichage local Spectateur
      afficher_pendu(nb_coups);
      printf("\nMot : %s", (statut_jeu == 'W' || statut_jeu == 'L')
                               ? mot_mystere
                               : masque_actuel);
      // Le Maker connaît le mot, on peut lui afficher le masque s'il veut, ou
      // le mot.
      printf("\nLettres essayees : %s\n", lettres_entrees);

      if (statut_jeu == 'W' || statut_jeu == 'L') {
        printf("\nFin de partie (%c) !\n", statut_jeu);
        break;
      }
    }

  }

  // --- ROLE GUESSER ---
  else {
    printf("\nVous etes le GUESSER ! (Joueur 2)\n");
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
      // 1. Recevoir Signal "T" ("Your Turn") du Serveur
      memset(buffer, 0, LG_MESSAGE);
      nb = recv(descripteurSocket, buffer, LG_MESSAGE, 0);
      if (nb <= 0) break;

      if (buffer[0] == 'T') {
        afficher_pendu(nb_coups);
        printf("\nMot : %s", mot);
        printf("\nLettres essayees : %s", lettres_entrees);
        if (strlen(last_feedback) > 0) printf("\nInfo : %s", last_feedback);

        char c;
        printf("\n\nVotre proposition : ");
        scanf(" %c", &c);
        c = tolower(c);

        // Envoie de la letter
        char msg[2] = {c, '\0'};
        // Ajout local historique (temporaire, validation réelle faite par
        // retour Maker)
        if (strchr(lettres_entrees, c) == NULL) {
          strncat(lettres_entrees, &c, 1);
        }

        send(descripteurSocket, msg, 1, 0);

        // Recevoir le résultat (relayée par le Maker, en passant par le
        // serveur)
        memset(buffer, 0, LG_MESSAGE);
        nb = recv(descripteurSocket, buffer, LG_MESSAGE, 0);
        if (nb <= 0) break;

        // Analyser le résultat
        char code = buffer[0];
        int len = strlen(buffer);
        char status = buffer[len - 1];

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
    }
  }

  close(descripteurSocket);
  printf("Partie terminee.\n");
  return EXIT_SUCCESS;
}
