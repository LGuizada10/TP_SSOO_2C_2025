#ifndef MASTER_H
#define MASTER_H
#include "../../utils/utils.h"

void inicializar_master(char* config);
void iniciar_config_master(char* ruta_config);
void manejar_conexiones_entrantes();
void comunicacion_con_query_control(int* socket_qc);
void comunicacion_con_worker(int* socket_w);

#endif