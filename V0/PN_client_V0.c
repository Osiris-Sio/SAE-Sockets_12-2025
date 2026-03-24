/*
SAE Sockets
Version : V0 - Client

Auteur :
  - AMEDRO Louis (TPC)
  - CIUFFA Enzo (TPC)
  - HERBAUX Jules (TPD)
  - MINNEBO Valentin (TPC)

Compilation : gcc PN_client_V0.c -o PN_client_V0
Execution : ./PN_client_V0 <ip> <port>
Exemple : ./PN_client_V0 127.0.0.1 5000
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
  // Affiche le pendu en fonction du nombre de coups restants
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

// --- Programme Principal --- //

int main(int argc, char* argv[]) {
  // --- Variables --- //

  int descripteurSocket;
  struct sockaddr_in sockaddrDistant;
  socklen_t longueurAdresse;

  char buffer[LG_MESSAGE];
  char ip_dest[16];
  int port_dest;
  int nb;

  // Verification des arguments
  if (argc > 2) {
    strncpy(ip_dest, argv[1], 16);
    sscanf(argv[2], "%d", &port_dest);
  } else {
    printf("USAGE : %s <ip> <port>\n", argv[0]);
    exit(EXIT_FAILURE);
  }

  // Creation socket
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

  if ((connect(descripteurSocket, (struct sockaddr*)&sockaddrDistant,
               longueurAdresse)) == -1) {
    perror("ERREUR connect");
    close(descripteurSocket);
    exit(EXIT_FAILURE);
  }
  printf("Connexion réussie au serveur %s:%d !\n", ip_dest, port_dest);

  // --- Initialisation du Jeu ---

  // 1. Recevoir la taille du mot
  memset(buffer, 0, LG_MESSAGE);
  nb = recv(descripteurSocket, buffer, LG_MESSAGE, 0);
  if (nb <= 0) {
    perror("Erreur reception taille mot");
    close(descripteurSocket);
    exit(EXIT_FAILURE);
  }

  int taille_mot = atoi(buffer);
  printf("Le mot mystere fait %d lettres.\n", taille_mot);

  // Allocation des buffers locaux
  char mot[LG_MESSAGE];
  memset(mot, 0, LG_MESSAGE);
  for (int k = 0; k < taille_mot; k++) strcat(mot, "-");

  char lettres_entrees[LG_MESSAGE];
  memset(lettres_entrees, 0, LG_MESSAGE);

  int nb_coups = 6;
  char last_feedback[LG_MESSAGE] = "";

  // --- Boucle de Jeu ---
  while (1) {
    // Affichage
    afficher_pendu(nb_coups);
    printf("\nMot : %s", mot);
    printf("\nLettres essayees : %s", lettres_entrees);
    if (strlen(last_feedback) > 0) printf("\nInfo : %s", last_feedback);

    // Vérification de la victoire ou de la défaite
    if (strchr(mot, '-') == NULL) {
      printf("\n\nVICTOIRE ! Vous avez trouve le mot : %s\n", mot);
      break;
    }
    if (nb_coups <= 0) {
      printf("\n\nDEFAITE ! Vous n'avez plus de coups.\n");
      break;
    }

    // Interaction avec le joueur
    printf("\n\nVotre proposition : ");
    char c;
    scanf(" %c", &c);
    c = tolower(c);
    strncat(lettres_entrees, &c, 1);

    // Envoi au serveur
    char msg[2] = {c, '\0'};
    send(descripteurSocket, msg, 1, 0);

    // Reception de la reponse
    memset(buffer, 0, LG_MESSAGE);
    nb = recv(descripteurSocket, buffer, LG_MESSAGE, 0);
    if (nb <= 0) break;

    // Analyse de la réponse
    // Format serveur: [CODE][PAYLOAD][STATUS]
    // Exemple : "Y-a--aC", "NtotoL", "UtotoW"

    char code = buffer[0];
    int len = strlen(buffer);
    char status = buffer[len - 1];  // Dernier caractère est le statut (W/L/C)

    // On retire le statut pour traiter le payload s'il y en a un
    // Mais attention si le payload est vide (cas U + C -> "UC")

    if (code == 'U') {  // Lettre deja jouée
      sprintf(last_feedback, "Lettre '%c' deja jouee !", c);
    } else if (code == 'N') {  // Lettre absente
      nb_coups--;              // On décrémente visuellement

      if (status == 'L') {
        afficher_pendu(nb_coups);
        // Format: N + mot + L
        // On extrait le mot pour l'afficher
        char mot_final[LG_MESSAGE];
        strncpy(mot_final, buffer + 1, len - 2);  // Copie entre N et L
        mot_final[len - 2] = '\0';

        printf("\n\nDEFAITE ! Vous n'avez plus de coups.\n");
        printf("Le mot etait : %s\n", mot_final);
        break;  // Fin de partie
      } else {
        sprintf(last_feedback, "Lettre '%c' absente...", c);
      }
    } else if (code == 'Y') {  // Lettre trouvée
      sprintf(last_feedback, "Lettre '%c' trouvee !", c);

      // Format: Y + masque + Statut
      // Masque commence à index 1 et finit à len-2
      for (int k = 0; k < taille_mot; k++) {
        // buffer[1] est le 1er char du masque
        char lettre_masque = buffer[k + 1];
        if (lettre_masque != '-') {
          mot[k] = lettre_masque;
        }
      }

      if (status == 'W') {
        printf("\nMot : %s", mot);  // Affiche le mot complet
        printf("\n\nVICTOIRE ! Vous avez trouve le mot : %s\n", mot);
        break;  // Fin de partie
      }
    }
  }  // Fermeture du socket
  close(descripteurSocket);
  printf("Partie terminee.\n");
  return EXIT_SUCCESS;
}