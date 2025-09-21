#ifndef MASTER_GESTOR_H
#define MASTER_GESTOR_H
#include "../../utils/src/utils/utils.h"

extern int fd_master;
extern char* PUERTO_ESCUCHA;
extern char* ALGORITMO_PLANIFICACION;
extern int TIEMPO_AGING;
// extern char* LOG_LEVEL;

extern t_queue* cola_ready;
extern t_queue* cola_exec;
extern t_queue* cola_exit;

extern pthread_mutex_t mutex_pid_query;
extern pthread_mutex_t mutex_cola_ready;
extern pthread_mutex_t mutex_cola_exec;
extern pthread_mutex_t mutex_cola_exit;

#endif