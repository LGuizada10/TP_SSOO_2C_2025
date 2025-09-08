#ifndef MASTER_H
#define MASTER_H
#include "./master_gestor.h"

t_log* log_master;
t_config* config_master;
int fd_master;
char* PUERTO_ESCUCHA;
char* ALGORITMO_PLANIFICACION;
int TIEMPO_AGING;
void inicializar_master(char* config);
void iniciar_config_master(char* ruta_config);
void manejar_conexiones_entrantes();
void comunicacion_con_query_control(int* socket_qc);
void comunicacion_con_worker(int* socket_w);

#endif