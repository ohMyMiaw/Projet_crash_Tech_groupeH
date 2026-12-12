#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "age_data.h" //recupere les constantes et la structure AgeNode
#include "main.h"
#include "constante.h" //importe les constantes de tt le projet

#define INPUT_LEN 16                  // taille du tableau 
#define MAX_BINS (AGE_MAX / 2 + 1)    // Nombre maximal de tranches d'âge possibles

#define CHART_HEIGHT 20               // hauteur du graphique (en lignes)

/
#define NB_BIN_SIZES 3                // tailles de tranches proposees dans le menu 
#define DEFAULT_BIN_INDEX 1           // 5 ans par defaut

/* retour de age_read_int_field */
#define FIELD_OK      0               //tt est valide
#define FIELD_EMPTY   1               // case vide (mais pas d'erreur)
#define FIELD_INVALID 2               //texte corrompu ou illisible 


//tableaux de correspondance entre indices et texte lisible ou en code couleur pour l'affichage
char *AGE_TYPE_NAMES[NB_USER_TYPES]  = {"Conducteur", "Passager", "Pieton"};
char *AGE_GENDER_NAMES[NB_GENDERS]   = {"Homme", "Femme", "Non releve"};

/* couleur de chaque serie */
char *AGE_TYPE_COLORS[NB_USER_TYPES]  = {ANSI_BRIGHT_GREEN, ANSI_YELLOW, ANSI_BRIGHT_MAGENTA};
char *AGE_GENDER_COLORS[NB_GENDERS]   = {ANSI_BRIGHT_CYAN, ANSI_BRIGHT_RED, ANSI_WHITE};

int   AGE_BIN_SIZES[NB_BIN_SIZES]    = {2, 5, 10};                  //tableau d'entier pour les calculs et regrouper les maillons par tranche
char *AGE_BIN_NAMES[NB_BIN_SIZES]    = {"2 ans", "5 ans", "10 ans"};

/* ----- Lecture des donnees ----- */

/* affiche l'erreur en rouge et quitte */
void age_fatal_error(char *message, char *value, char *hint, int line_number){
    printf(ANSI_BRIGHT_RED "Erreur");
    if (line_number > 0) {
        printf(" (ligne %d)", line_number);
    }
    printf(" : %s\n", message);
    if (value != NULL) {
        printf("Valeur lue : \"%s\"\n", value);
    }
    printf("Conseil : %s\n" ANSI_RESET, hint);
    exit(1);
}

/* convertit un champ texte en entier positif (un - est refuse) */
int age_read_int_field(char *field, int *value){
    int i = 0;
    int result = 0;
    if (field[0] == '\0') {
        return FIELD_EMPTY;
    }
    while (field[i] != '\0') {
        if (field[i] < '0' || field[i] > '9') {
            return FIELD_INVALID;
        }
        if (result > 100000000) {
            return FIELD_INVALID;
        }
        result = result * 10 + (field[i] - '0');
        i++;
    }
    *value = result;
    return FIELD_OK;
}

/* cherche le maillon de cet age, ou le cree a sa place
   (la liste est triee du plus grand age au plus petit) */
AgeNode *age_find_or_create_node(AgeNode *head, int age){
    AgeNode *previous = NULL;
    AgeNode *current = head;
    while (current != NULL && current->age > age) {
        previous = current;
        current = current->next;
    }
    if (current != NULL && current->age == age) {
        return head;
    }
    AgeNode *new_node = malloc(sizeof(AgeNode));
    if (new_node == NULL) {
        age_fatal_error("memoire insuffisante.", NULL,
                        "fermez d'autres programmes puis relancez.", 0);
    }
    new_node->age = age;
    for (int t = 0; t < NB_USER_TYPES; t++) {
        for (int g = 0; g < NB_GENDERS; g++) {
            new_node->count[t][g] = 0;
        }
    }
    new_node->next = current;
    if (previous == NULL) {
        head = new_node;
    } else {
        previous->next = new_node;
    }
    return head;
}

/* libere la liste */
void age_free_list(AgeNode *head){
    while (head != NULL) {
        AgeNode *next = head->next;
        free(head);
        head = next;
    }
}

/* coupe la ligne sur les ; et renvoie le nombre de champs */
int age_split_line(char *line, char *fields[NB_CSV_FIELDS]){
    int n = 1;
    int i = 0;
    fields[0] = line;
    while (line[i] != '\0' && n < NB_CSV_FIELDS) {
        if (line[i] == ';') {
            line[i] = '\0';
            fields[n] = &line[i + 1];
            n++;
        }
        i++;
    }
    /* si un ; reste apres le 9e champ, il y a trop de colonnes */
    while (line[i] != '\0') {
        if (line[i] == ';') {
            return n + 1;
        }
        i++;
    }
    return n;
}

/* traite une ligne et met a jour la liste */
AgeNode *age_process_line(AgeNode *head, char *line, int line_number){
    char *fields[NB_CSV_FIELDS];
    int year = 0, birth_year = 0, user_type = 0, gender = 0;
    if (age_split_line(line, fields) != NB_CSV_FIELDS) {
        age_fatal_error("nombre de colonnes incorrect (9 attendues).", NULL,
                        "chaque ligne doit contenir 9 valeurs separees par des ';'.", line_number);
    }

    /* colonnes utiles : 0 year, 4 user_type, 6 gender, 7 birth_year */
    if (age_read_int_field(fields[0], &year) != FIELD_OK) {
        age_fatal_error("annee de l'accident (year) invalide.", fields[0],
                        "la 1re colonne doit contenir une annee, par exemple 2005.", line_number);
    }
    if (age_read_int_field(fields[4], &user_type) == FIELD_INVALID) {
        age_fatal_error("type d'usager (user_type) invalide.", fields[4],
                        "la 5e colonne doit valoir 1, 2 ou 3.", line_number);
    }
    int gender_result = age_read_int_field(fields[6], &gender);
    if (gender_result == FIELD_INVALID) {
        age_fatal_error("genre (gender) invalide.", fields[6],
                        "la 7e colonne doit valoir 1 ou 2 (ou etre vide).", line_number);
    }
    int birth_result = age_read_int_field(fields[7], &birth_year);
    if (birth_result == FIELD_INVALID) {
        age_fatal_error("annee de naissance (birth_year) invalide.", fields[7],
                        "la 8e colonne doit contenir une annee, par exemple 1976.", line_number);
    }

    /* ligne inutilisable (pas d'annee de naissance, mauvais type) : on la saute */
    if (birth_result != FIELD_OK || user_type < 1 || user_type > NB_USER_TYPES) {
        return head;
    }

    /* age impossible : on saute. Sans ca, un age de 256 deviendrait 0
       dans le unsigned char */
    int age = year - birth_year;
    if (age < 0 || age > AGE_MAX) {
        return head;
    }

    /* 1 = homme, 2 = femme, sinon inconnu */
    int gender_index = NB_GENDERS - 1;
    if (gender_result == FIELD_OK && (gender == 1 || gender == 2)) {
        gender_index = gender - 1;
    }
    head = age_find_or_create_node(head, age);
    AgeNode *node = head;
    while (node->age != age) {
        node = node->next;
    }
    node->count[user_type - 1][gender_index]++;
    return head;
}

/* charge tout le CSV dans la liste */
AgeNode *age_load_data(char *file){
    FILE *f = fopen(file, "r");
    if (f == NULL) {
        age_fatal_error("impossible d'ouvrir le fichier.", file,
                        "verifiez le nom : le fichier doit se trouver dans le dossier dossier_csv/.", 0);
    }
    char line[MAX_LINE_LENGTH];
    int line_number = 0;
    AgeNode *head = NULL;

    /* la premiere ligne doit etre l'en-tete */
    if (fgets(line, MAX_LINE_LENGTH, f) == NULL) {
        age_fatal_error("le fichier est vide.", NULL,
                        "verifiez que vous avez donne le bon fichier CSV.", 0);
    }
    line_number++;
    if (strncmp(line, "year;", 5) != 0) {
        age_fatal_error("en-tete du fichier CSV invalide.", NULL,
                        "la 1re ligne doit commencer par year;collision_id;vehicle_id;...", line_number);
    }
    while (fgets(line, MAX_LINE_LENGTH, f) != NULL) {
        line_number++;
        int length = 0;
        while (line[length] != '\0' && line[length] != '\n' && line[length] != '\r') {
            length++;
        }
        if (line[length] == '\0' && !feof(f)) {
            age_fatal_error("ligne trop longue.", NULL,
                            "une ligne du fichier ne doit pas depasser 255 caracteres.", line_number);
        }
        line[length] = '\0';
        /* on saute les lignes vides */
        if (length > 0) {
            head = age_process_line(head, line, line_number);
        }
    }
    fclose(f);
    return head;
}

/* ----- Calculs ----- */

/* additionne les effectifs de cet age selon les filtres
   (-1 = pas de filtre) */
void age_count(AgeNode *node, int type_filter, int gender_filter,
               int by_type[NB_USER_TYPES], int by_gender[NB_GENDERS]){
    for (int i = 0; i < NB_USER_TYPES; i++) {
        by_type[i] = 0;
        by_gender[i] = 0;
    }
    for (int t = 0; t < NB_USER_TYPES; t++) {
        if (type_filter < 0 || type_filter == t) {
            for (int g = 0; g < NB_GENDERS; g++) {
                if (gender_filter < 0 || gender_filter == g) {
                    by_type[t]   += node->count[t][g];
                    by_gender[g] += node->count[t][g];
                }
            }
        }
    }
}

/* regroupe les ages par tranches de bin_size ans
   (tranche b = de b*bin_size a b*bin_size + bin_size - 1)
   renvoie le nombre de tranches a afficher */
int age_aggregate(AgeNode *head, int type_filter, int gender_filter, int bin_size,
                  int by_type[][NB_USER_TYPES], int by_gender[][NB_GENDERS]){
    int node_type[NB_USER_TYPES], node_gender[NB_GENDERS];
    int nb_bins = 0;
    for (int b = 0; b < MAX_BINS; b++) {
        for (int i = 0; i < NB_USER_TYPES; i++) {
            by_type[b][i] = 0;
            by_gender[b][i] = 0;
        }
    }
    AgeNode *n = head;
    while (n != NULL) {
        int b = n->age / bin_size;
        if (b < MAX_BINS) {
            age_count(n, type_filter, gender_filter, node_type, node_gender);
            int sum = 0;
            for (int t = 0; t < NB_USER_TYPES; t++) {
                by_type[b][t] += node_type[t];
                sum += node_type[t];
            }
            for (int g = 0; g < NB_GENDERS; g++) {
                by_gender[b][g] += node_gender[g];
            }
            if (sum > 0 && b + 1 > nb_bins) {
                nb_bins = b + 1;
            }
        }
        n = n->next;
    }
    return nb_bins;
}

/* ----- Affichage ----- */

/* affiche les filtres et la taille des tranches */
void age_print_settings(int type_filter, int gender_filter, int bin_size){
    char *type_name = "tous";
    char *gender_name = "tous";
    if (type_filter >= 0) {
        type_name = AGE_TYPE_NAMES[type_filter];
    }
    if (gender_filter >= 0) {
        gender_name = AGE_GENDER_NAMES[gender_filter];
    }
    printf("  Filtres : usager = %s, genre = %s\n", type_name, gender_name);
    printf("  Tranches de %d ans\n", bin_size);
}

/* graphique par type (gender_mode = 0) ou par genre (gender_mode = 1)
   les ages sont en bas, les pourcentages a gauche
   dans chaque tranche il y a une colonne de # par serie */
void age_print_results(AgeNode *head, int type_filter, int gender_filter, int bin_size, int gender_mode){
    int by_type[MAX_BINS][NB_USER_TYPES], by_gender[MAX_BINS][NB_GENDERS];
    double pct[MAX_BINS][NB_USER_TYPES];
    int index[NB_USER_TYPES];
    char *names[NB_USER_TYPES];
    char *colors[NB_USER_TYPES];
    int series = 0;
    int total = 0;
    double max = 0;
    int nb_bins = age_aggregate(head, type_filter, gender_filter, bin_size, by_type, by_gender);

    /* series a afficher (on enleve celles qui sont filtrees)
       pour les genres on ne garde que homme et femme */
    for (int i = 0; i < NB_USER_TYPES; i++) {
        if (gender_mode == 0 && (type_filter < 0 || type_filter == i)) {
            index[series] = i;
            names[series] = AGE_TYPE_NAMES[i];
            colors[series] = AGE_TYPE_COLORS[i];
            series++;
        }
        if (gender_mode == 1 && i < 2 && (gender_filter < 0 || gender_filter == i)) {
            index[series] = i;
            names[series] = AGE_GENDER_NAMES[i];
            colors[series] = AGE_GENDER_COLORS[i];
            series++;
        }
    }

    /* d'abord les effectifs et le total, ensuite les pourcentages */
    for (int b = 0; b < nb_bins; b++) {
        for (int s = 0; s < series; s++) {
            pct[b][s] = by_type[b][index[s]];
            if (gender_mode == 1) {
                pct[b][s] = by_gender[b][index[s]];
            }
            total = total + (int)pct[b][s];
        }
    }
    printf(ANSI_BOLD ANSI_BRIGHT_CYAN "\n  Repartition des ages\n" ANSI_RESET);
    age_print_settings(type_filter, gender_filter, bin_size);
    if (total == 0) {
        printf("  Aucune personne ne correspond a ces filtres.\n");
        return;
    }
    for (int b = 0; b < nb_bins; b++) {
        for (int s = 0; s < series; s++) {
            pct[b][s] = 100.0 * pct[b][s] / total;
            if (pct[b][s] > max) {
                max = pct[b][s];
            }
        }
    }
    printf("  Personnes comptees : %d\n  Legende :", total);
    for (int s = 0; s < series; s++) {
        printf("  %s#%s %s", colors[s], ANSI_RESET, names[s]);
    }
    printf("\n\n");

    /* on dessine de haut en bas : la ligne r vaut max * r / CHART_HEIGHT % */
    for (int r = CHART_HEIGHT; r >= 1; r--) {
        if (r % 5 == 0) {
            printf("  %5.1f%% |", max * r / CHART_HEIGHT);
        } else {
            printf("         |");
        }
        for (int b = 0; b < nb_bins; b++) {
            for (int s = 0; s < series; s++) {
                int height = (int)(pct[b][s] * CHART_HEIGHT / max + 0.5);
                if (height >= r) {
                    printf("%s#%s", colors[s], ANSI_RESET);
                } else {
                    printf(" ");
                }
            }
            printf(" ");
        }
        printf("\n");
    }

    /* axe des ages : une etiquette toutes les k tranches */
    printf("      0%% +");
    for (int i = 0; i < nb_bins * (series + 1); i++) {
        printf("-");
    }
    int k = 1;
    while (k * (series + 1) < 4 || (k * bin_size) % 10 != 0) {
        k++;
    }
    printf("\n          ");
    for (int b = 0; b < nb_bins; b = b + k) {
        printf("%-4d", b * bin_size);
        for (int i = 4; i < k * (series + 1); i++) {
            printf(" ");
        }
    }
    printf("\n          Age (ans)\n");
}

/* ----- Menu ----- */

/* lit une ligne au clavier, renvoie 0 si fin de saisie */
int age_read_input(char *buffer){
    if (scanf("%15s", buffer) != 1) {
        return 0;
    }
    /* on vide le reste de la ligne */
    char c = ' ';
    while (c != '\n' && scanf("%c", &c) == 1) {
    }
    return 1;
}

/* affiche le menu */
void age_print_menu(int type_filter, int gender_filter, int bin_size){
    printf(ANSI_BOLD);
    printf("\n");
    printf("  +===========================================+\n");
    printf("  |                                           |\n");
    printf("  |       Que voulez-vous regarder ?          |\n");
    printf("  |                                           |\n");
    printf("  |    1 : ages par type d'usager             |\n");
    printf("  |    2 : ages par genre                     |\n");
    printf("  |    3 : filtre type d'usager               |\n");
    printf("  |    4 : filtre genre                       |\n");
    printf("  |    5 : taille des tranches d'age          |\n");
    printf("  |    X : quitter                            |\n");
    printf("  +===========================================+\n");
    printf(ANSI_RESET);
    age_print_settings(type_filter, gender_filter, bin_size);
    printf("\nChoix :\n");
}

/* demande un choix parmi nb options
   allow_none = 1 : 0 = aucun filtre (renvoie -1)
   renvoie current si la saisie est fausse */
int age_ask_choice(char *title, char *names[], int nb, int current, int allow_none){
    char input[INPUT_LEN];
    int choice = 0;
    int min = 1;
    printf("\n  %s\n", title);
    if (allow_none == 1) {
        min = 0;
        printf("  0 : aucun filtre\n");
    }
    for (int i = 0; i < nb; i++) {
        printf("  %d : %s\n", i + 1, names[i]);
    }
    printf("\nChoix :\n");
    if (age_read_input(input) == 0) {
        return current;
    }
    if (age_read_int_field(input, &choice) != FIELD_OK || choice < min || choice > nb) {
        printf("Saisie invalide : rien n'a change.\n");
        return current;
    }
    return choice - 1;
}

/* fonction appelee depuis main */
void age_data(char *file){
    AgeNode *head = age_load_data(file);
    int type_filter = -1, gender_filter = -1;
    int bin_index = DEFAULT_BIN_INDEX;
    char input[INPUT_LEN];
    int running = 1;
    while (running == 1) {
        age_print_menu(type_filter, gender_filter, AGE_BIN_SIZES[bin_index]);
        if (age_read_input(input) == 0) {
            running = 0;
        } else if (strcmp(input, "x") == 0 || strcmp(input, "X") == 0) {
            running = 0;
        } else if (strcmp(input, "1") == 0) {
            age_print_results(head, type_filter, gender_filter, AGE_BIN_SIZES[bin_index], 0);
        } else if (strcmp(input, "2") == 0) {
            age_print_results(head, type_filter, gender_filter, AGE_BIN_SIZES[bin_index], 1);
        } else if (strcmp(input, "3") == 0) {
            type_filter = age_ask_choice("Filtre sur le type d'usager :",
                                         AGE_TYPE_NAMES, NB_USER_TYPES, type_filter, 1);
        } else if (strcmp(input, "4") == 0) {
            /* le genre inconnu n'est pas propose en filtre */
            gender_filter = age_ask_choice("Filtre sur le genre :",
                                           AGE_GENDER_NAMES, NB_GENDERS - 1, gender_filter, 1);
        } else if (strcmp(input, "5") == 0) {
            bin_index = age_ask_choice("Taille des tranches d'age :",
                                       AGE_BIN_NAMES, NB_BIN_SIZES, bin_index, 0);
        } else {
            printf("Saisie invalide : entrez 1, 2, 3, 4, 5 ou X.\n");
        }
    }
    age_free_list(head);
}
