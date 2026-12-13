#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <pwd.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdarg.h>

#define NOMBRE_ARGUMENTS 10

// Cette structure garde les elements de l'interface.
typedef struct {
    GtkWidget *fenetre;
    GtkWidget *zoneTexte;
    GtkWidget *champCommande;
} InterfaceMiniShell;

// Cette fonction ajoute un texte dans la zone de resultat.
static void ajouterTexte(InterfaceMiniShell *interface,
                         const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);

    char *texte = g_strdup_vprintf(format, arguments);
    va_end(arguments);

    GtkTextBuffer *buffer =
        gtk_text_view_get_buffer(GTK_TEXT_VIEW(interface->zoneTexte));

    GtkTextIter fin;
    gtk_text_buffer_get_end_iter(buffer, &fin);
    gtk_text_buffer_insert(buffer, &fin, texte, -1);

    // Cette partie fait descendre la zone jusqu'au dernier texte.
    GtkTextMark *marque = gtk_text_buffer_get_insert(buffer);
    gtk_text_view_scroll_to_mark(
        GTK_TEXT_VIEW(interface->zoneTexte),
        marque,
        0.0,
        TRUE,
        0.0,
        1.0
    );

    g_free(texte);
}

// Cette fonction affiche la commande tapee en rouge.
static void afficherCommande(InterfaceMiniShell *interface,
                             const char *commande)
{
    GtkTextBuffer *buffer =
        gtk_text_view_get_buffer(GTK_TEXT_VIEW(interface->zoneTexte));

    GtkTextIter fin;
    gtk_text_buffer_get_end_iter(buffer, &fin);

    // Le prompt reste noir.
    gtk_text_buffer_insert(buffer, &fin, "minishell$ ", -1);

    // Le tag applique la couleur rouge a la commande.
    GtkTextTag *tagCommande = gtk_text_tag_table_lookup(
        gtk_text_buffer_get_tag_table(buffer),
        "commande"
    );

    if (tagCommande != NULL) {
        gtk_text_buffer_insert_with_tags(
            buffer, &fin, commande, -1, tagCommande, NULL
        );
    } else {
        gtk_text_buffer_insert(buffer, &fin, commande, -1);
    }

    gtk_text_buffer_insert(buffer, &fin, "\n", -1);

    // La zone descend jusqu'a la commande qui vient d'etre affichee.
    GtkTextMark *marque = gtk_text_buffer_get_insert(buffer);
    gtk_text_view_scroll_to_mark(
        GTK_TEXT_VIEW(interface->zoneTexte),
        marque,
        0.0,
        TRUE,
        0.0,
        1.0
    );
}

// Cette fonction transforme les permissions en texte, par exemple rwxr-xr-x.
static void afficherPermissions(mode_t mode, char permissions[11])
{
    if (S_ISDIR(mode))
        permissions[0] = 'd';
    else if (S_ISLNK(mode))
        permissions[0] = 'l';
    else
        permissions[0] = '-';

    permissions[1] = (mode & S_IRUSR) ? 'r' : '-';
    permissions[2] = (mode & S_IWUSR) ? 'w' : '-';
    permissions[3] = (mode & S_IXUSR) ? 'x' : '-';

    permissions[4] = (mode & S_IRGRP) ? 'r' : '-';
    permissions[5] = (mode & S_IWGRP) ? 'w' : '-';
    permissions[6] = (mode & S_IXGRP) ? 'x' : '-';

    permissions[7] = (mode & S_IROTH) ? 'r' : '-';
    permissions[8] = (mode & S_IWOTH) ? 'w' : '-';
    permissions[9] = (mode & S_IXOTH) ? 'x' : '-';

    permissions[10] = '\0';
}

// Cette fonction affiche les fichiers visibles du dossier courant.
static void afficherListe(InterfaceMiniShell *interface,
                          int avecPermissions)
{
    DIR *dossier = opendir(".");

    if (dossier == NULL) {
        ajouterTexte(interface, "listeM : %s\n", strerror(errno));
        return;
    }

    struct dirent *element;

    while ((element = readdir(dossier)) != NULL) {
        // Les noms qui commencent par un point sont caches.
        if (element->d_name[0] == '.') {
            continue;
        }

        if (avecPermissions) {
            struct stat infos;
            char permissions[11];

            if (lstat(element->d_name, &infos) == -1) {
                ajouterTexte(interface, "lstat : %s\n", strerror(errno));
                continue;
            }

            afficherPermissions(infos.st_mode, permissions);
            ajouterTexte(interface, "%s  %s\n",
                         permissions, element->d_name);
        } else {
            ajouterTexte(interface, "%s  ", element->d_name);
        }
    }

    if (!avecPermissions) {
        ajouterTexte(interface, "\n");
    }

    closedir(dossier);
}

// Cette fonction affiche la liste des commandes ou l'aide d'une commande.
static void afficherAide(InterfaceMiniShell *interface,
                         const char *commande)
{
    if (commande == NULL) {
        ajouterTexte(interface,
            "Commandes disponibles :\n"
            "  positionM                       Afficher le dossier courant\n"
            "  utilisateurM                    Afficher le nom de l'utilisateur\n"
            "  changerDM <chemin>               Changer de dossier\n"
            "  listeM                           Afficher les fichiers visibles\n"
            "  listeM -p                        Afficher fichiers et permissions\n"
            "  ajouterM <dossier>               Creer un dossier\n"
            "  creerFM <fichier>                Creer un fichier vide\n"
            "  afficherFM <fichier>             Afficher le contenu d'un fichier\n"
            "  supprimerFM <fichier>             Supprimer un fichier\n"
            "  copierFM <source> <destination>  Copier un fichier\n"
            "  deplacerFM <source> <destination> Deplacer ou renommer un fichier\n"
            "  aideM [commande]                 Afficher l'aide\n"
            "  exit                             Fermer MiniShell\n");
    } else if (strcmp(commande, "positionM") == 0) {
        ajouterTexte(interface,
                     "Usage : positionM\nAffiche le dossier courant.\n");
    } else if (strcmp(commande, "utilisateurM") == 0) {
        ajouterTexte(interface,
                     "Usage : utilisateurM\nAffiche l'utilisateur actuel.\n");
    } else if (strcmp(commande, "changerDM") == 0) {
        ajouterTexte(interface,
                     "Usage : changerDM <chemin>\nChange le dossier courant.\n");
    } else if (strcmp(commande, "listeM") == 0) {
        ajouterTexte(interface,
                     "Usage : listeM [-p]\n-p ajoute les permissions.\n");
    } else if (strcmp(commande, "ajouterM") == 0) {
        ajouterTexte(interface,
                     "Usage : ajouterM <dossier>\nCree un dossier.\n");
    } else if (strcmp(commande, "creerFM") == 0) {
        ajouterTexte(interface,
                     "Usage : creerFM <fichier>\nCree un fichier vide.\n");
    } else if (strcmp(commande, "afficherFM") == 0) {
        ajouterTexte(interface,
                     "Usage : afficherFM <fichier>\nAffiche le contenu du fichier.\n");
    } else if (strcmp(commande, "supprimerFM") == 0) {
        ajouterTexte(interface,
                     "Usage : supprimerFM <fichier>\nSupprime un fichier.\n");
    } else if (strcmp(commande, "copierFM") == 0) {
        ajouterTexte(interface,
                     "Usage : copierFM <source> <destination>\nCopie un fichier.\n");
    } else if (strcmp(commande, "deplacerFM") == 0) {
        ajouterTexte(interface,
                     "Usage : deplacerFM <source> <destination>\nDeplace ou renomme un fichier.\n");
    } else if (strcmp(commande, "aideM") == 0) {
        ajouterTexte(interface,
                     "Usage : aideM [commande]\nAffiche l'aide generale ou celle d'une commande.\n");
    } else if (strcmp(commande, "exit") == 0) {
        ajouterTexte(interface, "Usage : exit\nFerme MiniShell.\n");
    } else {
        ajouterTexte(interface, "Aucune aide pour : %s\n", commande);
    }
}

// Cette fonction lit un fichier et affiche son contenu.
static void afficherFichier(InterfaceMiniShell *interface,
                            const char *chemin)
{
    FILE *fichier = fopen(chemin, "r");

    if (fichier == NULL) {
        ajouterTexte(interface, "afficherFM : %s\n", strerror(errno));
        return;
    }

    char ligne[1024];

    while (fgets(ligne, sizeof ligne, fichier) != NULL) {
        ajouterTexte(interface, "%s", ligne);
    }

    if (ferror(fichier)) {
        ajouterTexte(interface, "Erreur de lecture : %s\n", strerror(errno));
    }

    fclose(fichier);
}

// Cette fonction copie le contenu d'un fichier vers un autre fichier.
static void copierFichier(InterfaceMiniShell *interface,
                          const char *source,
                          const char *destination)
{
    struct stat infosSource;
    struct stat infosDestination;

    if (stat(source, &infosSource) == -1) {
        ajouterTexte(interface, "copierFM : %s\n", strerror(errno));
        return;
    }

    // Cette verification evite d'effacer le fichier source.
    if (stat(destination, &infosDestination) == 0 &&
        infosSource.st_ino == infosDestination.st_ino &&
        infosSource.st_dev == infosDestination.st_dev) {
        ajouterTexte(interface,
                     "Erreur : source et destination sont le meme fichier.\n");
        return;
    }

    FILE *fichierSource = fopen(source, "rb");

    if (fichierSource == NULL) {
        ajouterTexte(interface, "copierFM : %s\n", strerror(errno));
        return;
    }

    FILE *fichierDestination = fopen(destination, "wb");

    if (fichierDestination == NULL) {
        ajouterTexte(interface, "copierFM : %s\n", strerror(errno));
        fclose(fichierSource);
        return;
    }

    char buffer[4096];
    size_t quantiteLue;
    int erreurEcriture = 0;

    while ((quantiteLue = fread(buffer, 1, sizeof buffer,
                                fichierSource)) > 0) {
        if (fwrite(buffer, 1, quantiteLue,
                   fichierDestination) != quantiteLue) {
            erreurEcriture = 1;
            break;
        }
    }

    if (ferror(fichierSource)) {
        ajouterTexte(interface, "Erreur de lecture : %s\n", strerror(errno));
    }

    if (erreurEcriture) {
        ajouterTexte(interface, "Erreur d'ecriture : %s\n", strerror(errno));
    }

    fclose(fichierSource);
    fclose(fichierDestination);
}

// Cette fonction reconnait la commande et ses arguments.
static void executerCommande(InterfaceMiniShell *interface,
                             const char *ligne)
{
    char *copieLigne = g_strdup(ligne);
    char *mots[NOMBRE_ARGUMENTS];
    int nombreMots = 0;
    int tropArguments = 0;

    // Les espaces et les tabulations separent les mots.
    char *mot = strtok(copieLigne, " \t");

    while (mot != NULL) {
        if (nombreMots >= NOMBRE_ARGUMENTS) {
            tropArguments = 1;
            break;
        }

        mots[nombreMots] = mot;
        nombreMots++;
        mot = strtok(NULL, " \t");
    }

    if (tropArguments) {
        ajouterTexte(interface, "Erreur : trop d'arguments.\n");
        g_free(copieLigne);
        return;
    }

    if (nombreMots == 0) {
        g_free(copieLigne);
        return;
    }

    // positionM affiche le chemin du dossier courant.
    if (strcmp(mots[0], "positionM") == 0) {
        char dossier[4096];

        if (nombreMots != 1) {
            ajouterTexte(interface, "Usage : positionM\n");
        } else if (getcwd(dossier, sizeof dossier) != NULL) {
            ajouterTexte(interface, "%s\n", dossier);
        } else {
            ajouterTexte(interface, "positionM : %s\n", strerror(errno));
        }
    }

    // utilisateurM affiche le nom de l'utilisateur actuel.
    else if (strcmp(mots[0], "utilisateurM") == 0) {
        struct passwd *utilisateur = getpwuid(getuid());

        if (utilisateur != NULL) {
            ajouterTexte(interface, "%s\n", utilisateur->pw_name);
        } else {
            ajouterTexte(interface,
                         "utilisateurM : utilisateur introuvable\n");
        }
    }

    // changerDM change le dossier courant.
    else if (strcmp(mots[0], "changerDM") == 0) {
        if (nombreMots != 2) {
            ajouterTexte(interface, "Usage : changerDM <chemin>\n");
        } else if (chdir(mots[1]) == -1) {
            ajouterTexte(interface, "changerDM : %s\n", strerror(errno));
        }
    }

    // listeM affiche les fichiers; -p ajoute les permissions.
    else if (strcmp(mots[0], "listeM") == 0) {
        if (nombreMots == 1) {
            afficherListe(interface, 0);
        } else if (nombreMots == 2 && strcmp(mots[1], "-p") == 0) {
            afficherListe(interface, 1);
        } else {
            ajouterTexte(interface, "Usage : listeM [-p]\n");
        }
    }

    // ajouterM cree un nouveau dossier.
    else if (strcmp(mots[0], "ajouterM") == 0) {
        if (nombreMots != 2) {
            ajouterTexte(interface, "Usage : ajouterM <dossier>\n");
        } else if (mkdir(mots[1], 0755) == -1) {
            ajouterTexte(interface, "ajouterM : %s\n", strerror(errno));
        } else {
            ajouterTexte(interface, "Dossier cree : %s\n", mots[1]);
        }
    }

    // creerFM cree un fichier vide sans effacer son contenu s'il existe.
    else if (strcmp(mots[0], "creerFM") == 0) {
        if (nombreMots != 2) {
            ajouterTexte(interface, "Usage : creerFM <fichier>\n");
        } else {
            FILE *fichier = fopen(mots[1], "ab");

            if (fichier == NULL) {
                ajouterTexte(interface, "creerFM : %s\n", strerror(errno));
            } else {
                fclose(fichier);
                ajouterTexte(interface, "Fichier pret : %s\n", mots[1]);
            }
        }
    }

    // afficherFM affiche le contenu d'un fichier.
    else if (strcmp(mots[0], "afficherFM") == 0) {
        if (nombreMots != 2) {
            ajouterTexte(interface, "Usage : afficherFM <fichier>\n");
        } else {
            afficherFichier(interface, mots[1]);
        }
    }

    // supprimerFM supprime un fichier.
    else if (strcmp(mots[0], "supprimerFM") == 0) {
        if (nombreMots != 2) {
            ajouterTexte(interface, "Usage : supprimerFM <fichier>\n");
        } else if (unlink(mots[1]) == -1) {
            ajouterTexte(interface, "supprimerFM : %s\n", strerror(errno));
        } else {
            ajouterTexte(interface, "Fichier supprime : %s\n", mots[1]);
        }
    }

    // copierFM copie un fichier.
    else if (strcmp(mots[0], "copierFM") == 0) {
        if (nombreMots != 3) {
            ajouterTexte(interface,
                         "Usage : copierFM <source> <destination>\n");
        } else {
            copierFichier(interface, mots[1], mots[2]);
        }
    }

    // deplacerFM deplace ou renomme un fichier.
    else if (strcmp(mots[0], "deplacerFM") == 0) {
        if (nombreMots != 3) {
            ajouterTexte(interface,
                         "Usage : deplacerFM <source> <destination>\n");
        } else if (rename(mots[1], mots[2]) == -1) {
            ajouterTexte(interface, "deplacerFM : %s\n", strerror(errno));
        } else {
            ajouterTexte(interface, "Fichier deplace ou renomme.\n");
        }
    }

    // aideM affiche toutes les commandes ou l'aide d'une commande.
    else if (strcmp(mots[0], "aideM") == 0) {
        if (nombreMots == 1) {
            afficherAide(interface, NULL);
        } else if (nombreMots == 2) {
            afficherAide(interface, mots[1]);
        } else {
            ajouterTexte(interface, "Usage : aideM [commande]\n");
        }
    }

    // exit ferme MiniShell.
    else if (strcmp(mots[0], "exit") == 0) {
        if (nombreMots == 1) {
            ajouterTexte(interface, "Fermeture de MiniShell...\n");
            gtk_main_quit();
        } else {
            ajouterTexte(interface, "Usage : exit\n");
        }
    }

    // Ce message apparait si la commande n'existe pas.
    else {
        ajouterTexte(interface, "Commande inconnue : %s\n", mots[0]);
    }

    g_free(copieLigne);
}

// Cette fonction lance la commande quand on appuie sur Entree.
static void quandEnter(GtkEntry *champ, gpointer donnees)
{
    InterfaceMiniShell *interface = donnees;
    const char *ligne = gtk_entry_get_text(champ);

    afficherCommande(interface, ligne);
    executerCommande(interface, ligne);

    gtk_entry_set_text(champ, "");

    // Le curseur revient dans le champ pour la commande suivante.
    gtk_widget_grab_focus(GTK_WIDGET(champ));
}

// Cette fonction lance aussi la commande avec le bouton.
static void quandCliquer(GtkButton *bouton, gpointer donnees)
{
    (void)bouton;

    InterfaceMiniShell *interface = donnees;
    quandEnter(GTK_ENTRY(interface->champCommande), donnees);
}

// Cette fonction efface le contenu de la zone de resultat.
static void quandEffacer(GtkButton *bouton, gpointer donnees)
{
    (void)bouton;

    InterfaceMiniShell *interface = donnees;
    GtkTextBuffer *buffer =
        gtk_text_view_get_buffer(GTK_TEXT_VIEW(interface->zoneTexte));

    gtk_text_buffer_set_text(buffer, "", -1);
    gtk_widget_grab_focus(interface->champCommande);
}

// Cette fonction ferme proprement la fenetre.
static void quandFermer(GtkWidget *widget, gpointer donnees)
{
    (void)widget;
    (void)donnees;

    gtk_main_quit();
}

// Cette fonction applique le fond gris et le texte noir.
static void appliquerCouleurs(void)
{
    GtkCssProvider *style = gtk_css_provider_new();
    GError *erreur = NULL;

    const char *css =
        "window {"
        "  background-color: #d3d3d3;"
        "  color: #000000;"
        "}"
        "textview, textview text {"
        "  background-color: #bdbdbd;"
        "  color: #000000;"
        "  font-family: monospace;"
        "  font-size: 14px;"
        "}"
        "entry {"
        "  background-color: #eeeeee;"
        "  color: #c00000;"
        "  font-family: monospace;"
        "  font-size: 14px;"
        "}"
        "button {"
        "  background-color: #c5c5c5;"
        "  color: #000000;"
        "}";

    if (gtk_css_provider_load_from_data(style, css, -1, &erreur)) {
        GdkScreen *ecran = gdk_screen_get_default();

        if (ecran != NULL) {
            gtk_style_context_add_provider_for_screen(
                ecran,
                GTK_STYLE_PROVIDER(style),
                GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
            );
        }
    } else if (erreur != NULL) {
        g_printerr("Erreur CSS : %s\n", erreur->message);
        g_clear_error(&erreur);
    }

    g_object_unref(style);
}

// Cette fonction cree la fenetre et ses elements.
int main(int argc, char **argv)
{
    gtk_init(&argc, &argv);
    appliquerCouleurs();

    InterfaceMiniShell interface;

    interface.fenetre = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(interface.fenetre), "MiniShell");
    gtk_window_set_default_size(GTK_WINDOW(interface.fenetre), 800, 550);
    gtk_container_set_border_width(GTK_CONTAINER(interface.fenetre), 12);

    GtkWidget *conteneur =
        gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);

    gtk_container_add(GTK_CONTAINER(interface.fenetre), conteneur);

    // Cette zone affiche les commandes et leurs resultats.
    GtkWidget *defilement = gtk_scrolled_window_new(NULL, NULL);
    gtk_widget_set_vexpand(defilement, TRUE);
    gtk_box_pack_start(GTK_BOX(conteneur), defilement, TRUE, TRUE, 0);

    interface.zoneTexte = gtk_text_view_new();
    gtk_text_view_set_editable(
        GTK_TEXT_VIEW(interface.zoneTexte), FALSE
    );
    gtk_text_view_set_cursor_visible(
        GTK_TEXT_VIEW(interface.zoneTexte), FALSE
    );
    gtk_text_view_set_wrap_mode(
        GTK_TEXT_VIEW(interface.zoneTexte), GTK_WRAP_WORD_CHAR
    );

    // Ce tag affiche la commande tapee en rouge dans la zone.
    GtkTextBuffer *buffer =
        gtk_text_view_get_buffer(GTK_TEXT_VIEW(interface.zoneTexte));

    gtk_text_buffer_create_tag(
        buffer,
        "commande",
        "foreground",
        "#c00000",
        NULL
    );

    gtk_container_add(GTK_CONTAINER(defilement), interface.zoneTexte);

    // Ce champ sert a taper une commande.
    interface.champCommande = gtk_entry_new();
    gtk_entry_set_placeholder_text(
        GTK_ENTRY(interface.champCommande),
        "Ecrivez une commande ici..."
    );
    gtk_box_pack_start(
        GTK_BOX(conteneur),
        interface.champCommande,
        FALSE,
        FALSE,
        0
    );

    // Ces boutons peuvent etre utilises sans empecher l'usage du clavier.
    GtkWidget *rangeeBoutons =
        gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    gtk_box_pack_start(
        GTK_BOX(conteneur),
        rangeeBoutons,
        FALSE,
        FALSE,
        0
    );

    GtkWidget *boutonExecuter =
        gtk_button_new_with_label("Executer");
    GtkWidget *boutonEffacer =
        gtk_button_new_with_label("Effacer");

    gtk_box_pack_start(
        GTK_BOX(rangeeBoutons),
        boutonExecuter,
        FALSE,
        FALSE,
        0
    );

    gtk_box_pack_start(
        GTK_BOX(rangeeBoutons),
        boutonEffacer,
        FALSE,
        FALSE,
        0
    );

    // Entree lance la commande; les boutons ont leurs actions.
    g_signal_connect(
        interface.champCommande,
        "activate",
        G_CALLBACK(quandEnter),
        &interface
    );

    g_signal_connect(
        boutonExecuter,
        "clicked",
        G_CALLBACK(quandCliquer),
        &interface
    );

    g_signal_connect(
        boutonEffacer,
        "clicked",
        G_CALLBACK(quandEffacer),
        &interface
    );

    g_signal_connect(
        interface.fenetre,
        "destroy",
        G_CALLBACK(quandFermer),
        NULL
    );

    ajouterTexte(
        &interface,
        "Bienvenue dans MiniShell.\n"
        "Ecrivez aideM pour afficher les commandes.\n\n"
    );

    gtk_widget_show_all(interface.fenetre);

    // A l'ouverture, le curseur est deja dans le champ de commande.
    gtk_widget_grab_focus(interface.champCommande);

    gtk_main();

    return 0;
}
