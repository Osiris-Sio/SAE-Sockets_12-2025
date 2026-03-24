/*
SAE Sockets
Version : V1 - Serveur

Auteur :
  - AMEDRO Louis (TPC)
  - CIUFFA Enzo (TPC)
  - HERBAUX Jules (TPD)
  - MINNEBO Valentin (TPC)

Compilation : gcc PN_serveur_V1.c -o PN_serveur_V1
Execution : ./PN_serveur_V1 <mot>
Exemple : ./PN_serveur_V1 pomme
*/

#include <arpa/inet.h>
#include <ctype.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define PORT 5000        // Port d'écoute du serveur
#define LG_MESSAGE 2048  // Taille maximale du message

// --- Fonction --- //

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

char jouer_tour(int socketDialogue, const char* mot_mystere, int* nb_coups,
                char* lettres_entrees, char* derniere_reponse) {
  // Gère un tour pour un client.
  char messageRecu[LG_MESSAGE];
  char lettre;
  int lus;

  // Init réponse
  memset(derniere_reponse, 0, LG_MESSAGE);

  memset(messageRecu, 0, LG_MESSAGE);
  lus = recv(socketDialogue, messageRecu, LG_MESSAGE, 0);

  // Si le client se déconnecte
  if (lus <= 0) {
    printf("Client déconnecté mid-game.\n");
    return 'X';  // Code erreur/déco
  }

  // Récupération de la lettre envoyée par le client
  lettre = messageRecu[0];
  char statut_jeu = 'C';  // Par défaut : Continue

  // Cas 1 : Lettre déjà jouée
  if (strchr(lettres_entrees, lettre) != NULL) {
    // "U" + statut
    sprintf(derniere_reponse, "U%c", statut_jeu);
    send(socketDialogue, derniere_reponse, strlen(derniere_reponse), 0);
  } else {
    // Mémorisation
    strncat(lettres_entrees, &lettre, 1);

    // Cas 2 : Lettre absente
    if (strchr(mot_mystere, lettre) == NULL) {
      (*nb_coups)--;  // Une vie en moins sur le global

      // Vérification Défaite
      if (*nb_coups <= 0) {
        statut_jeu = 'L';  // Lose
        // Envoi : N + mot_mystere + L
        snprintf(derniere_reponse, LG_MESSAGE, "N%s%c", mot_mystere,
                 statut_jeu);
      } else {
        statut_jeu = 'C';  // Continue
        sprintf(derniere_reponse, "N%c", statut_jeu);
      }
      send(socketDialogue, derniere_reponse, strlen(derniere_reponse), 0);
    }

    // Cas 3 : Lettre présente
    else {
      // Construction du masque (ex: "Y-e---e-")
      derniere_reponse[0] = 'Y';
      int idx = 1;
      int lettres_trouvees_count = 0;

      // On recalcule le masque entier
      for (int k = 0; k < strlen(mot_mystere); k++) {
        // Si la lettre du mot est dans les lettres jouées
        if (strchr(lettres_entrees, mot_mystere[k]) != NULL) {
          derniere_reponse[idx++] = mot_mystere[k];
          lettres_trouvees_count++;
        } else {
          derniere_reponse[idx++] = '-';
        }
      }

      // Vérification Victoire OU Continuer la partie
      if (lettres_trouvees_count == strlen(mot_mystere)) {
        statut_jeu = 'W';  // Win
      } else {
        statut_jeu = 'C';  // Continue
      }

      // Ajout du suffixe
      derniere_reponse[idx] = statut_jeu;
      derniere_reponse[idx + 1] = '\0';

      send(socketDialogue, derniere_reponse, strlen(derniere_reponse), 0);
    }
  }
  return statut_jeu;
}

// --- Programme Principal --- //

int main(int argc, char* argv[]) {
  // --- Vérification arguments --- //

  if (argc < 2) {
    printf(
        "ERREUR : Aucun mot à deviner n'a été fourni en argument pour le "
        "pendu.\n");
    return -1;
  }

  else {
    // --- Variables globales --- //

    int i;        // Gestion boucles
    char lettre;  // Gestion entrée lettre par joueur

    char mot_mystere[LG_MESSAGE];
    strcpy(mot_mystere, argv[1]);  // Mot que le joueur doit deviner
    for (i = 0; i < strlen(mot_mystere); i++) {
      mot_mystere[i] = tolower(mot_mystere[i]);
    }

    char mot[LG_MESSAGE];              // Mot deviné par le joueur
    char lettres_entrees[LG_MESSAGE];  // Liste des lettres déjà entrées par
                                       // l'utilsateur

    int socketEcoute;  // Descripteur des sockets d'écoute
    struct sockaddr_in
        pointDeRencontreLocal;  // Structure pour l'adresse locale (serveur)
    socklen_t longueurAdresse;

    int socketDialogue1,
        socketDialogue2;  // Descripteur des sockets de dialogue (acceptée)
    struct sockaddr_in pointDeRencontreDistant;  // Adresse du client connecté
    char messageRecu[LG_MESSAGE];                // Buffer pour le message reçu
    char messageEnvoye[LG_MESSAGE];  // Buffer pour le message envoyé
    int lus;                         // Nombre d'octets écrits/lus

    // --- Script --- //

    // Création socket écoute

    socketEcoute = socket(PF_INET, SOCK_STREAM, 0);
    if (socketEcoute < 0) {
      perror("ERREUR création socket");
      exit(EXIT_FAILURE);
    }

    // Option pour éviter "Address already in use" lors des redémarrages rapides
    int opt = 1;
    if (setsockopt(socketEcoute, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) <
        0) {
      perror("ERREUR setsockopt");
      exit(EXIT_FAILURE);
    }

    printf("Socket d'écoute créée avec succès ! (Descripteur : %d)\n",
           socketEcoute);

    // Attachement adresse locale à socket

    longueurAdresse =
        sizeof(pointDeRencontreLocal);  // Remplissage structure d'adresse
                                        // locale (init à 0)
    memset(&pointDeRencontreLocal, 0x00, longueurAdresse);

    pointDeRencontreLocal.sin_family = PF_INET;
    pointDeRencontreLocal.sin_addr.s_addr =
        htonl(INADDR_ANY);                         // Accepte toutes IP locales
    pointDeRencontreLocal.sin_port = htons(PORT);  // Port 5000

    if ((bind(socketEcoute, (struct sockaddr*)&pointDeRencontreLocal,
              longueurAdresse)) < 0)  // Association de l'adresse à la socket
    {
      perror("ERREUR bind");
      exit(EXIT_FAILURE);
    }
    printf("Socket attachée avec succès au port %d !\n", PORT);

    // Déclaration nombre maximum de connexions autorisées (Listen) (File
    // d'attente de 5 connexions)

    if (listen(socketEcoute, 5) < 0) {
      perror("ERREUR listen");
      exit(EXIT_FAILURE);
    }
    printf("Socket placée en écoute passive... En attente de connexions.\n\n");

    while (
        1)  // Boucle infinie pour traiter les demandes de connexion successives
    {
      longueurAdresse = sizeof(pointDeRencontreDistant);

      // Attente et acceptation d'une première demande de connexion (Accept)
      // (Appel bloquant jusqu'à connexion client)

      printf("--- Attente d'une première demande (Ctrl-C pour arrêter) ---\n");

      socketDialogue1 =
          accept(socketEcoute, (struct sockaddr*)&pointDeRencontreDistant,
                 &longueurAdresse);

      // Verification accepte :
      if (socketDialogue1 < 0) {
        perror("ERREUR d'acceptation");
        close(socketEcoute);
        exit(EXIT_FAILURE);
      }

      printf("Connexion acceptée ! (Client : %s)\n",
             inet_ntoa(pointDeRencontreDistant.sin_addr));

      // Envoi de la taille du mot
      snprintf(messageEnvoye, sizeof(messageEnvoye), "%ld",
               strlen(mot_mystere));
      if (send(socketDialogue1, messageEnvoye, strlen(messageEnvoye), 0) < 0) {
        perror("ERREUR send taille");
        exit(EXIT_FAILURE);
      }

      send(socketDialogue1, "A", 1, 0);

      // Attente et acceptation d'une deuxième demande de connexion (Accept)
      // (Appel bloquant jusqu'à connexion client)

      printf("--- Attente d'une deuxième demande (Ctrl-C pour arrêter) ---\n");

      socketDialogue2 =
          accept(socketEcoute, (struct sockaddr*)&pointDeRencontreDistant,
                 &longueurAdresse);

      // Verification accepte :
      if (socketDialogue2 < 0) {
        perror("ERREUR d'acceptation");
        close(socketEcoute);
        exit(EXIT_FAILURE);
      }

      printf("Connexion acceptée ! (Client : %s)\n",
             inet_ntoa(pointDeRencontreDistant.sin_addr));

      // Envoi de la taille du mot
      snprintf(messageEnvoye, sizeof(messageEnvoye), "%ld",
               strlen(mot_mystere));
      if (send(socketDialogue2, messageEnvoye, strlen(messageEnvoye), 0) < 0) {
        perror("ERREUR send taille");
        exit(EXIT_FAILURE);
      }

      send(socketDialogue2, "T", 1, 0);

      printf("\nstart %ld\n", strlen(mot_mystere));

      // Lorsque connexion acceptée : initialisation variables de la partie
      int nb_coups1 = 6;
      int nb_coups2 = 6;
      memset(lettres_entrees, 0, LG_MESSAGE);
      char derniere_reponse[LG_MESSAGE];
      char statut = 'C';
      char masque_actuel[LG_MESSAGE];
      char msg_tour[LG_MESSAGE *
                    3];  // Taille augmentée pour éviter truncation warnings

      // Le client 2 commence
      while (nb_coups1 > 0 || nb_coups2 > 0) {
        usleep(100000);  // Pause de 0.1s pour éviter le collage de paquets TCP
                         // (si C2 est mort, le serveur enchainait trop vite)

        // --- Tour Client 2 ---
        if (nb_coups2 > 0) {
          // Si C1 est vivant, on lui dit d'attendre
          if (nb_coups1 > 0) send(socketDialogue1, "A", 1, 0);

          // Préparation message T avec état partagé
          generer_masque(mot_mystere, lettres_entrees, masque_actuel);
          snprintf(msg_tour, sizeof(msg_tour), "T%s#%s", masque_actuel,
                   lettres_entrees);
          send(socketDialogue2, msg_tour, strlen(msg_tour),
               0);  // A toi C2 + Etat

          // Jouer
          statut = jouer_tour(socketDialogue2, mot_mystere, &nb_coups2,
                              lettres_entrees, derniere_reponse);

          // Gestion Fin de Tour C2
          if (statut == 'W') {
            // Victoire C2 -> C1 perd (s'il est encore là)
            if (nb_coups1 > 0) {
              char msg_lose[LG_MESSAGE * 2];
              snprintf(msg_lose, sizeof(msg_lose), "N%sL", mot_mystere);
              send(socketDialogue1, msg_lose, strlen(msg_lose), 0);
            }
            printf("Fin de partie : C2 a gagné.\n");
            break;
          }
          if (statut == 'X') {
            printf("Erreur ou déconnexion C2.\n");
            nb_coups2 = 0;
          }
          if (statut == 'L') {
            printf("C2 a perdu tout ses coups.\n");
            // On continue la boucle, C2 est "mort" (nb_coups2 == 0), C1 jouera
            // seul.
          }
        }

        // Vérification si tout le monde est mort
        if (nb_coups1 <= 0 && nb_coups2 <= 0) break;

        // --- Tour Client 1 ---
        if (nb_coups1 > 0) {
          // Si C2 est vivant, on lui dit d'attendre
          if (nb_coups2 > 0) send(socketDialogue2, "A", 1, 0);

          // Préparation message T
          generer_masque(mot_mystere, lettres_entrees, masque_actuel);
          snprintf(msg_tour, sizeof(msg_tour), "T%s#%s", masque_actuel,
                   lettres_entrees);
          send(socketDialogue1, msg_tour, strlen(msg_tour), 0);  // A toi C1

          // Jouer
          statut = jouer_tour(socketDialogue1, mot_mystere, &nb_coups1,
                              lettres_entrees, derniere_reponse);

          // Gestion Fin de Tour C1
          if (statut == 'W') {
            // Victoire C1 -> C2 perd (s'il est encore là)
            if (nb_coups2 > 0) {
              char msg_lose[LG_MESSAGE * 2];
              snprintf(msg_lose, sizeof(msg_lose), "N%sL", mot_mystere);
              send(socketDialogue2, msg_lose, strlen(msg_lose), 0);
            }
            printf("Fin de partie : C1 a gagné.\n");
            break;
          }
          if (statut == 'X') {
            printf("Erreur ou déconnexion C1.\n");
            nb_coups1 = 0;
          }
          if (statut == 'L') {
            printf("C1 a perdu tout ses coups.\n");
            // On continue.
          }
        }
      }

      // Fermeture du dialogue pour libérer le client
      close(socketDialogue1);
      close(socketDialogue2);
    }

    // Etape 9 : Fermeture de la socket d'écoute (Jamais atteint dans ce code
    // infini)
    close(socketEcoute);
    return EXIT_SUCCESS;
  }
}