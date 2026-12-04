#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "age_data.h"
#include "main.h"
#include "constante.h"

#define INPUT_LEN 16                  /* taille de la saisie du menu */

/* Graphique */
#define MAX_BINS (AGE_MAX / 2 + 1)    /* tranche min = 2 ans */
#define CHART_HEIGHT 20               /* hauteur du graphique (en lignes) */
#define CHART_MAX_WIDTH 100           /* largeur max du graphique */
#define LABEL_ROWS 5                  /* une graduation tous les 5 lignes */
#define NB_NICE_STEPS 13

/* tailles de tranches proposees dans le menu */
#define NB_BIN_SIZES 3
#define DEFAULT_BIN_INDEX 1           /* 5 ans par defaut */

/* retour de age_read_int_field */
#define FIELD_OK      0
#define FIELD_EMPTY   1
#define FIELD_INVALID 2

char *AGE_TYPE_NAMES[NB_USER_TYPES]  = {"Conducteur", "Passager", "Pieton"};
char *AGE_GENDER_NAMES[NB_GENDERS]   = {"Homme", "Femme", "Non releve"};

/* couleur et caractere de chaque serie */
char *AGE_TYPE_COLORS[NB_USER_TYPES]  = {ANSI_BRIGHT_GREEN, ANSI_BRIGHT_YELLOW, ANSI_BRIGHT_MAGENTA};
char AGE_TYPE_SYMBOLS[NB_USER_TYPES]  = {'#', '=', 'o'};
char *AGE_GENDER_COLORS[NB_GENDERS]   = {ANSI_BRIGHT_CYAN, ANSI_BRIGHT_RED, ANSI_BRIGHT_WHITE};
char AGE_GENDER_SYMBOLS[NB_GENDERS]   = {'#', '*', '?'};

int   AGE_BIN_SIZES[NB_BIN_SIZES]    = {2, 5, 10};
char *AGE_BIN_NAMES[NB_BIN_SIZES]    = {"2 ans", "5 ans", "10 ans"};

/* pas "ronds" pour l'axe y (en %) */
double AGE_NICE_STEPS[NB_NICE_STEPS] = {0.1, 0.2, 0.25, 0.5, 1, 1.5, 2, 2.5, 3, 4, 5, 10, 25};

/* ------------------------------------------------------------------ */
/*  Lecture des donnees                                               */
/* ------------------------------------------------------------------ */

/* affiche l'erreur et quitte */
void age_fatal_error(char *message, char *value, char *hint, int line_number){
    fprintf(stderr, "\n  " ANSI_BOLD ANSI_BG_RED ANSI_BRIGHT_WHITE);
    fprintf(stderr, "  ERREUR : le mode AGE_DATA s'arrete                        ");
    fprintf(stderr, ANSI_RESET "\n");
    fprintf(stderr, ANSI_BOLD ANSI_BRIGHT_RED);
    if (line_number > 0) {
        fprintf(stderr, "  Ligne du fichier : %d\n", line_number);
    }
    fprintf(stderr, "  Probleme         : %s\n", message);
    if (value != NULL) {
        if (value[0] == '\0') {
            fprintf(stderr, "  Valeur lue       : (vide)\n");
        } else {
            fprintf(stderr, "  Valeur lue       : \"%s\"\n", value);
        }
    }
    fprintf(stderr, ANSI_RESET);
    if (hint != NULL) {
        fprintf(stderr, ANSI_BOLD ANSI_BRIGHT_YELLOW "  Conseil          : %s\n" ANSI_RESET, hint);
    }
    fprintf(stderr, "\n");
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

/* haut de l'axe y : 4 * un pas rond, au-dessus de max_pct */
double age_axis_top(double max_pct){
    for (int i = 0; i < NB_NICE_STEPS; i++) {
        if (4 * AGE_NICE_STEPS[i] >= max_pct) {
            return 4 * AGE_NICE_STEPS[i];
        }
    }
    return 100.0;
}

/* ------------------------------------------------------------------ */
/*  Affichage                                                         */
/* ------------------------------------------------------------------ */

/* affiche n fois le caractere symbol, en couleur */
void age_print_fill(char *color, char symbol, int n){
    printf("%s", color);
    for (int i = 0; i < n; i++) {
        printf("%c", symbol);
    }
    printf(ANSI_RESET);
}

/* affiche n cases vides (des points sur les lignes de grille) */
void age_print_empty(int n, int grid){
    if (grid == 1) {
        printf(ANSI_DIM);
        for (int i = 0; i < n; i++) {
            printf(".");
        }
        printf(ANSI_RESET);
    } else {
        for (int i = 0; i < n; i++) {
            printf(" ");
        }
    }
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
    printf("  Filtres : usager = %s, genre = %s | tranches de %d ans\n",
           type_name, gender_name, bin_size);
}

/* legende */
void age_print_legend(char *colors[], char symbols[], char *names[], int series){
    printf("  Legende : ");
    for (int s = 0; s < series; s++) {
        age_print_fill(colors[s], symbols[s], 3);
        printf(" %s    ", names[s]);
    }
    printf("\n");
}

/* message d'avertissement en jaune */
void age_print_warning(char *message){
    printf(ANSI_BOLD ANSI_BRIGHT_YELLOW "  /!\\ %s" ANSI_RESET "\n", message);
}

/* dessine le graphique : ages en x, pourcentages en y
   pct[b][s] = pourcentage de la tranche b pour la serie s
   (les barres sont cote a cote) */
void age_draw_chart(double pct[][NB_USER_TYPES], int nb_bins, int bin_size,
                    int series, char *colors[], char symbols[]){
    int height[MAX_BINS][NB_USER_TYPES];
    double max = 0;

    /* echelle */
    for (int b = 0; b < nb_bins; b++) {
        for (int s = 0; s < series; s++) {
            if (pct[b][s] > max) {
                max = pct[b][s];
            }
        }
    }
    double top  = age_axis_top(max);
    double step = top / CHART_HEIGHT;   /* pourcentage par ligne */

    /* hauteur de chaque barre (en lignes) */
    for (int b = 0; b < nb_bins; b++) {
        for (int s = 0; s < series; s++) {
            height[b][s] = (int)(pct[b][s] / step + 0.5);
            /* une barre non nulle fait au moins 1 ligne */
            if (pct[b][s] > 0 && height[b][s] == 0) {
                height[b][s] = 1;
            }
        }
    }

    /* largeur : epaisseur des barres (th) et espace (gap) */
    int room = CHART_MAX_WIDTH / nb_bins;
    int gap  = 1;
    int th = (room - gap) / series;
    if (th < 1) {
        th = 1;
    }
    if (th > 4) {
        th = 4;
    }
    int cell = series * th + gap;

    /* trop large : on prévient l'utilisateur */
    if (11 + nb_bins * cell > 120) {
        age_print_warning("Graphique tres large : agrandissez le terminal ou choisissez des tranches plus grandes (option 5).");
        printf("\n");
    }

    /* on dessine de haut en bas */
    for (int r = CHART_HEIGHT; r >= 1; r--) {
        int grid = 0;
        if (r % LABEL_ROWS == 0) {
            grid = 1;
            printf("  %6.2f%% |", top * r / CHART_HEIGHT);
        } else {
            printf("          |");
        }
        for (int b = 0; b < nb_bins; b++) {
            for (int c = 0; c < series; c++) {
                if (r <= height[b][c]) {
                    age_print_fill(colors[c], symbols[c], th);
                } else {
                    age_print_empty(th, grid);
                }
            }
            age_print_empty(gap, grid);
        }
        printf("\n");
    }

    /* axe x */
    printf("    0.00%% +");
    for (int i = 0; i < nb_bins * cell; i++) {
        printf("-");
    }
    printf("\n");

    /* etiquettes x : age de debut, une sur k (multiple de 10 pour lire facilement) */
    int k = (4 + cell - 1) / cell;
    while ((k * bin_size) % 10 != 0) {
        k++;
    }
    age_print_empty(11, 0);
    for (int b = 0; b < nb_bins; b = b + k) {
        int label = b * bin_size;
        int digits = 1;
        if (label >= 10) {
            digits = 2;
        }
        if (label >= 100) {
            digits = 3;
        }
        printf("%d", label);
        age_print_empty(k * cell - digits, 0);
    }
    printf("\n");

    int width = nb_bins * cell;
    int margin = 11;
    if (width > 9) {
        margin = 11 + (width - 9) / 2;
    }
    age_print_empty(margin, 0);
    printf(ANSI_BOLD "Age (ans)" ANSI_RESET "\n");
}

/* affiche "20-24 ans" */
void age_print_bin_range(int b, int bin_size){
    printf("%d-%d ans", b * bin_size, b * bin_size + bin_size - 1);
}

/* tableau des effectifs par tranche */
void age_print_table(int counts[][NB_USER_TYPES], int nb_bins, int bin_size,
                     int series, char *names[]){
    printf("  " ANSI_BOLD "Tranche d'age  ");
    for (int s = 0; s < series; s++) {
        printf("| %11s ", names[s]);
    }
    if (series > 1) {
        printf("| %11s ", "Total");
    }
    printf(ANSI_RESET "\n  ---------------");
    for (int s = 0; s <= series; s++) {
        if (s < series || series > 1) {
            printf("+-------------");
        }
    }
    printf("\n");

    for (int b = 0; b < nb_bins; b++) {
        int sum = 0;
        printf("  %3d a %3d ans  ", b * bin_size, b * bin_size + bin_size - 1);
        for (int s = 0; s < series; s++) {
            printf("| %11d ", counts[b][s]);
            sum = sum + counts[b][s];
        }
        if (series > 1) {
            printf("| %11d ", sum);
        }
        printf("\n");
    }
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

/* graphique par type (gender_mode = 0) ou par genre (gender_mode = 1)
   une barre par serie, cote a cote dans chaque tranche
   les genres inconnus ne sont pas comptes */
void age_print_chart(AgeNode *head, int type_filter, int gender_filter, int bin_size, int gender_mode){
    int by_type[MAX_BINS][NB_USER_TYPES], by_gender[MAX_BINS][NB_GENDERS];
    int counts[MAX_BINS][NB_USER_TYPES];
    double pct[MAX_BINS][NB_USER_TYPES];
    int index[NB_USER_TYPES];      /* series affichees (numeros dans les tableaux de noms) */
    char *names[NB_USER_TYPES];
    char *colors[NB_USER_TYPES];
    char symbols[NB_USER_TYPES];
    double mean_age[NB_USER_TYPES];
    int series = 0;
    int total = 0, ignored = 0;

    int nb_bins = age_aggregate(head, type_filter, gender_filter, bin_size, by_type, by_gender);

    /* on n'affiche que les series non filtrees */
    if (gender_mode == 0) {
        for (int t = 0; t < NB_USER_TYPES; t++) {
            if (type_filter < 0 || type_filter == t) {
                index[series]  = t;
                names[series]  = AGE_TYPE_NAMES[t];
                colors[series] = AGE_TYPE_COLORS[t];
                symbols[series] = AGE_TYPE_SYMBOLS[t];
                series++;
            }
        }
    } else {
        for (int g = 0; g < 2; g++) {
            if (gender_filter < 0 || gender_filter == g) {
                index[series]  = g;
                names[series]  = AGE_GENDER_NAMES[g];
                colors[series] = AGE_GENDER_COLORS[g];
                symbols[series] = AGE_GENDER_SYMBOLS[g];
                series++;
            }
        }
        for (int b = 0; b < MAX_BINS; b++) {
            ignored = ignored + by_gender[b][2];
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
    /* on enleve les dernieres tranches vides (genres inconnus) */
    int empty = 1;
    while (nb_bins > 0 && empty == 1) {
        for (int s = 0; s < series; s++) {
            if (counts[nb_bins - 1][s] > 0) {
                empty = 0;
            }
        }
        if (empty == 1) {
            nb_bins--;
        }
    }

    printf(ANSI_BOLD ANSI_BRIGHT_CYAN);
    if (gender_mode == 0) {
        printf("\n  Repartition des ages par type d'usager\n");
        printf("  --------------------------------------\n");
    } else {
        printf("\n  Repartition des ages par genre\n");
        printf("  ------------------------------\n");
    }
    printf(ANSI_RESET);
    age_print_settings(type_filter, gender_filter, bin_size);
    if (total == 0) {
        age_print_warning("Aucune personne ne correspond a ces filtres : changez-les avec les options 3 et 4.");
        return;
    }

    /* texte avant le graphique */
    age_mean_ages(head, type_filter, gender_filter, gender_mode, series, index, mean_age);
    printf("\n  Ce graphique montre l'age des " ANSI_BOLD "%d personnes" ANSI_RESET
           " impliquees dans un accident\n", total);
    printf("  (selon les filtres choisis), regroupees par tranches de %d ans.\n", bin_size);
    if (ignored > 0) {
        printf("  %d personne(s) dont le genre n'est pas releve ne sont pas comptees.\n", ignored);
    }
    if (gender_mode == 0) {
        printf("\n  " ANSI_BOLD "Personnes impliquees par type d'usager :" ANSI_RESET "\n");
    } else {
        printf("\n  " ANSI_BOLD "Personnes impliquees par genre :" ANSI_RESET "\n");
    }
    for (int s = 0; s < series; s++) {
        int people = 0;
        for (int b = 0; b < nb_bins; b++) {
            people = people + counts[b][s];
        }
        printf("    ");
        age_print_fill(colors[s], symbols[s], 2);
        printf(" %-10s : %8d personnes (%5.2f%%), age moyen : %.1f ans\n",
               names[s], people, 100.0 * people / total, mean_age[s]);
    }

    printf("\n  " ANSI_BOLD "Nombre de personnes impliquees par tranche d'age :" ANSI_RESET "\n\n");
    age_print_table(counts, nb_bins, bin_size, series, names);

    char *series_name = "type d'usager";
    if (gender_mode == 1) {
        series_name = "genre";
    }
    printf("\n  " ANSI_BOLD "Lecture du graphique :" ANSI_RESET
           " chaque tranche de %d ans a une barre par %s.\n", bin_size, series_name);
    printf("  La hauteur d'une barre donne le pourcentage des %d personnes.\n", total);
    age_print_legend(colors, symbols, names, series);
    printf("\n");

    /* pourcentages et pic de chaque serie */
    int peak[NB_USER_TYPES];
    double peak_pct[NB_USER_TYPES];
    for (int s = 0; s < series; s++) {
        peak[s] = 0;
        peak_pct[s] = 0;
    }
    for (int b = 0; b < nb_bins; b++) {
        for (int s = 0; s < series; s++) {
            pct[b][s] = 100.0 * counts[b][s] / total;
            if (pct[b][s] > peak_pct[s]) {
                peak_pct[s] = pct[b][s];
                peak[s] = b;
            }
        }
    }

    age_draw_chart(pct, nb_bins, bin_size, series, colors, symbols);

    printf("\n");
    for (int s = 0; s < series; s++) {
        printf("  Tranche la plus representee (%s) : ", names[s]);
        age_print_bin_range(peak[s], bin_size);
        printf(" (%.2f%%)\n", peak_pct[s]);
    }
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
    printf(ANSI_BOLD ANSI_BRIGHT_RED);
    printf("\n  +===========================================+\n");
    printf("  |          GRAPHIQUE DES AGES               |\n");
    printf("  +===========================================+\n");
    printf("  |  1 : graphique par type d'usager          |\n");
    printf("  |  2 : graphique par genre                  |\n");
    printf("  |  3 : filtre type d'usager                 |\n");
    printf("  |  4 : filtre genre                         |\n");
    printf("  |  5 : taille des tranches d'age            |\n");
    printf("  |  X : quitter                              |\n");
    printf("  +===========================================+\n");
    printf(ANSI_RESET);
    age_print_settings(type_filter, gender_filter, bin_size);
    printf("  Choix : ");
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
    printf("  Choix : ");
    fflush(stdout);

    if (age_read_input(input) == 0) {
        return current;
    }
    if (age_read_int_field(input, &choice) != FIELD_OK || choice < min || choice > nb) {
        printf("\n");
        age_print_warning("Choix invalide : tapez un des numeros proposes. Rien n'a change.");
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
            age_print_chart(head, type_filter, gender_filter, AGE_BIN_SIZES[bin_index], 0);
        } else if (strcmp(input, "2") == 0) {
            age_print_chart(head, type_filter, gender_filter, AGE_BIN_SIZES[bin_index], 1);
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
            printf("\n");
            age_print_warning("Choix invalide : tapez 1, 2, 3, 4, 5 ou X puis Entree.");
        }
    }

    age_free_list(head);
}
