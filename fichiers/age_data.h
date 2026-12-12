#ifndef age_data_h  // si l'etiquette n'est pas encore creee, le compilateur entre dans le fichier
#define age_data_h  // cree l'etiquette pour marquer que le fichier a deja ete lu

#define AGE_MAX 120 // definit la limite d'age max acceptee par le programme

#define NB_USER_TYPES 3 // fixe le nb de categories d'usagers : 0=conducteur, 1=passager, 2=pieton
#define NB_GENDERS 3 // fixe le nb de categories de genre : 0=H, 1=F, 2=non releve

void age_data(char *file); // declare la fonction principale accessible depuis main.c

// structure d'un maillon de la liste chainee
typedef struct AgeNode {
    unsigned char age; // stocke l'age represente par ce maillon (0 a 120)
    int count[NB_USER_TYPES][NB_GENDERS]; // tableau 2D (3 types x 3 genres) comptant les victimes
    struct AgeNode *next; // pointeur vers le maillon suivant (age plus petit)
} AgeNode;

#endif // fin de la garde d'inclusion
