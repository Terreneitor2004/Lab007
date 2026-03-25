#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include "bridge.h"

int main(void)
{
    srand((unsigned)time(NULL));

    //Inicializar puente
    Bridge bridge;
    bridge_init(&bridge);

    //Crear hilos estudiantes 
    pthread_t threads[NUM_STUDENTS];

    for (int i = 0; i < NUM_STUDENTS; i++) {
        StudentArg *arg = malloc(sizeof(StudentArg));
        arg->id        = i + 1;
        arg->direction = rand() % 2;
        arg->bridge    = &bridge;

        pthread_create(&threads[i], NULL, student_thread, arg);
    }

    // Esperar a que todos terminen
    for (int i = 0; i < NUM_STUDENTS; i++)
        pthread_join(threads[i], NULL);

    //Reporte final
    double avg = (bridge.total_crossed > 0)
                 ? bridge.total_wait / bridge.total_crossed
                 : 0.0;

    printf("  Estudiantes que cruzaron : %d\n", bridge.total_crossed);
    printf("  Tiempo promedio de espera: %.2f s\n", avg);

    bridge_destroy(&bridge);
    return 0;
}