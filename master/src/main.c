#include <main.h>

int main(int argc, char* argv[]) {
    inicializar_memoria(argv[1]);
    log_info(log_memoria, "Iniciando memoria");
    fd_memoria = iniciar_servidor(PUERTO_ESCUCHA, log_memoria, "SERVIDOR MEMORIA!!");
    pthread_mutex_init(&memoria_dispo_mutex, NULL);
    manejar_conexiones_entrantes(); // Llamar a la nueva función para manejar conexiones, aviso
    
    return 0; // No debería llegar aca igual
}

void inicializar_memoria(char* config){
    log_memoria = iniciar_logger("memoria.log","MEMORIA", LOG_LEVEL_INFO);
	iniciar_config_memoria(config);
	espacio_mem_usuario = malloc(TAM_MEMORIA);
    memoria_disponible = TAM_MEMORIA;
    log_info(log_memoria, "Tamaño de memoria disponible: %d bytes", memoria_disponible);
    total_memoria =0;
}

void iniciar_config_memoria(char* ruta_config){

    config_memoria = config_create(ruta_config);
	if(config_memoria  == NULL){
		printf("No se pudo encontrar la config\n");
		exit(EXIT_FAILURE);
	}
    PUERTO_ESCUCHA = config_get_string_value(config_memoria,"PUERTO_ESCUCHA");
	TAM_MEMORIA = config_get_int_value(config_memoria, "TAM_MEMORIA");
	TAM_PAGINA = config_get_int_value(config_memoria, "TAM_PAGINA");
    ENTRADAS_POR_TABLA = config_get_int_value(config_memoria, "ENTRADAS_POR_TABLA");
    CANTIDAD_NIVELES = config_get_int_value(config_memoria, "CANTIDAD_NIVELES");
    RETARDO_MEMORIA = config_get_int_value(config_memoria, "RETARDO_MEMORIA");
    PATH_SWAPFILE = config_get_string_value(config_memoria, "PATH_SWAPFILE");
    RETARDO_SWAP = config_get_int_value(config_memoria, "RETARDO_SWAP");
    LOG_LEVEL = config_get_string_value(config_memoria, "LOG_LEVEL");
    DUMP_PATH = config_get_string_value(config_memoria, "DUMP_PATH");

    int cant_marcos = TAM_MEMORIA / TAM_PAGINA;
    procesos_en_memoria = list_create();
    marcos = list_create(); 
    marcos = cargar_marcos_en_lista(marcos, cant_marcos);
    //si esto en algun momemto lo cambian y crean la "estructura memoria" donde inicializan tam_memoria, tam_pagina, etc,y lo retornan, puedo simplificar la MMU
}