
all : crashTech

.INTERMEDIATE : fichiers/main.o fichiers/crash_data.o fichiers/age_data.o fichiers/year_data.o

fichiers/main.o : fichiers/main.c fichiers/main.h fichiers/year_data.h fichiers/age_data.h fichiers/crash_data.h fichiers/constante.h
	gcc -o fichiers/main.o -c fichiers/main.c

fichiers/crash_data.o : fichiers/crash_data.c fichiers/crash_data.h fichiers/constante.h
	gcc -o fichiers/crash_data.o -c fichiers/crash_data.c

fichiers/age_data.o : fichiers/age_data.c fichiers/age_data.h fichiers/constante.h
	gcc -o fichiers/age_data.o -c fichiers/age_data.c

fichiers/year_data.o : fichiers/year_data.c fichiers/year_data.h fichiers/constante.h
	gcc -o fichiers/year_data.o -c fichiers/year_data.c

crashTech : fichiers/main.o fichiers/crash_data.o fichiers/age_data.o fichiers/year_data.o
	gcc fichiers/main.o fichiers/crash_data.o fichiers/age_data.o fichiers/year_data.o -o crashTech
