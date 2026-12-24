# MiniShell

## 1. Présentation du projet

MiniShell est une application de type Shell développée en langage C avec la bibliothèque GTK 3.

Elle permet à l'utilisateur d'exécuter différentes commandes pour gérer les fichiers et les dossiers à travers une interface graphique simple et interactive.

## 2. Technologies utilisées

- **Langage de programmation :** C
- **Interface graphique :** GTK 3
- **Bibliothèque complémentaire :** GLib
- **Système :** Linux

## 3. Fonctionnalités principales

L'application propose plusieurs fonctionnalités :

- Afficher le répertoire courant.
- Afficher le nom de l'utilisateur.
- Changer de répertoire.
- Lister les fichiers et les dossiers.
- Afficher les permissions des fichiers.
- Créer et supprimer des dossiers.
- Créer et supprimer des fichiers.
- Écrire et afficher le contenu des fichiers.
- Copier, déplacer et renommer des fichiers.
- Afficher les informations d'un fichier.
- Rechercher un fichier par son nom.
- Afficher la date et l'heure.
- Consulter l'historique des commandes.
- Effacer la zone d'affichage.

## 4. Liste des commandes disponibles

| Commande | Description |
|---|---|
| `positionM` | Afficher le répertoire courant |
| `utilisateurM` | Afficher l'utilisateur |
| `changerDM <chemin>` | Changer de répertoire |
| `listeM` | Lister les fichiers |
| `listeM -p` | Lister les fichiers avec permissions |
| `ajouterM <dossier>` | Créer un dossier |
| `supprimerDM <dossier>` | Supprimer un dossier vide |
| `creerFM <fichier>` | Créer un fichier |
| `ecrireFM <fichier> <texte>` | Ajouter du texte |
| `afficherFM <fichier>` | Afficher le contenu |
| `infoFM <fichier>` | Afficher les informations |
| `supprimerFM <fichier>` | Supprimer un fichier |
| `copierFM <source> <destination>` | Copier un fichier |
| `deplacerFM <source> <destination>` | Déplacer ou renommer |
| `chercherM <nom>` | Rechercher un fichier |
| `dateM` | Afficher la date et l'heure |
| `historiqueM` | Afficher l'historique |
| `effacerM` | Effacer l'écran |
| `aideM` | Afficher l'aide |
| `exit` | Fermer l'application |

## 5. Interface graphique

L'interface graphique contient :

- Une fenêtre principale avec le titre MiniShell.
- Une zone d'affichage des résultats.
- Une zone de saisie des commandes.
- Un bouton **Exécuter** pour lancer une commande.
- Un bouton **Effacer** pour vider l'affichage.
- Un historique accessible avec les flèches haut et bas du clavier.
- Un thème sombre avec des couleurs différentes pour les commandes, les erreurs et les messages de réussite.

## 6. Organisation du projet

```text
MiniShell/
│
├── src/
│   └── main.c
│
└── README.md
```

## 7. Installation et compilation

### Prérequis

Il faut avoir GCC et GTK 3 installés sur le système.

Sur Ubuntu ou Debian :

```bash
sudo apt update
sudo apt install build-essential libgtk-3-dev
```

### Compilation

Depuis le répertoire principal du projet :

```bash
gcc src/main.c -o MiniShell $(pkg-config --cflags --libs gtk+-3.0)
```

### Exécution

```bash
./MiniShell
```

## 8. Gestion des erreurs

MiniShell intègre plusieurs mécanismes de gestion des erreurs :

- Vérification du nombre d'arguments des commandes.
- Affichage des messages d'erreur en rouge.
- Affichage des messages de réussite en vert.
- Confirmation avant le remplacement d'un fichier existant.
- Vérification des permissions et de l'existence des fichiers.
- Protection contre l'affichage des fichiers de plus de 1 Mo.

## 9. Conclusion

Ce projet MiniShell permet de comprendre le fonctionnement des commandes d'un Shell et la gestion des fichiers et des répertoires en langage C.

Il permet également de mettre en pratique la programmation système, la manipulation des fichiers, la gestion des événements et la création d'interfaces graphiques avec GTK 3.
