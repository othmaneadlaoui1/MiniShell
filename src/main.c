#include <gtk/gtk.h>     // interface graphique (et GLib : fonctions g_...)
#include <stdio.h>       // fichiers : fopen, fread, fwrite, rename
#include <string.h>      // texte : strcmp, strstr, strerror
#include <unistd.h>      // systeme : getcwd, chdir, unlink, rmdir
#include <sys/types.h>   // types du systeme (mode_t, uid_t)
#include <sys/stat.h>    // stat, lstat, mkdir, permissions
#include <pwd.h>         // getpwuid : nom de l'utilisateur
#include <dirent.h>      // opendir, readdir : lire un dossier
#include <errno.h>       // errno : la cause de la derniere erreur
#include <stdarg.h>      // fonctions avec un nombre variable d'arguments
#include <time.h>        // localtime, strftime : dates

#define TAILLE_MAX_AFFICHAGE (1024 * 1024)   // 1 Mo maximum pour afficherFM

// Cette structure garde les elements de l'interface et l'historique.
typedef struct {
    GtkWidget *fenetre;
    GtkWidget *barreTitre;
    GtkWidget *zoneTexte;
    GtkWidget *champCommande;
    GtkWidget *prompt;          // nom du dossier affiche avant le champ
    GPtrArray *historique;      // liste des commandes deja tapees
    guint positionHistorique;   // ou on est avec les fleches
} InterfaceMiniShell;

/* ===================== AFFICHAGE ===================== */

// Ecrit un texte avec un style (tag) puis descend en bas de la zone.
static void ecrire(InterfaceMiniShell *interface, const char *tag,
                   const char *texte)
{
    GtkTextView *vue = GTK_TEXT_VIEW(interface->zoneTexte);
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(vue);
    GtkTextIter fin;

    // GTK accepte seulement l'UTF-8 : on remplace les octets invalides.
    char *propre = g_utf8_make_valid(texte, -1);

    gtk_text_buffer_get_end_iter(buffer, &fin);
    gtk_text_buffer_insert_with_tags_by_name(buffer, &fin, propre, -1,
                                             tag, NULL);

    // La marque "fin" reste toujours a la fin, meme apres un clic.
    gtk_text_view_scroll_mark_onscreen(
        vue, gtk_text_buffer_get_mark(buffer, "fin"));
    g_free(propre);
}

// Affiche un resultat normal (s'utilise comme printf).
static void ajouterTexte(InterfaceMiniShell *interface,
                         const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    char *texte = g_strdup_vprintf(format, arguments);
    va_end(arguments);

    ecrire(interface, "normal", texte);
    g_free(texte);
}

// Affiche un message d'erreur en rouge.
static void ajouterErreur(InterfaceMiniShell *interface,
                          const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    char *texte = g_strdup_vprintf(format, arguments);
    va_end(arguments);

    ecrire(interface, "erreur", texte);
    g_free(texte);
}

// Affiche un message de reussite en vert.
static void ajouterSucces(InterfaceMiniShell *interface,
                          const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    char *texte = g_strdup_vprintf(format, arguments);
    va_end(arguments);

    ecrire(interface, "succes", texte);
    g_free(texte);
}

// Met a jour le dossier affiche dans le titre et dans le prompt.
static void actualiserPrompt(InterfaceMiniShell *interface)
{
    char *dossier = g_get_current_dir();
    char *nom = g_path_get_basename(dossier);   // dernier nom du chemin
    char *texte = g_strdup_printf("%s $", nom);
    char *texteValide = g_utf8_make_valid(texte, -1);
    char *dossierValide = g_utf8_make_valid(dossier, -1);

    gtk_label_set_text(GTK_LABEL(interface->prompt), texteValide);
    gtk_header_bar_set_subtitle(GTK_HEADER_BAR(interface->barreTitre),
                                dossierValide);

    g_free(dossier);
    g_free(nom);
    g_free(texte);
    g_free(texteValide);
    g_free(dossierValide);
}

// Ouvre une petite fenetre Oui/Non avant d'ecraser un fichier.
static gboolean confirmerEcrasement(InterfaceMiniShell *interface,
                                    const char *chemin)
{
    GtkWidget *dialogue = gtk_message_dialog_new(
        GTK_WINDOW(interface->fenetre), GTK_DIALOG_MODAL,
        GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO,
        "%s existe deja. Voulez-vous le remplacer ?", chemin);

    int reponse = gtk_dialog_run(GTK_DIALOG(dialogue));
    gtk_widget_destroy(dialogue);
    return reponse == GTK_RESPONSE_YES;
}

/* ===================== COMMANDES ===================== */

// Transforme les permissions en texte, par exemple -rwxr-xr-x.
static void afficherPermissions(mode_t mode, char permissions[11])
{
    const char *lettres = "rwxrwxrwx";
    const mode_t bits[9] = {S_IRUSR, S_IWUSR, S_IXUSR,
                            S_IRGRP, S_IWGRP, S_IXGRP,
                            S_IROTH, S_IWOTH, S_IXOTH};

    permissions[0] = S_ISDIR(mode) ? 'd' : S_ISLNK(mode) ? 'l' : '-';

    // On teste les 9 droits un par un.
    for (int i = 0; i < 9; i++) {
        permissions[i + 1] = (mode & bits[i]) ? lettres[i] : '-';
    }
    permissions[10] = '\0';
}

// Affiche les fichiers visibles du dossier courant.
static void afficherListe(InterfaceMiniShell *interface, int avecPermissions)
{
    DIR *dossier = opendir(".");
    if (dossier == NULL) {
        ajouterErreur(interface, "listeM : %s\n", strerror(errno));
        return;
    }

    struct dirent *element;
    while ((element = readdir(dossier)) != NULL) {
        if (element->d_name[0] == '.') {
            continue;   // les noms qui commencent par un point sont caches
        }

        if (avecPermissions) {
            struct stat infos;
            char permissions[11];

            if (lstat(element->d_name, &infos) == -1) {
                ajouterErreur(interface, "lstat : %s\n", strerror(errno));
                continue;
            }
            afficherPermissions(infos.st_mode, permissions);
            ajouterTexte(interface, "%s  %s\n", permissions, element->d_name);
        } else {
            ajouterTexte(interface, "%s  ", element->d_name);
        }
    }

    if (!avecPermissions) {
        ajouterTexte(interface, "\n");
    }
    closedir(dossier);
}

// Affiche le contenu d'un fichier texte.
static void afficherFichier(InterfaceMiniShell *interface, const char *chemin)
{
    struct stat infos;
    char *contenu = NULL;
    gsize taille = 0;
    GError *erreur = NULL;

    if (stat(chemin, &infos) == -1) {
        ajouterErreur(interface, "afficherFM : %s\n", strerror(errno));
        return;
    }
    if (!S_ISREG(infos.st_mode) || infos.st_size > TAILLE_MAX_AFFICHAGE) {
        ajouterErreur(interface,
                      "afficherFM : pas un fichier normal, ou plus de 1 Mo.\n");
        return;
    }
    // g_file_get_contents lit tout le fichier en une seule fois.
    if (!g_file_get_contents(chemin, &contenu, &taille, &erreur)) {
        ajouterErreur(interface, "afficherFM : %s\n", erreur->message);
        g_clear_error(&erreur);
        return;
    }

    // Un fichier binaire n'est pas un texte UTF-8 valide.
    if (!g_utf8_validate(contenu, taille, NULL)) {
        ajouterErreur(interface,
                      "afficherFM : fichier binaire ou non UTF-8.\n");
    } else {
        ajouterTexte(interface, "%s", contenu);
        if (taille > 0 && contenu[taille - 1] != '\n') {
            ajouterTexte(interface, "\n");
        }
    }
    g_free(contenu);
}

// Copie le contenu d'un fichier vers un autre fichier.
static void copierFichier(InterfaceMiniShell *interface,
                          const char *source, const char *destination)
{
    struct stat infosSource, infosDestination;

    if (stat(source, &infosSource) == -1) {
        ajouterErreur(interface, "copierFM : %s\n", strerror(errno));
        return;
    }
    if (!S_ISREG(infosSource.st_mode)) {
        ajouterErreur(interface, "copierFM : la source n'est pas un fichier.\n");
        return;
    }

    if (stat(destination, &infosDestination) == 0) {
        // Meme fichier : on refuse, sinon la source serait effacee.
        if (infosSource.st_ino == infosDestination.st_ino &&
            infosSource.st_dev == infosDestination.st_dev) {
            ajouterErreur(interface,
                          "copierFM : source et destination identiques.\n");
            return;
        }
        if (!confirmerEcrasement(interface, destination)) {
            ajouterTexte(interface, "Copie annulee.\n");
            return;
        }
    }

    FILE *entree = fopen(source, "rb");
    if (entree == NULL) {
        ajouterErreur(interface, "copierFM : %s\n", strerror(errno));
        return;
    }
    FILE *sortie = fopen(destination, "wb");
    if (sortie == NULL) {
        ajouterErreur(interface, "copierFM : %s\n", strerror(errno));
        fclose(entree);
        return;
    }

    char buffer[4096];
    size_t lu;
    int echec = 0;

    // On copie bloc par bloc jusqu'a la fin de la source.
    while ((lu = fread(buffer, 1, sizeof buffer, entree)) > 0) {
        if (fwrite(buffer, 1, lu, sortie) != lu) {
            echec = 1;
            break;
        }
    }
    if (ferror(entree)) echec = 1;
    fclose(entree);
    if (fclose(sortie) != 0) echec = 1;   // le disque peut etre plein

    if (echec) {
        ajouterErreur(interface, "copierFM : la copie a echoue.\n");
    } else {
        ajouterSucces(interface, "Fichier copie.\n");
    }
}

// Deplace ou renomme, avec confirmation si la destination existe.
static void deplacerFichier(InterfaceMiniShell *interface,
                            const char *source, const char *destination)
{
    struct stat infosSource, infosDestination;

    if (lstat(source, &infosSource) == -1) {
        ajouterErreur(interface, "deplacerFM : %s\n", strerror(errno));
    } else if (lstat(destination, &infosDestination) == 0 &&
               !confirmerEcrasement(interface, destination)) {
        ajouterTexte(interface, "Deplacement annule.\n");
    } else if (rename(source, destination) == -1) {
        ajouterErreur(interface, "deplacerFM : %s\n", strerror(errno));
    } else {
        ajouterSucces(interface, "Fichier deplace ou renomme.\n");
    }
}

// Ajoute une ligne de texte a la fin d'un fichier.
static void ecrireFichier(InterfaceMiniShell *interface,
                          const char *chemin, char **mots)
{
    FILE *fichier = fopen(chemin, "a");   // "a" = ajouter a la fin
    if (fichier == NULL) {
        ajouterErreur(interface, "ecrireFM : %s\n", strerror(errno));
        return;
    }

    char *texte = g_strjoinv(" ", mots);  // recolle les mots avec des espaces
    int echec = fprintf(fichier, "%s\n", texte) < 0;
    if (fclose(fichier) != 0) echec = 1;

    if (echec) {
        ajouterErreur(interface, "ecrireFM : erreur d'ecriture.\n");
    } else {
        ajouterSucces(interface, "Texte ajoute dans %s\n", chemin);
    }
    g_free(texte);
}

// Affiche le type, la taille, les permissions et la date d'un fichier.
static void afficherInfos(InterfaceMiniShell *interface, const char *chemin)
{
    struct stat infos;
    char permissions[11];
    char date[64];

    if (lstat(chemin, &infos) == -1) {
        ajouterErreur(interface, "infoFM : %s\n", strerror(errno));
        return;
    }

    afficherPermissions(infos.st_mode, permissions);
    strftime(date, sizeof date, "%d/%m/%Y %H:%M",
             localtime(&infos.st_mtime));

    ajouterTexte(interface,
                 "Type         : %s\n"
                 "Taille       : %lld octets\n"
                 "Permissions  : %s\n"
                 "Modifie le   : %s\n",
                 S_ISDIR(infos.st_mode) ? "dossier" :
                 S_ISLNK(infos.st_mode) ? "lien" : "fichier",
                 (long long)infos.st_size, permissions, date);
}

// Cherche les noms qui contiennent un mot dans le dossier courant.
static void chercher(InterfaceMiniShell *interface, const char *nom)
{
    DIR *dossier = opendir(".");
    if (dossier == NULL) {
        ajouterErreur(interface, "chercherM : %s\n", strerror(errno));
        return;
    }

    struct dirent *element;
    int trouves = 0;

    while ((element = readdir(dossier)) != NULL) {
        // strstr cherche "nom" a l'interieur du nom du fichier.
        if (element->d_name[0] != '.' && strstr(element->d_name, nom)) {
            ajouterTexte(interface, "%s\n", element->d_name);
            trouves++;
        }
    }
    closedir(dossier);
    ajouterTexte(interface, "%d resultat(s).\n", trouves);
}

// Une ligne par commande : nom, arguments, explication.
static const char *AIDE[][3] = {
    {"positionM", "", "Afficher le dossier courant"},
    {"utilisateurM", "", "Afficher l'utilisateur"},
    {"changerDM", "<chemin>", "Changer de dossier"},
    {"listeM", "[-p]", "Lister les fichiers (-p : permissions)"},
    {"ajouterM", "<dossier>", "Creer un dossier"},
    {"supprimerDM", "<dossier>", "Supprimer un dossier vide"},
    {"creerFM", "<fichier>", "Creer un fichier vide"},
    {"ecrireFM", "<fichier> <texte>", "Ajouter du texte"},
    {"afficherFM", "<fichier>", "Afficher le contenu"},
    {"infoFM", "<fichier>", "Informations sur un fichier"},
    {"supprimerFM", "<fichier>", "Supprimer un fichier"},
    {"copierFM", "<source> <destination>", "Copier un fichier"},
    {"deplacerFM", "<source> <destination>", "Deplacer ou renommer"},
    {"chercherM", "<nom>", "Chercher dans le dossier courant"},
    {"dateM", "", "Afficher la date et l'heure"},
    {"historiqueM", "", "Afficher les commandes tapees"},
    {"effacerM", "", "Effacer l'ecran"},
    {"aideM", "[commande]", "Afficher l'aide"},
    {"exit", "", "Fermer MiniShell"},
};

// Affiche toute l'aide, ou seulement celle d'une commande.
static void afficherAide(InterfaceMiniShell *interface, const char *commande)
{
    int trouve = 0;

    for (guint i = 0; i < G_N_ELEMENTS(AIDE); i++) {
        if (commande == NULL || strcmp(commande, AIDE[i][0]) == 0) {
            ajouterTexte(interface, "  %-12s %-24s %s\n",
                         AIDE[i][0], AIDE[i][1], AIDE[i][2]);
            trouve = 1;
        }
    }
    if (!trouve) {
        ajouterErreur(interface, "Aucune aide pour : %s\n", commande);
    }
}

// Efface le contenu de la zone de resultat.
static void effacerEcran(InterfaceMiniShell *interface)
{
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(
        GTK_TEXT_VIEW(interface->zoneTexte));
    gtk_text_buffer_set_text(buffer, "", -1);
}

// Verifie le nombre de mots et affiche l'usage s'il est faux.
static gboolean verifier(InterfaceMiniShell *interface, int nombre,
                         int attendu, const char *usage)
{
    if (nombre != attendu) {
        ajouterErreur(interface, "Usage : %s\n", usage);
        return FALSE;
    }
    return TRUE;
}

// Decoupe la ligne en mots, reconnait la commande et l'execute.
static void executerCommande(InterfaceMiniShell *interface, const char *ligne)
{
    int n = 0;
    char **mots = NULL;
    GError *erreur = NULL;

    // g_shell_parse_argv comprend les guillemets : "mon fichier.txt".
    if (!g_shell_parse_argv(ligne, &n, &mots, &erreur)) {
        if (!g_error_matches(erreur, G_SHELL_ERROR,
                             G_SHELL_ERROR_EMPTY_STRING)) {
            ajouterErreur(interface, "Erreur : guillemet non ferme.\n");
        }
        g_clear_error(&erreur);
        return;
    }

    const char *cmd = mots[0];

    if (strcmp(cmd, "positionM") == 0) {
        if (verifier(interface, n, 1, "positionM")) {
            char *dossier = g_get_current_dir();
            ajouterTexte(interface, "%s\n", dossier);
            g_free(dossier);
        }
    } else if (strcmp(cmd, "utilisateurM") == 0) {
        if (verifier(interface, n, 1, "utilisateurM")) {
            struct passwd *u = getpwuid(getuid());
            if (u != NULL) ajouterTexte(interface, "%s\n", u->pw_name);
            else ajouterErreur(interface, "Utilisateur introuvable.\n");
        }
    } else if (strcmp(cmd, "changerDM") == 0) {
        if (verifier(interface, n, 2, "changerDM <chemin>")) {
            if (chdir(mots[1]) == -1)
                ajouterErreur(interface, "changerDM : %s\n", strerror(errno));
            else
                actualiserPrompt(interface);
        }
    } else if (strcmp(cmd, "listeM") == 0) {
        if (n == 1) afficherListe(interface, 0);
        else if (n == 2 && strcmp(mots[1], "-p") == 0)
            afficherListe(interface, 1);
        else ajouterErreur(interface, "Usage : listeM [-p]\n");
    } else if (strcmp(cmd, "ajouterM") == 0) {
        if (verifier(interface, n, 2, "ajouterM <dossier>")) {
            if (mkdir(mots[1], 0755) == -1)
                ajouterErreur(interface, "ajouterM : %s\n", strerror(errno));
            else
                ajouterSucces(interface, "Dossier cree : %s\n", mots[1]);
        }
    } else if (strcmp(cmd, "supprimerDM") == 0) {
        if (verifier(interface, n, 2, "supprimerDM <dossier>")) {
            // rmdir supprime seulement un dossier vide.
            if (rmdir(mots[1]) == -1)
                ajouterErreur(interface, "supprimerDM : %s\n",
                              strerror(errno));
            else
                ajouterSucces(interface, "Dossier supprime : %s\n", mots[1]);
        }
    } else if (strcmp(cmd, "creerFM") == 0) {
        if (verifier(interface, n, 2, "creerFM <fichier>")) {
            FILE *f = fopen(mots[1], "ab");   // ne vide pas un fichier existant
            if (f == NULL) {
                ajouterErreur(interface, "creerFM : %s\n", strerror(errno));
            } else {
                fclose(f);
                ajouterSucces(interface, "Fichier pret : %s\n", mots[1]);
            }
        }
    } else if (strcmp(cmd, "ecrireFM") == 0) {
        if (n >= 3) ecrireFichier(interface, mots[1], &mots[2]);
        else ajouterErreur(interface, "Usage : ecrireFM <fichier> <texte>\n");
    } else if (strcmp(cmd, "afficherFM") == 0) {
        if (verifier(interface, n, 2, "afficherFM <fichier>"))
            afficherFichier(interface, mots[1]);
    } else if (strcmp(cmd, "infoFM") == 0) {
        if (verifier(interface, n, 2, "infoFM <fichier>"))
            afficherInfos(interface, mots[1]);
    } else if (strcmp(cmd, "supprimerFM") == 0) {
        if (verifier(interface, n, 2, "supprimerFM <fichier>")) {
            if (unlink(mots[1]) == -1)
                ajouterErreur(interface, "supprimerFM : %s\n",
                              strerror(errno));
            else
                ajouterSucces(interface, "Fichier supprime : %s\n", mots[1]);
        }
    } else if (strcmp(cmd, "copierFM") == 0) {
        if (verifier(interface, n, 3, "copierFM <source> <destination>"))
            copierFichier(interface, mots[1], mots[2]);
    } else if (strcmp(cmd, "deplacerFM") == 0) {
        if (verifier(interface, n, 3, "deplacerFM <source> <destination>"))
            deplacerFichier(interface, mots[1], mots[2]);
    } else if (strcmp(cmd, "chercherM") == 0) {
        if (verifier(interface, n, 2, "chercherM <nom>"))
            chercher(interface, mots[1]);
    } else if (strcmp(cmd, "dateM") == 0) {
        if (verifier(interface, n, 1, "dateM")) {
            GDateTime *maintenant = g_date_time_new_now_local();
            char *texte = g_date_time_format(maintenant, "%d/%m/%Y %H:%M:%S");
            ajouterTexte(interface, "%s\n", texte);
            g_free(texte);
            g_date_time_unref(maintenant);
        }
    } else if (strcmp(cmd, "historiqueM") == 0) {
        if (verifier(interface, n, 1, "historiqueM")) {
            for (guint i = 0; i < interface->historique->len; i++) {
                ajouterTexte(interface, "%3u  %s\n", i + 1, (const char *)
                             g_ptr_array_index(interface->historique, i));
            }
        }
    } else if (strcmp(cmd, "effacerM") == 0) {
        if (verifier(interface, n, 1, "effacerM"))
            effacerEcran(interface);
    } else if (strcmp(cmd, "aideM") == 0) {
        if (n <= 2) afficherAide(interface, n == 2 ? mots[1] : NULL);
        else ajouterErreur(interface, "Usage : aideM [commande]\n");
    } else if (strcmp(cmd, "exit") == 0) {
        if (verifier(interface, n, 1, "exit"))
            gtk_main_quit();
    } else {
        ajouterErreur(interface,
                      "Commande inconnue : %s (tapez aideM)\n", cmd);
    }

    g_strfreev(mots);   // libere la memoire de tous les mots
}

/* ===================== EVENEMENTS ===================== */

// Se lance quand on appuie sur Entree.
static void quandEnter(GtkEntry *champ, gpointer donnees)
{
    InterfaceMiniShell *interface = donnees;
    // On fait une copie car le champ sera vide ensuite.
    char *ligne = g_strdup(gtk_entry_get_text(champ));
    gtk_entry_set_text(champ, "");

    if (ligne[0] != '\0') {
        g_ptr_array_add(interface->historique, g_strdup(ligne));
        interface->positionHistorique = interface->historique->len;

        ecrire(interface, "prompt",
               gtk_label_get_text(GTK_LABEL(interface->prompt)));
        ajouterTexte(interface, " ");
        ecrire(interface, "commande", ligne);
        ajouterTexte(interface, "\n");
        executerCommande(interface, ligne);
    }

    g_free(ligne);
    gtk_widget_grab_focus(GTK_WIDGET(champ));   // le curseur revient
}

// Les fleches haut et bas parcourent l'historique.
static gboolean quandTouche(GtkWidget *champ, GdkEventKey *touche,
                            gpointer donnees)
{
    InterfaceMiniShell *interface = donnees;
    guint total = interface->historique->len;

    if (touche->keyval == GDK_KEY_Up) {
        if (interface->positionHistorique > 0)
            interface->positionHistorique--;
    } else if (touche->keyval == GDK_KEY_Down) {
        if (interface->positionHistorique < total)
            interface->positionHistorique++;
    } else {
        return FALSE;   // les autres touches fonctionnent normalement
    }

    const char *texte = "";
    if (interface->positionHistorique < total)
        texte = g_ptr_array_index(interface->historique,
                                  interface->positionHistorique);

    gtk_entry_set_text(GTK_ENTRY(champ), texte);
    gtk_editable_set_position(GTK_EDITABLE(champ), -1);   // curseur a la fin
    return TRUE;   // la touche est deja traitee
}

// Le bouton Executer fait la meme chose que la touche Entree.
static void quandCliquer(GtkButton *bouton, gpointer donnees)
{
    (void)bouton;
    InterfaceMiniShell *interface = donnees;
    quandEnter(GTK_ENTRY(interface->champCommande), donnees);
}

// Le bouton Effacer vide l'ecran.
static void quandEffacer(GtkButton *bouton, gpointer donnees)
{
    (void)bouton;
    InterfaceMiniShell *interface = donnees;
    effacerEcran(interface);
    gtk_widget_grab_focus(interface->champCommande);
}

/* ===================== INTERFACE ===================== */

// Applique le theme sombre avec du CSS.
static void appliquerCouleurs(void)
{
    GtkCssProvider *style = gtk_css_provider_new();
    const char *css =
        "window { background-color: #222a35; color: #e3e8ef; }"
        "headerbar { background: #1a212a; color: #e3e8ef;"
        "  border-color: #3a4656; box-shadow: none; }"
        "textview, textview text { background-color: #1a212a;"
        "  color: #e3e8ef; font-family: monospace; font-size: 14px; }"
        "scrolledwindow { border: 1px solid #3a4656; }"
        "entry { background: #1a212a; color: #ffd580; caret-color: #ffd580;"
        "  border: 1px solid #3a4656; border-radius: 8px; padding: 8px;"
        "  font-family: monospace; }"
        "entry:focus { border-color: #6cb6ff; }"
        "button { background: #34404f; color: #e3e8ef; border: none;"
        "  border-radius: 8px; padding: 6px 16px; text-shadow: none; }"
        "button:hover { background: #42516a; }"
        "button.principal { background: #6cb6ff; color: #10161d; }"
        "label.prompt { color: #6cb6ff; font-family: monospace;"
        "  font-weight: bold; }";

    gtk_css_provider_load_from_data(style, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(style),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(style);
}

// Cree la fenetre et tous ses elements.
int main(int argc, char **argv)
{
    gtk_init(&argc, &argv);
    appliquerCouleurs();

    InterfaceMiniShell interface;
    interface.historique = g_ptr_array_new_with_free_func(g_free);
    interface.positionHistorique = 0;

    // La fenetre principale et sa barre de titre.
    interface.fenetre = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(interface.fenetre), 850, 580);

    interface.barreTitre = gtk_header_bar_new();
    gtk_header_bar_set_title(GTK_HEADER_BAR(interface.barreTitre),
                             "MiniShell");
    gtk_header_bar_set_show_close_button(
        GTK_HEADER_BAR(interface.barreTitre), TRUE);
    gtk_window_set_titlebar(GTK_WINDOW(interface.fenetre),
                            interface.barreTitre);

    GtkWidget *conteneur = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(conteneur), 12);
    gtk_container_add(GTK_CONTAINER(interface.fenetre), conteneur);

    // La zone des resultats, avec une barre de defilement.
    GtkWidget *defilement = gtk_scrolled_window_new(NULL, NULL);
    gtk_box_pack_start(GTK_BOX(conteneur), defilement, TRUE, TRUE, 0);

    interface.zoneTexte = gtk_text_view_new();
    GtkTextView *vue = GTK_TEXT_VIEW(interface.zoneTexte);
    gtk_text_view_set_editable(vue, FALSE);
    gtk_text_view_set_cursor_visible(vue, FALSE);
    gtk_text_view_set_wrap_mode(vue, GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(vue, 10);
    gtk_text_view_set_right_margin(vue, 10);
    gtk_container_add(GTK_CONTAINER(defilement), interface.zoneTexte);

    // Les styles (tags) de couleur du texte.
    GtkTextBuffer *buffer = gtk_text_view_get_buffer(vue);
    gtk_text_buffer_create_tag(buffer, "normal", NULL);
    gtk_text_buffer_create_tag(buffer, "erreur", "foreground", "#ff7b81", NULL);
    gtk_text_buffer_create_tag(buffer, "succes", "foreground", "#8fd694", NULL);
    gtk_text_buffer_create_tag(buffer, "prompt", "foreground", "#6cb6ff", NULL);
    gtk_text_buffer_create_tag(buffer, "commande",
                               "foreground", "#ffd580", NULL);

    // Une marque placee a la fin, utilisee pour le defilement.
    GtkTextIter fin;
    gtk_text_buffer_get_end_iter(buffer, &fin);
    gtk_text_buffer_create_mark(buffer, "fin", &fin, FALSE);

    // La ligne de saisie : prompt, champ et boutons.
    GtkWidget *rangee = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(conteneur), rangee, FALSE, FALSE, 0);

    interface.prompt = gtk_label_new("");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(interface.prompt), "prompt");
    interface.champCommande = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(interface.champCommande),
                                   "Ecrivez une commande ici...");

    GtkWidget *boutonExecuter = gtk_button_new_with_label("Executer");
    GtkWidget *boutonEffacer = gtk_button_new_with_label("Effacer");
    gtk_style_context_add_class(
        gtk_widget_get_style_context(boutonExecuter), "principal");

    gtk_box_pack_start(GTK_BOX(rangee), interface.prompt, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rangee), interface.champCommande,
                       TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(rangee), boutonExecuter, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(rangee), boutonEffacer, FALSE, FALSE, 0);

    // On relie chaque evenement a sa fonction.
    g_signal_connect(interface.champCommande, "activate",
                     G_CALLBACK(quandEnter), &interface);
    g_signal_connect(interface.champCommande, "key-press-event",
                     G_CALLBACK(quandTouche), &interface);
    g_signal_connect(boutonExecuter, "clicked",
                     G_CALLBACK(quandCliquer), &interface);
    g_signal_connect(boutonEffacer, "clicked",
                     G_CALLBACK(quandEffacer), &interface);
    g_signal_connect(interface.fenetre, "destroy",
                     G_CALLBACK(gtk_main_quit), NULL);

    actualiserPrompt(&interface);
    ajouterTexte(&interface, "Bienvenue dans MiniShell.\n"
                 "Ecrivez aideM pour afficher les commandes.\n\n");

    gtk_widget_show_all(interface.fenetre);
    gtk_widget_grab_focus(interface.champCommande);
    gtk_main();   // attend les actions de l'utilisateur

    g_ptr_array_free(interface.historique, TRUE);
    return 0;
}
