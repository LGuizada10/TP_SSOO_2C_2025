
#ifndef STORAGE_H
#define STORAGE_H
#include "../../utils/src/utils/utils.h"
#include <sys/stat.h>
t_log* log_storage;
t_config* config_storage;

char* PUERTO_ESCUCHA;
char* FRESH_START;
char* PUNTO_MONTAJE;
int RETARDO_OPERACION;
int RETARDO_ACCESO_BLOQUE;
int LOG_LEVEL;
void se_conecta_un_worker_al_storage(int* socket_del_worker);



#endif