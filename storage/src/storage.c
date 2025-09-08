#include "./storage.h"
void iniciar_config_storage(char* ruta_config){
    config_storage = config_create(ruta_config);
    if(config_storage  == NULL){
        printf("No se pudo encontrar la config\n");
        exit(EXIT_FAILURE);
    }
    PUERTO_ESCUCHA = config_get_string_value(config_storage,"PUERTO_ESCUCHA");
    FRESH_START = config_get_string_value(config_storage, "FRESH_START");
    PUNTO_MONTAJE = config_get_string_value(config_storage, "PUNTO_MONTAJE");
    RETARDO_OPERACION = config_get_int_value(config_storage, "RETARDO_OPERACION");
    RETARDO_ACCESO_BLOQUE = config_get_int_value(config_storage, "RETARDO_ACCESO_BLOQUE");
    LOG_LEVEL = config_get_int_value(config_storage, "LOG_LEVEL");
}
void comenzar_archivo_configuracion(char* configuracion){
    log_storage = iniciar_logger("storage.log","STORAGE", LOG_LEVEL_INFO);
	iniciar_config_storage(configuracion);    
}



void creacion_de_hilos_para_escuchar_workers(int fd_escucha){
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

void se_conecta_un_worker_al_storage(int* socket_del_worker){
    bool key = true;
    while (key) {
        op_code cod_operacion = recibir_operacion(*socket_del_worker);
        log_info(log_storage, "Codigo de operacion cpu: %d",cod_operacion);
        switch (cod_operacion) {
        case HANDSHAKE_STORAGE_WORKER:
            // RECIBIR RESPUESTA DEL WORKER
            t_buffer* buffer_ejemplo = recibir_buffer(*socket_del_worker);
            char*  mensaje_recibido = extraer_string_buffer(buffer_ejemplo);
            log_info(log_storage,"Recibi mensaje del worker con %s", mensaje_recibido);
            const char* prefijo = "Hola soy el servidor storage, te acepte el mensaje de ";
            size_t len = strlen(prefijo) + strlen(mensaje_recibido) + 1; // +1 para '\0'
            char* mensaje_enviado = malloc(len);
            if (mensaje_enviado == NULL) {
                perror("malloc");
                exit(EXIT_FAILURE);
            }
            mensaje_enviado[0] = '\0'; // inicializa como cadena vacía
            strcat(mensaje_enviado, prefijo);
            strcat(mensaje_enviado, mensaje_recibido);
            // ENVIAR RESPUESTA AL WORKER
            t_buffer* buffer_enviar_ejemplo_al_worker = crear_buffer();
            cargar_string_al_buff(buffer_enviar_ejemplo_al_worker, mensaje_enviado);
            t_paquete* paquete_para_enviar_al_worker = crear_super_paquete(HANDSHAKE_STORAGE_WORKER, buffer_enviar_ejemplo_al_worker);
            log_info(log_storage, "Se envia mensaje al worker %d", *socket_del_worker);
            enviar_paquete(paquete_para_enviar_al_worker, *socket_del_worker);
            eliminar_paquete(paquete_para_enviar_al_worker);
            break;
        case -1:
            log_error(log_storage, "Cerrando conexion con el worker %d",*socket_del_worker);
            key=false;
            break;
        default:
            log_warning(log_storage,"Operacion desconocida de storage");
            continue;
            break;
        }
    }
    close(*socket_del_worker); // Cerrar el socket al finalizar
    free(socket_del_worker); // Liberar el socket
}

int main(int argc, char* argv[]) {
    comenzar_archivo_configuracion(argv[1]);
    int fd_storage = iniciar_servidor(PUERTO_ESCUCHA, log_storage, "SERVIDOR STORAGE");
    log_info(log_storage, "SE CREA EL SERVIDOR STORAGE");
    creacion_de_hilos_para_escuchar_workers(fd_storage);
    return 0;
}