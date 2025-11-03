#ifndef MASTER_H
#define MASTER_H

#include "../../utils/src/utils/utils.h"

// -----------------------------------------------------------------------------
// Estructuras y enumeraciones
// -----------------------------------------------------------------------------

typedef enum {
    READY,
    EXEC,
    EXIT
} t_estado;

typedef struct {
    int id;
    char path[PATH_MAX];
    int prioridad;
    t_estado estado;
    int socket_qc;      // para reenviar lecturas/fin
    int pc;             // por si el worker devuelve PC al desalojar (futuro)
} t_query;

typedef struct {
    int id;
    int socket_worker;
    int id_query;       // -1 si libre
    bool libre;
} t_worker;

// -----------------------------------------------------------------------------
// Variables globales (solo se definen en master.c, extern en el resto)
// -----------------------------------------------------------------------------

extern t_log* log_master;
extern t_config* config_master;

// Colas
extern t_queue* cola_ready;
extern t_queue* cola_exec;
extern t_queue* cola_exit;

// Workers y Querys
extern t_list* lista_querys;
extern t_list* lista_workers;
extern t_queue* cola_workers_libres;

// Mutex
extern pthread_mutex_t mutex_pid_query;
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_exec;
extern pthread_mutex_t mutex_cola_exit;
extern pthread_mutex_t mutex_lista_workers;
extern pthread_mutex_t mutex_workers_libres;
extern pthread_mutex_t mutex_lista_querys;

// Semáforos
extern sem_t sem_query_ready;
extern sem_t sem_worker_disponible;

// Configuración
extern char* ALGORITMO_PLANIFICACION;
extern int TIEMPO_AGING;
extern char* PUERTO_ESCUCHA;

// Control de ejecución
extern bool finalizar_master;

// -----------------------------------------------------------------------------
// Funciones del módulo MASTER
// -----------------------------------------------------------------------------

void planificador_corto_plazo(void);
void asignar_query_a_worker(t_query* q, t_worker* w);
t_worker* pop_worker_libre(void);
void manejar_conexiones_entrantes(void);
void comunicacion_con_query_control(int* socket_qc);
void comunicacion_con_worker(int* socket_w);

// -----------------------------------------------------------------------------
// Funciones auxiliares (estructuras básicas)
// -----------------------------------------------------------------------------

t_worker* crear_estructura_worker(int id, int socket_worker);
t_query* crear_estructura_query(const char* path, int prioridad, int socket_qc);

#endif // MASTER_H
