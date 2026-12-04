#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "crash_data.h"

/* Colonnes du CSV :
   year;collision_id;vehicle_id;location;user_type;severity;gender;birth_year;purpose */
#define COL_YEAR        0
#define COL_COLLISION   1
#define COL_VEHICLE     2
#define COL_LOCATION    3
#define COL_USER_TYPE   4
#define COL_SEVERITY    5
#define COL_GENDER      6
#define COL_BIRTH_YEAR  7
#define COL_PURPOSE     8
#define NB_COLUMNS      9

#define KEY_FACTOR      100000000ULL   /* collision_id sur 8 chiffres */
#define AGE_UNKNOWN     255
#define MAX_AGE         120

/* ---------- gestion d'erreur ---------- */

static void fatalError(const char *message, long line) {
    if (line > 0)
        fprintf(stderr, "Erreur (ligne %ld du fichier) : %s\n", line, message);
    else
        fprintf(stderr, "Erreur : %s\n", message);
    exit(1);        /* pas besoin de liberer la memoire en cas d'erreur */
}

/* ---------- outils AVL ---------- */

static int max(int a, int b) { return a > b ? a : b; }

static int height(CrashNode *n) {
    if (n == NULL) return 0;
    return n->height;
}

static void updateHeight(CrashNode *n) {
    n->height = 1 + max(height(n->left), height(n->right));
}

static int balance(CrashNode *n) {
    if (n == NULL) return 0;
    return height(n->left) - height(n->right);
}

static CrashNode *createNode(unsigned long long key) {
    CrashNode *node = malloc(sizeof(CrashNode));
    if (node == NULL) fatalError("allocation memoire impossible", 0);

    node->key = key;
    node->vehicles = NULL;
    node->height = 1;           /* une feuille a une hauteur de 1 */
    node->left = NULL;
    node->right = NULL;
    return node;
}

/* ---------- rotations ---------- */

static CrashNode *rotationLeft(CrashNode *a) {
    CrashNode *pivot = a->right;
    a->right = pivot->left;
    pivot->left = a;
    updateHeight(a);            /* d'abord a (devenu fils), puis le pivot */
    updateHeight(pivot);
    return pivot;
}

static CrashNode *rotationRight(CrashNode *a) {
    CrashNode *pivot = a->left;
    a->left = pivot->right;
    pivot->right = a;
    updateHeight(a);
    updateHeight(pivot);
    return pivot;
}

static CrashNode *doubleRotationLeft(CrashNode *a) {
    a->right = rotationRight(a->right);
    return rotationLeft(a);
}

static CrashNode *doubleRotationRight(CrashNode *a) {
    a->left = rotationLeft(a->left);
    return rotationRight(a);
}

/* Reequilibre le noeud a si necessaire et renvoie la nouvelle racine */
static CrashNode *rebalance(CrashNode *a) {
    updateHeight(a);
    int eq = balance(a);

    if (eq > 1) {                           /* trop lourd a gauche */
        if (balance(a->left) >= 0)
            return rotationRight(a);
        return doubleRotationRight(a);
    }
    if (eq < -1) {                          /* trop lourd a droite */
        if (balance(a->right) <= 0)
            return rotationLeft(a);
        return doubleRotationLeft(a);
    }
    return a;
}

/* ---------- insertion / recherche ---------- */

static CrashNode *insertNode(CrashNode *root, CrashNode *node) {
    if (root == NULL) return node;

    if (node->key < root->key)
        root->left = insertNode(root->left, node);
    else
        root->right = insertNode(root->right, node);

    return rebalance(root);
}

static CrashNode *searchNode(CrashNode *root, unsigned long long key) {
    if (root == NULL) return NULL;
    if (key == root->key) return root;
    if (key < root->key) return searchNode(root->left, key);
    return searchNode(root->right, key);
}

/* ---------- listes chainees : vehicules et victimes ---------- */

/* Cherche le vehicule dans l'accident, le cree s'il n'existe pas */
static VehicleNode *findOrAddVehicle(CrashNode *crash, const char *vehicle_id, int purpose) {
    VehicleNode *v = crash->vehicles;
    while (v != NULL) {
        if (strcmp(v->vehicle_id, vehicle_id) == 0) return v;
        v = v->next;
    }

    v = malloc(sizeof(VehicleNode));
    if (v == NULL) fatalError("allocation memoire impossible", 0);

    strncpy(v->vehicle_id, vehicle_id, VEHICLE_ID_SIZE - 1);
    v->vehicle_id[VEHICLE_ID_SIZE - 1] = '\0';
    v->purpose = (signed char)purpose;
    v->victims = NULL;
    v->next = crash->vehicles;              /* ajout en tete */
    crash->vehicles = v;
    return v;
}

static void addVictim(VehicleNode *v, int age, int gender, int user_type, int severity) {
    VictimNode *p = malloc(sizeof(VictimNode));
    if (p == NULL) fatalError("allocation memoire impossible", 0);

    p->age = (unsigned char)age;
    p->gender = (unsigned char)gender;
    p->user_type = (unsigned char)user_type;
    p->severity = (unsigned char)severity;
    p->next = v->victims;                   /* ajout en tete */
    v->victims = p;
}

/* ---------- lecture du CSV ---------- */

/* Decoupe la ligne en champs separes par ';' (strtok saute les champs vides) */
static int splitLine(char *line, char *fields[], int max_fields) {
    int n = 0;
    fields[n++] = line;
    while (*line != '\0' && n < max_fields) {
        if (*line == ';') {
            *line = '\0';
            fields[n++] = line + 1;
        }
        line++;
    }
    return n;
}

static CrashNode *processLine(CrashNode *root, char *line, long line_number) {
    char *fields[NB_COLUMNS];

    line[strcspn(line, "\r\n")] = '\0';     /* enleve le retour a la ligne */
    if (line[0] == '\0') return root;       /* ligne vide ignoree */

    if (splitLine(line, fields, NB_COLUMNS) < NB_COLUMNS)
        fatalError("ligne incomplete (9 colonnes attendues)", line_number);

    int year = atoi(fields[COL_YEAR]);
    long collision = atol(fields[COL_COLLISION]);
    if (year <= 0)
        fatalError("annee invalide", line_number);
    if (collision < 0 || collision >= (long)KEY_FACTOR)
        fatalError("collision_id invalide", line_number);

    /* age au moment de l'accident, inconnu si incoherent */
    int age = year - atoi(fields[COL_BIRTH_YEAR]);
    if (age < 0 || age > MAX_AGE) age = AGE_UNKNOWN;

    unsigned long long key = (unsigned long long)year * KEY_FACTOR + (unsigned long long)collision;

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

static CrashNode *loadFile(const char *file_name) {
    FILE *fp = fopen(file_name, "r");
    if (fp == NULL) fatalError("impossible d'ouvrir le fichier de donnees", 0);

    char buf[1024];
    long line_number = 1;
    CrashNode *root = NULL;

    if (fgets(buf, sizeof(buf), fp) == NULL)    /* ligne d'en-tete */
        fatalError("fichier vide", 0);

    while (fgets(buf, sizeof(buf), fp)) {
        line_number++;
        root = processLine(root, buf, line_number);
    }
    fclose(fp);

    if (root == NULL) fatalError("aucune donnee dans le fichier", 0);
    return root;
}

/* ---------- affichage ---------- */

static const char *severityText(int s) {
    switch (s) {
        case 1: return "indemne";
        case 2: return "tue";
        case 3: return "blesse grave";
        case 4: return "blesse leger";
        default: return "inconnu";
    }
}

static const char *genderText(int g) {
    switch (g) {
        case 1: return "masculin";
        case 2: return "feminin";
        default: return "non releve";
    }
}

static const char *purposeText(int p) {
    switch (p) {
        case 1: return "domicile - travail";
        case 2: return "domicile - ecole";
        case 3: return "courses";
        case 4: return "deplacement professionnel";
        case 5: return "loisirs";
        case -1:
        case 0: return "non renseigne";
        default: return "autre";
    }
}

static void printCrash(CrashNode *crash) {
    unsigned long long year = crash->key / KEY_FACTOR;
    unsigned long long id = crash->key % KEY_FACTOR;

    printf("\n===== Accident %llu (annee %llu, id %08llu) =====\n", crash->key, year, id);

    for (VehicleNode *v = crash->vehicles; v != NULL; v = v->next) {
        printf("\nVehicule %s - trajet : %s\n", v->vehicle_id, purposeText(v->purpose));
        for (VictimNode *p = v->victims; p != NULL; p = p->next) {
            if (p->age == AGE_UNKNOWN)
                printf("   - age : inconnu");
            else
                printf("   - age : %d ans", p->age);
            printf(" | genre : %s | gravite : %s\n", genderText(p->gender), severityText(p->severity));
        }
    }
}

/* ---------- liberation memoire ---------- */

static void freeTree(CrashNode *a) {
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

/* ---------- saisie utilisateur ---------- */

/* Renvoie 1 si un nombre a ete lu, 0 si saisie invalide, -1 si fin de saisie */
static int askNumber(const char *message, long *value) {
    char buf[64];
    char *end;

    printf("%s", message);
    if (fgets(buf, sizeof(buf), stdin) == NULL) return -1;

    *value = strtol(buf, &end, 10);
    if (end == buf) return 0;
    return 1;
}

/* ---------- fonction appelee par le main ---------- */

void crash_data(char *fichier) {
    CrashNode *root = loadFile(fichier);

    printf("Donnees chargees. Recherche d'un accident.\n");

    while (1) {
        long year, id;
        int r = askNumber("\nAnnee de l'accident (0 pour quitter) : ", &year);
        if (r == -1) break;
        if (r == 0) { printf("Saisie invalide.\n"); continue; }
        if (year == 0) break;

        r = askNumber("ID de l'accident (collision_id) : ", &id);
        if (r == -1) break;
        if (r == 0 || id < 0 || id >= (long)KEY_FACTOR) {
            printf("ID invalide.\n");
            continue;
        }

        unsigned long long key = (unsigned long long)year * KEY_FACTOR + (unsigned long long)id;
        CrashNode *found = searchNode(root, key);

        if (found == NULL)
            printf("Aucun accident ne correspond a la recherche.\n");
        else
            printCrash(found);
    }

    freeTree(root);
}