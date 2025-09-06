#include <utils/hello.h>

int main(int argc, char* argv[]) {
    inicializar_storage(argv[1]);
    log_info(log_memoria, "Iniciando memoria");
    int socket_servidor_storage = iniciar_servidor(PUERTO_ESCUCHA, log_memoria, "SERVIDOR MEMORIA!!");
    pthread_mutex_init(&memoria_dispo_mutex, NULL);
    manejar_conexiones_entrantes(); // Llamar a la nueva función para manejar conexiones, aviso
    return 0;
}

void inicializar_storage(char* configuracion){
    log_storage = iniciar_logger("memoria.log","MEMORIA", LOG_LEVEL_INFO);
	iniciar_config_storage(configuracion);    
}

void iniciar_config_storage(char* ruta_config){
    config_memoria = config_create(ruta_config);
    if(config_memoria  == NULL){
        printf("No se pudo encontrar la config\n");
        exit(EXIT_FAILURE);
    }
    PUERTO_ESCUCHA = config_get_string_value(config_memoria,"PUERTO_ESCUCHA");
    FRESH_START = config_get_string_value(config_memoria, "FRESH_START");
    PUNTO_MONTAJE = config_get_string_value(config_memoria, "PUNTO_MONTAJE");
    RETARDO_OPERACION = config_get_int_value(config_memoria, "RETARDO_OPERACION");
    RETARDO_ACCESO_BLOQUE = config_get_int_value(config_memoria, "RETARDO_ACCESO_BLOQUE");
    LOG_LEVEL = config_get_int_value(config_memoria, "LOG_LEVEL");
}

void creacion_de_hilos_para_escuchar_workers(){
    while(1) {
        pthread_t thread;
        int *fd_conexion_ptr = malloc(sizeof(int));
        *fd_conexion_ptr = accept(fd_escucha, NULL, NULL);
        pthread_create(&thread,
                       NULL,
                       (void*) se_conecta_un_worker_al_storage,
                       fd_conexion_ptr);
        pthread_detach(thread);
    }
}

void se_conecta_un_worker_al_storage(int* socket_cliente){
    bool key = true;
    while (key) {
        op_code cod_operacion = recibir_operacion(*socket_cliente);
        log_info(log_storage, "Codigo de operacion cpu: %d",cod_operacion);
        switch (cod_operacion) {
        case MENSAJE_INICIAL:
            break;
        case -1:
            log_error(log_storage, "Cerrando conexion con el worker %d",*socket_cliente);
            key=false;
            break;
        default:
            log_warning(log_storage,"Operacion desconocida de storage");
            continue;
            break;
        }
    }
    close(*socket_cliente); // Cerrar el socket al finalizar
    free(socket_cliente); // Liberar el socket
}