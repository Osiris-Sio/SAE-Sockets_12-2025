/*
SAE Sockets
Version : V3 - Serveur

Auteur :
  - AMEDRO Louis (TPC)
  - CIUFFA Enzo (TPC)
  - HERBAUX Jules (TPD)
  - MINNEBO Valentin (TPC)

Compilation : gcc PN_serveur_V3.c -o PN_serveur_V3
Execution : ./PN_serveur_V3

Maker : C1, le client faisant deviner le mot
Guesser : C2, le client devinant le mot du Maker
*/

#include <arpa/inet.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#define PORT 5000
#define LG_MESSAGE 2048

void verif_fils(int sig) {
  // Gestionnaire de signal pour éviter les processus "zombies" (fils terminés
  // mais non nettoyés) waitpid avec -1 : nettoie n'importe quel fils WNOHANG :
  // ne bloque pas si aucun fils n'est mort (permet au serveur de continuer)
  while (waitpid(-1, NULL, WNOHANG) > 0);
}

int main() {
  int socketEcoute, socketDialogue1, socketDialogue2;
  struct sockaddr_in pointDeRencontreLocal, pointDeRencontreDistant;
  socklen_t longueurAdresse;

  char buffer[LG_MESSAGE];
  int lus;

  // --- Configuration du serveur ---

  // Gestion des signaux pour éviter les processus zombies
  signal(SIGCHLD, verif_fils);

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

    // Gestion Multi-parties (Fork) ---
    if (fork() == 0) {
      close(socketEcoute);  // Le fils n'écoute pas

      // --- Initialiser ---

      // 1. Recevoir la taille du mot du Maker
      memset(buffer, 0, LG_MESSAGE);
      lus =
          recv(socketDialogue1, buffer, LG_MESSAGE - 1, 0);  // -1 pour sécurité
      if (lus <= 0) {
        close(socketDialogue1);
        close(socketDialogue2);
        continue;
      }

      // 2. Envoie au Guesser (Taille)
      send(socketDialogue2, buffer, lus, 0);

      // --- BOUCLE DE JEU ---

      while (1) {
        // 1. Notifier le Guesser "T" ("Your Turn")
        usleep(100000);  // Pause de 0.1s pour éviter le collage de paquets TCP
        send(socketDialogue2, "T", 1, 0);

        // 2. Recevoir la lettre du Guesser
        memset(buffer, 0, LG_MESSAGE);
        lus = recv(socketDialogue2, buffer, LG_MESSAGE - 1, 0);
        if (lus <= 0) break;
        buffer[lus] = '\0';  // Sécurité

        // 3. Envoie la lettre au Maker
        send(socketDialogue1, buffer, lus, 0);

        // 4. Recevoir la verification du Maker
        memset(buffer, 0, LG_MESSAGE);
        lus = recv(socketDialogue1, buffer, LG_MESSAGE - 1, 0);
        if (lus <= 0) break;
        buffer[lus] = '\0';  // Sécurité

        // 5. Envoie cette vérification au Guesser
        send(socketDialogue2, buffer, lus, 0);

        // Vérifie si la partie est fini (Win/Lose)
        char status = buffer[strlen(buffer) - 1];
        if (status == 'W' || status == 'L') {
          printf("Fin de partie.\n");
          break;
        }
      }

      close(socketDialogue1);
      close(socketDialogue2);
      exit(0);  // Le fils se termine ici
    }

    // Père : ferme les sockets et attend d'autres joueurs
    close(socketDialogue1);
    close(socketDialogue2);
  }
  close(socketEcoute);
  return EXIT_SUCCESS;
}