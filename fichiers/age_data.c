#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "age_data.h"
#include "main.h"
#include "constante.h"

#define INPUT_LEN 16                  /* taille de la saisie du menu */
#define MAX_BINS (AGE_MAX / 2 + 1)    /* tranche min = 2 ans */

/* tailles de tranches proposees dans le menu */
#define NB_BIN_SIZES 3
#define DEFAULT_BIN_INDEX 1           /* 5 ans par defaut */

/* retour de age_read_int_field */
#define FIELD_OK      0
#define FIELD_EMPTY   1
#define FIELD_INVALID 2

char *AGE_TYPE_NAMES[NB_USER_TYPES]  = {"Conducteur", "Passager", "Pieton"};
char *AGE_GENDER_NAMES[NB_GENDERS]   = {"Homme", "Femme", "Non releve"};

/* couleur de chaque serie */
char *AGE_TYPE_COLORS[NB_USER_TYPES]  = {ANSI_BRIGHT_GREEN, ANSI_YELLOW, ANSI_BRIGHT_MAGENTA};
char *AGE_GENDER_COLORS[NB_GENDERS]   = {ANSI_BRIGHT_CYAN, ANSI_BRIGHT_RED, ANSI_WHITE};

int   AGE_BIN_SIZES[NB_BIN_SIZES]    = {2, 5, 10};
char *AGE_BIN_NAMES[NB_BIN_SIZES]    = {"2 ans", "5 ans", "10 ans"};

/* ------------------------------------------------------------------ */
/*  Lecture des donnees                                               */
/* ------------------------------------------------------------------ */

/* affiche l'erreur et quitte */
void age_fatal_error(char *message, char *value, char *hint, int line_number){
    fprintf(stderr, ANSI_BRIGHT_RED);
    if (line_number > 0) {
        fprintf(stderr, "Erreur (ligne %d) : %s\n", line_number, message);
    } else {
        fprintf(stderr, "Erreur : %s\n", message);
    }
    if (value != NULL) {
        if (value[0] == '\0') {
            fprintf(stderr, "Valeur lue : (vide)\n");
        } else {
            fprintf(stderr, "Valeur lue : \"%s\"\n", value);
        }
    }
    if (hint != NULL) {
        fprintf(stderr, "Conseil : %s\n", hint);
    }
    fprintf(stderr, ANSI_RESET);
    exit(1);
}

/* convertit un champ texte en entier */
int age_read_int_field(char *field, int *value){
    int i = 0;
    int sign = 1;
    int result = 0;

    if (field[0] == '\0') {
        return FIELD_EMPTY;
    }

    if (field[0] == '-') {
        sign = -1;
        i = 1;
        if (field[1] == '\0') {
            return FIELD_INVALID;
        }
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

    *value = sign * result;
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
        int end = 0;
        while (line[end] != '\0' && line[end] != '\n' && line[end] != '\r') {
            end++;
        }
        line[end] = '\0';
        age_fatal_error("en-tete du fichier CSV invalide.", line,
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

        if (length == 0) {
            /* ligne vide, on passe */
        } else {
            head = age_process_line(head, line, line_number);
        }
    }

    fclose(f);
    return head;
}

/* ------------------------------------------------------------------ */
/*  Calculs                                                           */
/* ------------------------------------------------------------------ */

/* additionne les effectifs de cet age selon les filtres
   (-1 = pas de filtre) */
void age_count(AgeNode *node, int type_filter, int gender_filter,
               int by_type[NB_USER_TYPES], int by_gender[NB_GENDERS]){
    for (int t = 0; t < NB_USER_TYPES; t++) {
        by_type[t] = 0;
    }
    for (int g = 0; g < NB_GENDERS; g++) {
        by_gender[g] = 0;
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
        for (int t = 0; t < NB_USER_TYPES; t++) {
            by_type[b][t] = 0;
        }
        for (int g = 0; g < NB_GENDERS; g++) {
            by_gender[b][g] = 0;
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

/* ------------------------------------------------------------------ */
/*  Affichage                                                         */
/* ------------------------------------------------------------------ */

/* trait du cadre */
void age_print_line(){
    printf("  +===========================================+\n");
}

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

/* calcule l'age moyen de chaque serie
   index[s] = numero de la serie dans le tableau des types (ou genres) */
void age_mean_ages(AgeNode *head, int type_filter, int gender_filter, int gender_mode,
                   int series, int index[], double mean_age[]){
    int by_type[NB_USER_TYPES], by_gender[NB_GENDERS];
    double people[NB_USER_TYPES];
    double age_sum[NB_USER_TYPES];

    for (int s = 0; s < series; s++) {
        people[s] = 0;
        age_sum[s] = 0;
    }

    AgeNode *n = head;
    while (n != NULL) {
        age_count(n, type_filter, gender_filter, by_type, by_gender);
        for (int s = 0; s < series; s++) {
            int value = by_type[index[s]];
            if (gender_mode == 1) {
                value = by_gender[index[s]];
            }
            people[s] = people[s] + value;
            age_sum[s] = age_sum[s] + (double)value * n->age;
        }
        n = n->next;
    }

    for (int s = 0; s < series; s++) {
        mean_age[s] = 0;
        if (people[s] > 0) {
            mean_age[s] = age_sum[s] / people[s];
        }
    }
}

/* resultats par type (gender_mode = 0) ou par genre (gender_mode = 1)
   une ligne par tranche, une colonne de pourcentages par serie
   les genres inconnus ne sont pas comptes */
void age_print_results(AgeNode *head, int type_filter, int gender_filter, int bin_size, int gender_mode){
    int by_type[MAX_BINS][NB_USER_TYPES], by_gender[MAX_BINS][NB_GENDERS];
    int counts[MAX_BINS][NB_USER_TYPES];
    int index[NB_USER_TYPES];      /* series affichees (numeros dans les tableaux de noms) */
    char *names[NB_USER_TYPES];
    char *colors[NB_USER_TYPES];
    double mean_age[NB_USER_TYPES];
    int series = 0;
    int total = 0;

    int nb_bins = age_aggregate(head, type_filter, gender_filter, bin_size, by_type, by_gender);

    /* on n'affiche que les series non filtrees */
    if (gender_mode == 0) {
        for (int t = 0; t < NB_USER_TYPES; t++) {
            if (type_filter < 0 || type_filter == t) {
                index[series]  = t;
                names[series]  = AGE_TYPE_NAMES[t];
                colors[series] = AGE_TYPE_COLORS[t];
                series++;
            }
        }
    } else {
        for (int g = 0; g < 2; g++) {
            if (gender_filter < 0 || gender_filter == g) {
                index[series]  = g;
                names[series]  = AGE_GENDER_NAMES[g];
                colors[series] = AGE_GENDER_COLORS[g];
                series++;
            }
        }
    }

    /* effectifs par tranche et par serie */
    for (int b = 0; b < nb_bins; b++) {
        for (int s = 0; s < series; s++) {
            counts[b][s] = by_type[b][index[s]];
            if (gender_mode == 1) {
                counts[b][s] = by_gender[b][index[s]];
            }
            total = total + counts[b][s];
        }
    }

    /* titre */
    printf(ANSI_BOLD ANSI_BRIGHT_CYAN);
    printf(" \n \n");
    if (gender_mode == 0) {
        printf("            Ages par type d'usager           \n");
    } else {
        printf("               Ages par genre                \n");
    }
    printf(ANSI_RESET);
    age_print_line();
    age_print_settings(type_filter, gender_filter, bin_size);

    if (total == 0) {
        printf("  Aucune personne ne correspond a ces filtres.\n");
        age_print_line();
        return;
    }
    printf(ANSI_BOLD "  Personnes comptees : %d\n" ANSI_RESET, total);
    age_print_line();

    /* une barre de # par colonne pour chaque tranche, en pourcentage du total */
    int peak[NB_USER_TYPES];
    double peak_pct[NB_USER_TYPES];
    for (int s = 0; s < series; s++) {
        peak[s] = 0;
        peak_pct[s] = 0;
    }
    for (int b = 0; b < nb_bins; b++) {
        int bin_total = 0;
        for (int s = 0; s < series; s++) {
            bin_total = bin_total + counts[b][s];
        }
        /* tranche vide : on ne l'affiche pas */
        if (bin_total > 0) {
            for (int s = 0; s < series; s++) {
                double pct = 100.0 * counts[b][s] / total;
                int nb_sharp = (int)(pct * 2);    /* 1 # = 0.5 % */

                /* l'age n'est ecrit que sur la premiere ligne de la tranche */
                if (s == 0) {
                    printf("  %3d-%-3d ", b * bin_size, b * bin_size + bin_size - 1);
                } else {
                    printf("          ");
                }
                printf("%-10s |", names[s]);
                printf("%s", colors[s]);
                for (int i = 0; i < nb_sharp; i++) {
                    printf("#");
                }
                printf(ANSI_RESET " %.2f%%\n", pct);

                if (pct > peak_pct[s]) {
                    peak_pct[s] = pct;
                    peak[s] = b;
                }
            }
            printf("\n");
        }
    }
    age_print_line();

    /* resume de chaque serie */
    age_mean_ages(head, type_filter, gender_filter, gender_mode, series, index, mean_age);
    for (int s = 0; s < series; s++) {
        int people = 0;
        for (int b = 0; b < nb_bins; b++) {
            people = people + counts[b][s];
        }
        printf("%s  %-10s : %d personnes (%.2f%%)\n", colors[s], names[s], people, 100.0 * people / total);
        printf("               age moyen %.1f ans, pic a %d-%d ans\n" ANSI_RESET,
               mean_age[s], peak[s] * bin_size, peak[s] * bin_size + bin_size - 1);
    }
    age_print_line();
}

/* ------------------------------------------------------------------ */
/*  Menu                                                              */
/* ------------------------------------------------------------------ */

/* lit une ligne au clavier, renvoie 0 si fin de saisie */
int age_read_input(char *buffer){
    if (scanf("%15s", buffer) != 1) {
        return 0;
    }
    int c = getchar();
    while (c != '\n' && c != EOF) {
        /* on vide le reste de la ligne */
        c = getchar();
    }
    return 1;
}

/* affiche le menu */
void age_print_menu(int type_filter, int gender_filter, int bin_size){
    printf(ANSI_BOLD);
    printf("\n");
    age_print_line();
    printf("  |                                           |\n");
    printf("  |       Que voulez-vous regarder ?          |\n");
    printf("  |                                           |\n");
    printf("  |    1 : ages par type d'usager             |\n");
    printf("  |    2 : ages par genre                     |\n");
    printf("  |    3 : filtre type d'usager               |\n");
    printf("  |    4 : filtre genre                       |\n");
    printf("  |    5 : taille des tranches d'age          |\n");
    printf("  |    X : quitter                            |\n");
    age_print_line();
    printf(ANSI_RESET);
    age_print_settings(type_filter, gender_filter, bin_size);
    printf("\nChoix : ");
    fflush(stdout);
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
    printf("\nChoix : ");
    fflush(stdout);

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
