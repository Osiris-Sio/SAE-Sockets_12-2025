/*
SAE Sockets
Version : V4 - Serveur

Auteur :
  - AMEDRO Louis (TPC)
  - CIUFFA Enzo (TPC)
  - HERBAUX Jules (TPD)
  - MINNEBO Valentin (TPC)

Compilation : gcc PN_serveur_V4.c -o PN_serveur_V4
Execution : ./PN_serveur_V4

Maker : C1, le client faisant deviner le mot
Guesser : C2, le client devinant le mot du Maker
*/

#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 5000
#define LG_MESSAGE 2048

int main() {
  int socketEcoute, socketDialogue1, socketDialogue2;
  struct sockaddr_in pointDeRencontreLocal, pointDeRencontreDistant,
      pointDeRencontreMaker;
  socklen_t longueurAdresse;

  char buffer[LG_MESSAGE];
  int lus;

  // --- Configuration du serveur ---

  // Création socket écoute
  socketEcoute = socket(AF_INET, SOCK_STREAM, 0);
  if (socketEcoute < 0) {
    perror("ERREUR création socket");
    exit(EXIT_FAILURE);
  }

  // Option SO_REUSEADDR
  int opt = 1;
  if (setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) <
      0) {
    perror("ERREUR setsockopt");
    exit(EXIT_FAILURE);
  }

  printf("Socket d'écoute créée avec succès ! (Descripteur : %d)\n",
         socketEcoute);

  // Bind
  memset(&pointDeRencontreLocal, 0, sizeof(pointDeRencontreLocal));
  pointDeRencontreLocal.sin_family = AF_INET;
  pointDeRencontreLocal.sin_addr.s_addr = htonl(INADDR_ANY);
  pointDeRencontreLocal.sin_port = htons(PORT);

  if (bind(socketEcoute, (struct sockaddr*)&pointDeRencontreLocal,
           sizeof(pointDeRencontreLocal)) < 0) {
    perror("ERREUR bind");
    exit(EXIT_FAILURE);
  }
  printf("Socket attachée avec succès au port %d !\n", PORT);

  // Listen
  if (listen(socketEcoute, 2) < 0) {
    perror("ERREUR listen");
    exit(EXIT_FAILURE);
  }
  printf("Socket placée en écoute passive... En attente de connexions.\n\n");

  while (1) {
    printf("Serveur en attente de 2 joueurs...\n");
    longueurAdresse = sizeof(pointDeRencontreDistant);

    // --- Connexion Maker ---
    socketDialogue1 =
        accept(socketEcoute, (struct sockaddr*)&pointDeRencontreDistant,
               &longueurAdresse);
    if (socketDialogue1 < 0) {
      perror("ERREUR d'acceptation");
      exit(EXIT_FAILURE);
    }
    printf("Connexion acceptée ! (Maker : %s)\n",
           inet_ntoa(pointDeRencontreDistant.sin_addr));
    // Sauvegarde de l'adresse du Maker pour le P2P
    memcpy(&pointDeRencontreMaker, &pointDeRencontreDistant,
           sizeof(pointDeRencontreDistant));

    // Envoi Rôle
    send(socketDialogue1, "R", 1, 0);

    // --- Connexion Guesser ---
    printf("--- Attente d'une deuxième demande ---\n");
    socketDialogue2 =
        accept(socketEcoute, (struct sockaddr*)&pointDeRencontreDistant,
               &longueurAdresse);
    if (socketDialogue2 < 0) {
      perror("ERREUR d'acceptation");
      close(socketDialogue1);
      exit(EXIT_FAILURE);
    }
    printf("Connexion acceptée ! (Guesser : %s)\n",
           inet_ntoa(pointDeRencontreDistant.sin_addr));

    // --- Echange d'adresse (P2P) ---

    // 1. Recevoir l'adresse d'écoute du Maker
    memset(buffer, 0, LG_MESSAGE);
    lus = recv(socketDialogue1, buffer, LG_MESSAGE, 0);
    if (lus <= 0) {
      close(socketDialogue1);
      close(socketDialogue2);
      continue;
    }

    // 2. Envoie au Guesser (IP Maker + Port reçu)
    char msg_p2p[LG_MESSAGE + 64];
    // On combine l'IPv4 du Maker (vue par le serveur) et le port envoyé par le
    // Maker
    snprintf(msg_p2p, sizeof(msg_p2p), "%s:%s",
             inet_ntoa(pointDeRencontreMaker.sin_addr), buffer);
    send(socketDialogue2, msg_p2p, strlen(msg_p2p), 0);

    // 3. Déconnecter les clients (Passage en P2P)
    close(socketDialogue1);
    close(socketDialogue2);
  }
  close(socketEcoute);
  return EXIT_SUCCESS;
}
