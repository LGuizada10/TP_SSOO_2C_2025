#ifndef MASTER_H
#define MASTER_H
#include "./master_gestor.h"

typedef enum{
    READY,
    EXEC,
    EXIT
} t_estado;

typedef struct{
    int id;
    char* path;
    int prioridad;
    t_estado estado;
} t_query;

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

pthread_mutex_t mutex_pid_query;
pthread_mutex_t mutex_cola_ready;
pthread_mutex_t mutex_cola_exec;
pthread_mutex_t mutex_cola_exit;

#endif