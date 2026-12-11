all: exec

crash_data.o: crash_data.c crash_data.h
    gcc -c crash_data.c -o crash_datao

age_data.o: age_data.c age_data.h
    gcc -c age_data.c -o age_data.o

year_data.o: year_data.c year_data.h
    gcc -c year_data.c -o year_data.o

main.o: main.c year_data.h age_data.h crash_data.h 
    gcc -c main.c -o main.o

exec: main.o year_data.o age_data.o crash_data.o
    gcc main.o year_data.o age_data.o crash_data.o -o exec

clean:
    rm exec
    rm *.o