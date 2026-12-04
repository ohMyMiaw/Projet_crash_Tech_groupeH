#ifndef crash_data_h
#define crash_data_h

#define VEHICLE_ID_SIZE 8          /* "A01" + '\0', avec de la marge */

/* Victime d'un véhicule (liste chaînée) */
typedef struct VictimNode {
    unsigned char age;             /* 255 = age inconnu */
    unsigned char gender;
    unsigned char user_type;
    unsigned char severity;

    struct VictimNode *next;
} VictimNode;

/* Véhicule d'un accident (liste chaînée) */
typedef struct VehicleNode {
    char vehicle_id[VEHICLE_ID_SIZE];
    signed char purpose;           /* peut valoir -1 */

    VictimNode *victims;

    struct VehicleNode *next;
} VehicleNode;

/* Noeud de l'AVL : un accident unique */
typedef struct CrashNode {
    unsigned long long key;        /* year * 100000000 + collision_id */

    VehicleNode *vehicles;

    int height;

    struct CrashNode *left;
    struct CrashNode *right;
} CrashNode;

void crash_data(char *fichier);

#endif