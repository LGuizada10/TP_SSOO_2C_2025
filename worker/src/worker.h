
#ifndef WORKER_H
#define WORKER_H
#include "../../utils/src/utils/utils.h"
t_log* log_worker;
t_config* config_worker;

char* IP_MASTER;
char* PUERTO_MASTER;
char* IP_STORAGE;
char* PUERTO_STORAGE;
char* ALGORITMO_REEMPLAZO;

int TAM_MEMORIA;
int RETARDO_MEMORIA;
char* PATH_SCRIPTS;
int LOG_LEVEL;
void iniciar_config_worker(char* ruta_config);

#endif