#ifndef BRIDGE_H
#define BRIDGE_H

#include <pthread.h>
#include <time.h>

#define MAX_ON_BRIDGE  4
#define NUM_STUDENTS   10
#define DIR_RIGHT      0
#define DIR_LEFT       1

// Estructura del puente
typedef struct {
    int     on_bridge;          
    int     direction;          
    int     waiting[2];         
    double  total_wait;         
    int     total_crossed;     

    pthread_mutex_t lock;
    pthread_cond_t  cond;
} Bridge;

// Argumento de cada hilo 
typedef struct {
    int     id;
    int     direction;
    Bridge *bridge;
} StudentArg;

void bridge_init(Bridge *b);
void bridge_destroy(Bridge *b);
void accessBridge(int id, int dir, Bridge *b, struct timespec *wait_start);
void exitBridge(int id, Bridge *b);
void *student_thread(void *arg);

#endif 