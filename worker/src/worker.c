#include <utils/hello.h>

void comenzar_archivo_configuracion(char* configuracion){
    log_storage = iniciar_logger("storage.log","STORAGE", LOG_LEVEL_INFO);
	iniciar_config_storage(configuracion);    
}

void iniciar_config_worker(char* ruta_config){
    config_worker = config_create(ruta_config);
    if(config_memoria  == NULL){
        printf("No se pudo encontrar la config\n");
        exit(EXIT_FAILURE);
    }
    IP_MASTER = config_get_string_value(config_worker,"IP_MASTER");
    PUERTO_MASTER = config_get_int_value(config_worker, "PUERTO_MASTER");
    IP_STORAGE = config_get_string_value(config_worker, "IP_STORAGE");
    PUERTO_STORAGE = config_get_int_value(config_worker, "PUERTO_STORAGE");
    TAM_MEMORIA = config_get_int_value(config_worker, "TAM_MEMORIA");
    RETARDO_MEMORIA = config_get_int_value(config_worker, "RETARDO_MEMORIA");
    ALGORITMO_REEMPLAZO = config_get_string_value(config_worker, "ALGORITMO_REEMPLAZO");
    PATH_SCRIPTS = config_get_string_value(config_worker, "PATH_SCRIPTS");
    LOG_LEVEL = config_get_int_value(config_worker, "LOG_LEVEL");
    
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

void se_conecta_un_worker_al_storage(int* socket_cliente){
    bool key = true;
    while (key) {
        op_code cod_operacion = recibir_operacion(*socket_cliente);
        log_info(log_storage, "Codigo de operacion cpu: %d",cod_operacion);
        switch (cod_operacion) {
        case HANDSHAKE_WORKER_STORAGE:
            // RECIBIR RESPUESTA DEL WORKER
            t_buffer* buffer_ejemplo = recibir_buffer(*socket_cliente);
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
            t_paquete* paquete_para_enviar_al_worker = crear_super_paquete(HANDSHAKE_WORKER_STORAGE, buffer_enviar_ejemplo_al_worker);
            log_info(log_storage, "Se envia mensaje al worker %s", *socket_cliente);
            enviar_paquete(paquete_para_enviar_al_worker, *socket_cliente);
            eliminar_paquete(paquete_para_enviar_al_worker);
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

int main(int argc, char* argv[]) {
    comenzar_archivo_configuracion(argv[1]);
    fd_storage = iniciar_servidor(PUERTO_ESCUCHA, log_storage, "SERVIDOR STORAGE");
    creacion_de_hilos_para_escuchar_workers(fd_storage);
    return 0;
}