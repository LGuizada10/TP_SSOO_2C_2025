#ifndef QUERY_CONTROL_H
#define QUERY_CONTROL_H

#include "../../utils/src/utils/utils.h"


// -------------------- VARIABLES GLOBALES --------------------

 t_log* log_qc;
 t_config* config_qc;

 char* IP_MASTER;
 char* PUERTO_MASTER;

 int fd_master;

// -------------------- FUNCIONES --------------------

void inicializar_query_control(char* path_config);
void iniciar_config_query_control(char* path_config);
void conectarse_a_master(char* path_query, int prioridad);

void cerrar_ordenado(const char* motivo);
void sig_handler(int sig);

#endif
