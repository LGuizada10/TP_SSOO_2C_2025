#ifndef QUERY_CONTROL_H
#define QUERY_CONTROL_H

#include "../../utils/src/utils/utils.h"


// -------------------- VARIABLES GLOBALES --------------------

 extern t_log* log_qc;
 extern t_config* config_qc;

 extern char* IP_MASTER;
 extern char* PUERTO_MASTER;

 extern int fd_master;

// -------------------- FUNCIONES --------------------

void inicializar_query_control(char* path_config);
void iniciar_config_query_control(char* path_config);
void conectarse_a_master(char* path_query, int prioridad);

void cerrar_ordenado(const char* motivo);
void sig_handler(int sig);

#endif
