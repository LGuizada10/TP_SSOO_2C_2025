#ifndef MASTER_H
#define MASTER_H
#include "../../utils/src/utils/utils.h"

typedef enum{
    READY,
    EXEC,
    EXIT
} t_estado;

typedef struct{
    int id;
    int* socket_query;
    char* path;
    int prioridad;
    t_estado estado;
} t_query;

typedef struct{
    int id;
    int* socket_worker;
    int id_query; // si es -1 no tiene ninguna asignada.
} t_worker;

t_log* log_master;
t_config* config_master;
int fd_master;
char* PUERTO_ESCUCHA;
char* ALGORITMO_PLANIFICACION;
int TIEMPO_AGING;
// void inicializar_master(char* config);
// void iniciar_config_master(char* ruta_config);
// void manejar_conexiones_entrantes();
// void comunicacion_con_query_control(int* socket_qc);
// void comunicacion_con_worker(int* socket_w);

t_queue* cola_ready;
t_queue* cola_exec;
t_queue* cola_exit;

t_list* lista_querys;
t_list* lista_workers;

pthread_mutex_t mutex_lista_querys;
pthread_mutex_t mutex_lista_workers;
pthread_mutex_t mutex_pid_query;
pthread_mutex_t mutex_cola_ready;
pthread_mutex_t mutex_cola_exec;
pthread_mutex_t mutex_cola_exit;

sem_t sem_query_ready;

#endif