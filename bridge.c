#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "bridge.h"


void bridge_init(Bridge *b)
{
    b->on_bridge     = 0;
    b->direction     = -1;
    b->waiting[0]    = 0;
    b->waiting[1]    = 0;
    b->total_wait    = 0.0;
    b->total_crossed = 0;
    pthread_mutex_init(&b->lock, NULL);
    pthread_cond_init (&b->cond, NULL);
}

void bridge_destroy(Bridge *b)
{
    pthread_mutex_destroy(&b->lock);
    pthread_cond_destroy (&b->cond);
}


    // accessBridge
    // Bloquea al estudiante hasta que pueda entrar
    // el puente está libre, O 
    // va en la misma dirección Y hay espacio (< 4)
 
void accessBridge(int id, int dir, Bridge *b, struct timespec *wait_start)
{
    const char *dir_str = (dir == DIR_RIGHT) ? "Right" : "Left";

    pthread_mutex_lock(&b->lock);

    b->waiting[dir]++;

    // esperar mientras no se puede entrar 
    while (b->on_bridge == MAX_ON_BRIDGE ||
          (b->on_bridge > 0 && b->direction != dir))
    {
        pthread_cond_wait(&b->cond, &b->lock);
    }

    b->waiting[dir]--;
    b->on_bridge++;
    b->direction = dir;

    // calcular tiempo de espera desde la llegada 
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    double wait_sec = (now.tv_sec  - wait_start->tv_sec) +
                      (now.tv_nsec - wait_start->tv_nsec) / 1e9;
    b->total_wait    += wait_sec;
    b->total_crossed += 1;

    printf("Inge %02d crosses to the %s (on bridge: %d)\n",
           id, dir_str, b->on_bridge);

    pthread_mutex_unlock(&b->lock);
}


 //  exitBridge
 // El estudiante sale; si el puente queda vacío se libera
 //  la dirección y se despiertan todos los hilos en espera.
void exitBridge(int id, Bridge *b)
{
    pthread_mutex_lock(&b->lock);

    b->on_bridge--;

    if (b->on_bridge == 0)
        b->direction = -1;  // puente libre 

    printf("Inge %02d exits bridge (on bridge: %d)\n", id, b->on_bridge);

    pthread_cond_broadcast(&b->cond);

    pthread_mutex_unlock(&b->lock);
}


 // cada hilo espera un tiempo aleatorio llega al puente
 //  cruza y sale.
void *student_thread(void *arg)
{
    StudentArg *s       = (StudentArg *)arg;
    const char *dir_str = (s->direction == DIR_RIGHT) ? "Right" : "Left";

    sleep(rand() % 6);

    printf("Inge %02d arrives wanting to go %s\n", s->id, dir_str);

    // registrar momento de llegada
    struct timespec arrival;
    clock_gettime(CLOCK_MONOTONIC, &arrival);

    accessBridge(s->id, s->direction, s->bridge, &arrival);

    // tiempo de cruce 
    sleep(1 + rand() % 3);

    exitBridge(s->id, s->bridge);

    free(s);
    return NULL;
}