#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "crash_data.h"
#include "main.h"
#include "constante.h"

/* Colonnes du CSV :
   year;collision_id;vehicle_id;location;user_type;severity;gender;birth_year;purpose */
#define COL_YEAR        0
#define COL_COLLISION   1
#define COL_VEHICLE     2
#define COL_USER_TYPE   4
#define COL_SEVERITY    5
#define COL_GENDER      6
#define COL_BIRTH_YEAR  7
#define COL_PURPOSE     8
#define NB_COLUMNS      9

#define KEY_FACTOR      100000000ULL    /* collision_id sur 8 chiffres */
#define AGE_UNKNOWN     255


/* Affiche une erreur et arrete le programme */
void error(char *message) {
    fprintf(stderr, "Erreur : %s\n", message);
    exit(EXIT_FAILURE);
}


/* ---------- AVL ---------- */

int max(int a, int b) {
    if (a > b) return a;
    return b;
}

int height(CrashNode *n) {
    if (n == NULL) return 0;
    return n->height;
}

void updateHeight(CrashNode *n) {
    n->height = 1 + max(height(n->left), height(n->right));
}

int balance(CrashNode *n) {
    return height(n->left) - height(n->right);
}

CrashNode *createNode(unsigned long long key) {
    CrashNode *node = malloc(sizeof(CrashNode));
    if (node == NULL) error("allocation memoire impossible");

    node->key = key;
    node->vehicles = NULL;
    node->height = 1;
    node->left = NULL;
    node->right = NULL;
    return node;
}

CrashNode *rotationLeft(CrashNode *a) {
    CrashNode *pivot = a->right;
    a->right = pivot->left;
    pivot->left = a;
    updateHeight(a);
    updateHeight(pivot);
    return pivot;
}

CrashNode *rotationRight(CrashNode *a) {
    CrashNode *pivot = a->left;
    a->left = pivot->right;
    pivot->right = a;
    updateHeight(a);
    updateHeight(pivot);
    return pivot;
}

CrashNode *doubleRotationLeft(CrashNode *a) {
    a->right = rotationRight(a->right);
    return rotationLeft(a);
}

CrashNode *doubleRotationRight(CrashNode *a) {
    a->left = rotationLeft(a->left);
    return rotationRight(a);
}

/* Reequilibre le noeud a si besoin */
CrashNode *rebalance(CrashNode *a) {
    updateHeight(a);
    int eq = balance(a);

    if (eq > 1) {                           /* trop lourd a gauche */
        if (balance(a->left) < 0)
            return doubleRotationRight(a);
        return rotationRight(a);
    }
    if (eq < -1) {                          /* trop lourd a droite */
        if (balance(a->right) > 0)
            return doubleRotationLeft(a);
        return rotationLeft(a);
    }
    return a;
}

CrashNode *insertNode(CrashNode *root, CrashNode *node) {
    if (root == NULL) return node;

    if (node->key < root->key)
        root->left = insertNode(root->left, node);
    else
        root->right = insertNode(root->right, node);

    return rebalance(root);
}

CrashNode *searchNode(CrashNode *root, unsigned long long key) {
    if (root == NULL) return NULL;
    if (key == root->key) return root;
    if (key < root->key) return searchNode(root->left, key);
    return searchNode(root->right, key);
}


/* ---------- listes chainees ---------- */

/* Cherche le vehicule dans l'accident, le cree s'il n'existe pas */
VehicleNode *findOrAddVehicle(CrashNode *crash, char *vehicle_id, int purpose) {
    VehicleNode *v = crash->vehicles;
    while (v != NULL) {
        if (strcmp(v->vehicle_id, vehicle_id) == 0) return v;
        v = v->next;
    }

    v = malloc(sizeof(VehicleNode));
    if (v == NULL) error("allocation memoire impossible");

    strncpy(v->vehicle_id, vehicle_id, VEHICLE_ID_SIZE - 1);
    v->vehicle_id[VEHICLE_ID_SIZE - 1] = '\0';
    v->purpose = purpose;
    v->victims = NULL;
    v->next = crash->vehicles;              /* ajout en tete */
    crash->vehicles = v;
    return v;
}

void addVictim(VehicleNode *v, int age, int gender, int user_type, int severity) {
    VictimNode *p = malloc(sizeof(VictimNode));
    if (p == NULL) error("allocation memoire impossible");

    p->age = age;
    p->gender = gender;
    p->user_type = user_type;
    p->severity = severity;
    p->next = v->victims;                   /* ajout en tete */
    v->victims = p;
}


/* ---------- lecture du CSV ---------- */

/* Decoupe la ligne en champs separes par ';'
   (on n'utilise pas strtok car il saute les champs vides) */
int splitLine(char *line, char *fields[]) {
    int n = 0;
    fields[n] = line;
    n++;
    while (*line != '\0' && n < NB_COLUMNS) {
        if (*line == ';') {
            *line = '\0';
            fields[n] = line + 1;
            n++;
        }
        line++;
    }
    return n;
}

CrashNode *processLine(CrashNode *root, char *line) {
    char *fields[NB_COLUMNS];

    line[strcspn(line, "\r\n")] = '\0';     /* enleve le retour a la ligne */
    if (line[0] == '\0') return root;       /* ligne vide : on ignore */

    if (splitLine(line, fields) < NB_COLUMNS)
        error("ligne incomplete dans le fichier");

    int year = atoi(fields[COL_YEAR]);
    long collision = atol(fields[COL_COLLISION]);
    if (year <= 0 || collision < 0 || collision >= KEY_FACTOR)
        error("annee ou collision_id invalide dans le fichier");

    /* age au moment de l'accident */
    int age = year - atoi(fields[COL_BIRTH_YEAR]);
    if (age < 0 || age > 120) age = AGE_UNKNOWN;

    unsigned long long key = year * KEY_FACTOR + collision;

    CrashNode *crash = searchNode(root, key);
    if (crash == NULL) {
        crash = createNode(key);
        root = insertNode(root, crash);
    }

    VehicleNode *v = findOrAddVehicle(crash, fields[COL_VEHICLE], atoi(fields[COL_PURPOSE]));
    addVictim(v, age, atoi(fields[COL_GENDER]), atoi(fields[COL_USER_TYPE]),
              atoi(fields[COL_SEVERITY]));
    return root;
}


/* ---------- affichage ---------- */

void printSeverity(int s) {
    if (s == 1) printf(ANSI_BRIGHT_GREEN "indemne" ANSI_RESET);
    else if (s == 2) printf(ANSI_BLACK "tue" ANSI_RESET);
    else if (s == 3) printf(ANSI_BRIGHT_MAGENTA "blesse grave" ANSI_RESET);
    else if (s == 4) printf(ANSI_YELLOW "blesse leger" ANSI_RESET);
    else printf("inconnu");
}

void printGender(int g) {
    if (g == 1) printf("masculin");
    else if (g == 2) printf("feminin");
    else printf("non releve");
}

void printPurpose(int p) {
    if (p == 1) printf("domicile - travail");
    else if (p == 2) printf("domicile - ecole");
    else if (p == 3) printf("courses");
    else if (p == 4) printf("deplacement professionnel");
    else if (p == 5) printf("loisirs");
    else if (p <= 0) printf("non renseigne");
    else printf("autre");
}

void printCrash(CrashNode *crash) {
    printf(ANSI_BOLD ANSI_BRIGHT_CYAN);
    printf(" \n \n");
    printf("               Accident %llu\n", crash->key);
    printf(ANSI_RESET);
    printf("  +===========================================+\n");

    VehicleNode *v = crash->vehicles;
    while (v != NULL) {
        printf(ANSI_BOLD "  Vehicule %s" ANSI_RESET " - trajet : ", v->vehicle_id);
        printPurpose(v->purpose);
        printf("\n");

        VictimNode *p = v->victims;
        while (p != NULL) {
            if (p->age == AGE_UNKNOWN)
                printf("    - age : inconnu");
            else
                printf("    - age : %d ans", p->age);
            printf(" | genre : ");
            printGender(p->gender);
            printf(" | gravite : ");
            printSeverity(p->severity);
            printf("\n");
            p = p->next;
        }
        printf("\n");
        v = v->next;
    }

    printf("  +===========================================+\n");
}


/* ---------- liberation memoire ---------- */

void freeTree(CrashNode *a) {
    if (a == NULL) return;
    freeTree(a->left);
    freeTree(a->right);

    VehicleNode *v = a->vehicles;
    while (v != NULL) {
        VictimNode *p = v->victims;
        while (p != NULL) {
            VictimNode *nextP = p->next;
            free(p);
            p = nextP;
        }
        VehicleNode *nextV = v->next;
        free(v);
        v = nextV;
    }
    free(a);
}


/* ---------- fonction appelee par le main ---------- */

void crash_data(char *fichier) {
    FILE *fp = fopen(fichier, "r");
    if (fp == NULL) {
        fprintf(stderr, "Fichier introuvable : impossible d'ouvrir le fichier \"%s\".\n", fichier);
        exit(EXIT_FAILURE);
    }

    char buf[1024];
    CrashNode *root = NULL;

    fgets(buf, sizeof(buf), fp);            /* on saute la ligne d'en-tete */
    while (fgets(buf, sizeof(buf), fp)) {
        root = processLine(root, buf);
    }
    fclose(fp);

    if (root == NULL) error("aucune donnee dans le fichier");

    printf(ANSI_BOLD);
    printf("  +===========================================+\n");
    printf("  |                                           |\n");
    printf("  |     Quel accident voulez-vous regarder ?  |\n");
    printf("  |                                           |\n");
    printf("  |      Recherche par annee et collision_id  |\n");
    printf("  |             X pour quitter                |\n");
    printf("  +===========================================+\n");
    printf(ANSI_RESET);

    while (1) {
        char input[16];
        char *endptr;

        printf("\nAnnee (%d-%d) ou X pour quitter : ", YEAR_MIN, YEAR_MAX);
        if (scanf("%15s", input) != 1) break;       /* fin de saisie (Ctrl+D) */
        if (strcmp(input, "x") == 0 || strcmp(input, "X") == 0) break;

        long year = strtol(input, &endptr, 10);
        if (*endptr != '\0') {
            printf("Saisie invalide : entrez une annee ou X.\n");
            continue;
        }
        if (year < YEAR_MIN || year > YEAR_MAX) {
            printf("Annee hors bornes (%d-%d).\n", YEAR_MIN, YEAR_MAX);
            continue;
        }

        printf("ID de l'accident (collision_id) ou X pour quitter : ");
        if (scanf("%15s", input) != 1) break;
        if (strcmp(input, "x") == 0 || strcmp(input, "X") == 0) break;

        long id = strtol(input, &endptr, 10);
        if (*endptr != '\0') {
            printf("Saisie invalide : entrez un ID ou X.\n");
            continue;
        }
        if (id < 0 || id >= KEY_FACTOR) {
            printf("ID hors bornes.\n");
            continue;
        }

        CrashNode *found = searchNode(root, year * KEY_FACTOR + id);
        if (found == NULL)
            printf("  Aucun accident ne correspond a la recherche.\n");
        else
            printCrash(found);
    }

    freeTree(root);
}