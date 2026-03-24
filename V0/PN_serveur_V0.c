/*
SAE Sockets
Version : V0 - Serveur

Auteur :
  - AMEDRO Louis (TPC)
  - CIUFFA Enzo (TPC)
  - HERBAUX Jules (TPD)
  - MINNEBO Valentin (TPC)

Compilation : gcc PN_serveur_V0.c -o PN_serveur_V0
Execution : ./PN_serveur_V0 <mot>
Exemple : ./PN_serveur_V0 pomme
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

void traiter_partie(int socketDialogue, const char* mot_mystere) {
  // Gère une partie complète avec un client connecté.
  char messageRecu[LG_MESSAGE];
  char lettre;
  char lettres_entrees[LG_MESSAGE];
  int lus;
  int nb_coups = 6;  // Compteur de vies géré par le serveur

  // Initialisation
  memset(lettres_entrees, 0, LG_MESSAGE);

  // 1. Envoi de la taille du mot
  char tailleStr[32];
  snprintf(tailleStr, sizeof(tailleStr), "%ld", strlen(mot_mystere));
  if (send(socketDialogue, tailleStr, strlen(tailleStr), 0) < 0) {
    perror("ERREUR send taille");
    return;
  }

  // 2. Boucle de jeu
  while (1) {
    memset(messageRecu, 0, LG_MESSAGE);
    lus = recv(socketDialogue, messageRecu, LG_MESSAGE, 0);

    // Si le client se déconnecte
    if (lus <= 0) {
      printf("Fin de partie (client déconnecté).\n");
      break;
    }

    // Récupération de la lettre envoyée par le client
    lettre = messageRecu[0];
    char reponse[LG_MESSAGE];
    memset(reponse, 0, LG_MESSAGE);
    char statut_jeu = 'C';  // Par défaut : Continue

    // Cas 1 : Lettre déjà jouée
    if (strchr(lettres_entrees, lettre) != NULL) {
      // "U" + statut
      sprintf(reponse, "U%c", statut_jeu);
      send(socketDialogue, reponse, strlen(reponse), 0);
    } else {
      // Mémorisation
      strncat(lettres_entrees, &lettre, 1);

      // Cas 2 : Lettre absente
      if (strchr(mot_mystere, lettre) == NULL) {
        nb_coups--;  // Une vie en moins

        // Vérification Défaite
        if (nb_coups <= 0) {
          statut_jeu = 'L';  // Lose
          // Envoi : N + mot_mystere + L
          // Ex: NtotoL
          snprintf(reponse, LG_MESSAGE, "N%s%c", mot_mystere, statut_jeu);
        } else {
          statut_jeu = 'C';  // Continue
          sprintf(reponse, "N%c", statut_jeu);
        }
        send(socketDialogue, reponse, strlen(reponse), 0);
      }

      // Cas 3 : Lettre présente
      else {
        // Construction du masque (ex: "Y-e---e-")
        reponse[0] = 'Y';
        int idx = 1;
        int lettres_trouvees_count = 0;

        // On recalcule le masque entier pour vérifier la victoire
        for (int k = 0; k < strlen(mot_mystere); k++) {
          // Si la lettre du mot est dans les lettres jouées
          if (strchr(lettres_entrees, mot_mystere[k]) != NULL) {
            reponse[idx++] = mot_mystere[k];
            lettres_trouvees_count++;
          } else {
            reponse[idx++] = '-';
          }
        }

        // Vérification Victoire OU Continuer la partie
        if (lettres_trouvees_count == strlen(mot_mystere)) {
          statut_jeu = 'W';  // Win
        } else {
          statut_jeu = 'C';  // Continue
        }

        // Ajout du suffixe
        reponse[idx] = statut_jeu;
        reponse[idx + 1] = '\0';

        send(socketDialogue, reponse, strlen(reponse), 0);
      }
    }

    // Si la partie est finie (Win ou Lose), on sort de la boucle de jeu
    if (statut_jeu == 'W' || statut_jeu == 'L') {
      printf("Partie terminée pour ce client (Resultat: %c).\n", statut_jeu);
      break;
    }
  }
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

    int socketEcoute;  // Descripteur de la socket d'écoute
    struct sockaddr_in
        pointDeRencontreLocal;  // Structure pour l'adresse locale (serveur)
    socklen_t longueurAdresse;

    int socketDialogue;  // Descripteur de la socket de dialogue (acceptée)
    struct sockaddr_in pointDeRencontreDistant;  // Adresse du client connecté
    char messageRecu[LG_MESSAGE];                // Buffer pour le message reçu
    int lus;                                     // Nombre d'octets écrits/lus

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
      printf("--- Attente d'une nouvelle demande (Ctrl-C pour arrêter) ---\n");

      // Attente et acceptation d'une demande de connexion (Accept) (Appel
      // bloquant jusqu'à connexion client)

      longueurAdresse = sizeof(pointDeRencontreDistant);
      socketDialogue =
          accept(socketEcoute, (struct sockaddr*)&pointDeRencontreDistant,
                 &longueurAdresse);

      // Verification accepte :
      if (socketDialogue < 0) {
        perror("ERREUR d'acceptation");
        close(socketEcoute);
        exit(EXIT_FAILURE);
      }

      printf("Connexion acceptée ! (Client : %s)\n",
             inet_ntoa(pointDeRencontreDistant.sin_addr));
      printf("\nstart %ld\n", strlen(mot_mystere));

      // Lorsque connexion acceptée : initialisation variables de la partie

      traiter_partie(socketDialogue, mot_mystere);

      // Fermeture du dialogue pour libérer le client
      close(socketDialogue);
    }

    // Etape 9 : Fermeture de la socket d'écoute (Jamais atteint dans ce code
    // infini)
    close(socketEcoute);
    return EXIT_SUCCESS;
  }
}