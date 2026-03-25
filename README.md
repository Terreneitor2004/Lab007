# Lab007 – Condition Variables
## Zombie Bridge Crossing Challenge

---
## Descripción del problema

La universidad fue invadida por zombies. Para llegar al salón, los estudiantes
deben cruzar un puente angosto que tiene dos restricciones críticas:

- Solo soporta tráfico en **una dirección a la vez**.
- Tiene una **capacidad máxima de 4 personas** simultáneas.

Cada estudiante es un hilo independiente que llega en un momento distinto y
quiere cruzar en una dirección aleatoria. El reto es coordinar el acceso al
puente de forma segura, sin que dos direcciones choquen ni se supere la
capacidad, evitando así condiciones de carrera.

---

## Teoria del lab 

### Hilos (Threads)

Un **hilo** es la unidad mínima de ejecución dentro de un proceso. A diferencia
de los procesos, los hilos comparten el mismo espacio de memoria, lo que
permite comunicación directa entre ellos, pero también introduce el riesgo de
accesos simultáneos a datos compartidos.

En C con POSIX, los hilos se crean con:

```c
pthread_create(&tid, NULL, funcion, argumento);
pthread_join(tid, NULL); // esperar a que termine
```

En este lab, cada estudiante es un hilo que ejecuta `student_thread()` de
forma concurrente con los demás.

---

### Condiciones de carrera

Una **condición de carrera** (race condition) ocurre cuando dos o más hilos
acceden y modifican datos compartidos al mismo tiempo, y el resultado depende
del orden de ejecución — que el sistema operativo no garantiza.

**Ejemplo sin sincronización:**

```
Hilo A lee on_bridge = 3
Hilo B lee on_bridge = 3
Hilo A escribe on_bridge = 4   ← ambos creen que son el 4to
Hilo B escribe on_bridge = 4   ← el puente ahora tiene 5, pero dice 4
```

Esto rompe la invariante del puente. Para evitarlo se usan mecanismos de
sincronización.

---

### Mutex

Un **mutex** (mutual exclusion) es un candado que garantiza que solo un hilo
a la vez pueda ejecutar una sección crítica de código.

```c
pthread_mutex_lock(&lock);
// ── sección crítica ──
// solo un hilo a la vez puede estar aquí
pthread_mutex_unlock(&lock);
```

Todo hilo que intente hacer `lock` mientras otro lo tiene tomado quedará
bloqueado hasta que el primero haga `unlock`.

En este lab, el mutex protege el estado del puente: `on_bridge`, `direction`
y los contadores de espera.

---

### Condition Variables

Un **mutex** por sí solo no es suficiente cuando un hilo necesita *esperar a
que se cumpla una condición* antes de continuar. Para eso existen las
**condition variables (CV)**.

Una CV permite que un hilo:

1. **Libere el mutex temporalmente** y se duerma hasta que otro hilo lo
   despierte (`pthread_cond_wait`).
2. **Sea despertado** por otro hilo que señale que algo cambió
   (`pthread_cond_signal` o `pthread_cond_broadcast`).

```c
// Hilo que espera
pthread_mutex_lock(&lock);
while (!condicion_cumplida) {
    pthread_cond_wait(&cond, &lock); // libera el lock y duerme
}
// condicion_cumplida == true, continuar
pthread_mutex_unlock(&lock);

// Hilo que notifica
pthread_mutex_lock(&lock);
// cambiar estado...
pthread_cond_broadcast(&cond); // despertar a todos los que esperan
pthread_mutex_unlock(&lock);
```

La diferencia entre `signal` y `broadcast`:
- `pthread_cond_signal`    — despierta a **uno** de los hilos en espera.
- `pthread_cond_broadcast` — despierta a **todos** los hilos en espera.

En este lab se usa `broadcast` porque cuando alguien sale del puente, pueden
existir múltiples hilos esperando en ambas direcciones y todos deben
re-evaluar si ya pueden entrar.

---

### ¿Por qué un `while` y no un `if`?

Este es uno de los errores más comunes al usar condition variables.

```c
// INCORRECTO – usar if
if (b->on_bridge == MAX_ON_BRIDGE || ...) {
    pthread_cond_wait(&cond, &lock);
}
// el hilo asume que la condición ya se cumple, pero puede no ser así

// CORRECTO – usar while
while (b->on_bridge == MAX_ON_BRIDGE || ...) {
    pthread_cond_wait(&cond, &lock);
}
// el hilo vuelve a verificar la condición cada vez que despierta
```

Cuando se usa `broadcast`, **todos** los hilos despiertan, pero solo
algunos podrán entrar realmente (por ejemplo, si solo hay 1 espacio libre,
solo 1 debería pasar). El `while` obliga a cada hilo a verificar la
condición nuevamente antes de proceder.

Además, los sistemas operativos pueden producir **spurious wakeups**: el hilo
despierta sin que nadie lo haya señalado explícitamente. El `while` también
protege contra este comportamiento.

---

## Estructura del proyecto

```
lab007/
├── main.c      # Punto de entrada: crea hilos y muestra reporte final
├── bridge.c    # Lógica de sincronización: accessBridge / exitBridge
├── bridge.h    # Estructuras, constantes y prototipos
├── Makefile    # Compilación del proyecto
└── README.md   # Este archivo
```

---

## Explicación del código

### `bridge.h` – Definiciones y estructuras

Define las constantes del sistema y las dos estructuras principales.

```c
#define MAX_ON_BRIDGE  4   // capacidad máxima del puente
#define NUM_STUDENTS   10  // número de hilos a crear
#define DIR_RIGHT      0
#define DIR_LEFT       1
```

**`Bridge`** — representa el estado compartido del puente. Todo hilo que
quiera leer o modificar estos campos debe primero tomar el mutex:

```c
typedef struct {
    int     on_bridge;      // cuántos están cruzando ahora
    int     direction;      // dirección actual (-1 = libre)
    int     waiting[2];     // cuántos esperan por cada dirección
    double  total_wait;     // suma de tiempos de espera (para el promedio)
    int     total_crossed;  // total de estudiantes que cruzaron
    pthread_mutex_t lock;
    pthread_cond_t  cond;
} Bridge;
```

**`StudentArg`** — datos que se le pasan a cada hilo al crearlo. Se usa
`malloc` para que cada hilo tenga su propia copia independiente en el heap:

```c
typedef struct {
    int     id;         // número del estudiante (01–10)
    int     direction;  // dirección asignada aleatoriamente
    Bridge *bridge;     // puntero al puente compartido
} StudentArg;
```

---

### `bridge.c` – Lógica de sincronización

#### `bridge_init()` y `bridge_destroy()`

Inicializan y limpian correctamente el mutex y la condition variable.
Siempre se deben destruir al final para liberar los recursos del sistema
operativo.

```c
void bridge_init(Bridge *b) {
    b->on_bridge  = 0;
    b->direction  = -1;   // -1 significa que el puente está libre
    ...
    pthread_mutex_init(&b->lock, NULL);
    pthread_cond_init (&b->cond, NULL);
}
```

---

#### `accessBridge()` – Entrar al puente

Esta es la función más importante del lab. El hilo debe esperar si:
- El puente ya tiene 4 personas (`on_bridge == MAX_ON_BRIDGE`), o
- El puente va en dirección contraria (`direction != dir`).

```c
void accessBridge(int id, int dir, Bridge *b, struct timespec *wait_start)
{
    pthread_mutex_lock(&b->lock);
    b->waiting[dir]++;

    while (b->on_bridge == MAX_ON_BRIDGE ||
          (b->on_bridge > 0 && b->direction != dir))
    {
        pthread_cond_wait(&b->cond, &b->lock);
        // el hilo duerme y libera el mutex automáticamente
        // cuando despierta, vuelve a adquirir el mutex y re-evalúa
    }

    b->waiting[dir]--;
    b->on_bridge++;
    b->direction = dir;

    // calcular cuánto esperó este estudiante
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    double wait_sec = (now.tv_sec  - wait_start->tv_sec) +
                      (now.tv_nsec - wait_start->tv_nsec) / 1e9;
    b->total_wait    += wait_sec;
    b->total_crossed += 1;

    pthread_mutex_unlock(&b->lock);
}
```

Se usa `clock_gettime(CLOCK_MONOTONIC)` para medir el tiempo de espera con
precisión de nanosegundos. `CLOCK_MONOTONIC` es preferible a `time()` porque
no se ve afectado por cambios manuales del reloj del sistema.

---

#### `exitBridge()` – Salir del puente

Cuando un estudiante termina de cruzar, decrementa el contador. Si el puente
queda vacío, se resetea la dirección a `-1` para que cualquier dirección
pueda entrar en el siguiente turno. Luego `broadcast` despierta a todos los
hilos que esperan para que re-evalúen su condición.

```c
void exitBridge(int id, Bridge *b)
{
    pthread_mutex_lock(&b->lock);
    b->on_bridge--;

    if (b->on_bridge == 0)
        b->direction = -1;  // puente libre, sin dirección preferida

    pthread_cond_broadcast(&b->cond); // despertar a todos los que esperan
    pthread_mutex_unlock(&b->lock);
}
```

---

#### `student_thread()` – Función de cada hilo

Cada hilo sigue el mismo ciclo de vida:

```
esperar (0–5s) → llegar → intentar acceder → cruzar (1–3s) → salir
```

```c
void *student_thread(void *arg) {
    StudentArg *s = (StudentArg *)arg;

    sleep(rand() % 6);                          // llegada aleatoria
    printf("Inge %02d arrives wanting to go %s\n", ...);

    struct timespec arrival;
    clock_gettime(CLOCK_MONOTONIC, &arrival);    // marcar hora de llegada

    accessBridge(s->id, s->direction, s->bridge, &arrival);
    sleep(1 + rand() % 3);                      // tiempo de cruce
    exitBridge(s->id, s->bridge);

    free(s);    // liberar memoria del argumento creado en main
    return NULL;
}
```

---

### `main.c` – Punto de entrada

Inicializa el puente, crea los 10 hilos pasándole a cada uno su propio
`StudentArg` en el heap, espera a que todos terminen con `pthread_join`,
calcula el promedio de espera y destruye los recursos.

```c
for (int i = 0; i < NUM_STUDENTS; i++) {
    StudentArg *arg = malloc(sizeof(StudentArg));
    arg->id        = i + 1;
    arg->direction = rand() % 2;  // dirección aleatoria
    arg->bridge    = &bridge;
    pthread_create(&threads[i], NULL, student_thread, arg);
}

for (int i = 0; i < NUM_STUDENTS; i++)
    pthread_join(threads[i], NULL);

double avg = bridge.total_wait / bridge.total_crossed;
printf("Tiempo promedio de espera: %.2f s\n", avg);
```

---

## Reglas del puente

| Regla                         | Valor                |
|-------------------------------|----------------------|
| Capacidad máxima              | 4 estudiantes        |
| Direcciones                   | Right (0) / Left (1) |
| Solo una dirección a la vez   | ✓                    |
| Tiempo de cruce               | 1 – 3 segundos       |
| Tiempo de llegada aleatorio   | 0 – 5 segundos       |

---

## Compilar y ejecutar

```
# Compilar
make

# Compilar y ejecutar
make run
```

---
