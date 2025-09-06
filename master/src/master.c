#include "main.h"

int main(int argc, char* argv[]) {
    inicializar_master(argv[1]);
    log_info(log_master, "Iniciando Master");
    fd_master = iniciar_servidor(PUERTO_ESCUCHA, log_master, "SERVIDOR MASTER!!");
    manejar_conexiones_entrantes(); // Meter en hilo
    
    return 0; 
}

void inicializar_master(char* config){
    log_master = iniciar_logger("master.log","master", LOG_LEVEL_INFO);
	iniciar_config_master(config);
}

void iniciar_config_master(char* ruta_config){

    config_master = config_create(ruta_config);
	if(config_master  == NULL){
		printf("No se pudo encontrar la config\n");
		exit(EXIT_FAILURE);
	}
    PUERTO_ESCUCHA = config_get_string_value(config_master,"PUERTO_ESCUCHA");
	FRESH_START = config_get_string_value(config_master, "FRESH_START");
	PUNTO_MONTAJE = config_get_string_value(config_master, "PUNTO_MONTAJE");
    RETARDO_OPERACION = config_get_int_value(config_master, "RETARDO_OPERACION");
    RETARDO_ACCESO_BLOQUE = config_get_int_value(config_master, "RETARDO_ACCESO_BLOQUE");
    LOG_LEVEL = config_get_string_value(config_master, "LOG_LEVEL");

}

void manejar_conexiones_entrantes() {
    while (1) {
        log_info(log_master, "Esperando conexión de clientes...");
        int* socket_cliente = malloc(sizeof(int));
        if (socket_cliente == NULL) {
            exit(EXIT_FAILURE);
        }
        *socket_cliente = accept(fd_master, NULL, NULL);
        if (*socket_cliente < 0) {
            log_info(log_master, "socket recibido invalido: %d", *socket_cliente);
            free(socket_cliente);
            continue;
        }
        
        log_info(log_master, "Conexión establecida. Socket: %d", *socket_cliente);
        
        // Realizar handshake para identificar el cliente
        op_modulo op_modulo = recibir_operacion(*socket_cliente);
        log_info(log_master, "Operacion modulo recibido : %d", op_modulo);
        switch (op_modulo) {
            case HANDSHAKE_KERNEL_QUERY_CONTROL:
                log_info(log_master, "Handshake de QUERY_CONTROL recibido.");
                // MENSAJE RECIBIDO
                buffer_t* buffer_mensaje_inicial_qc = recibir_buffer(*socket_cliente);
                char* mensaje_inicial_qc_recibido = extraer_string_del_buffer(buffer_mensaje_inicial_qc);
                log_info(log_master, "Mensaje recibido de WORKER: %s", mensaje_inicial_qc_recibido);
                free(buffer_mensaje_inicial_qc); // Ver si tira error.
                free(mensaje_inicial_qc_recibido);
                // MENSAJE DE RESPUESTA
                cargar_mensaje_inicial_qc = crear_buffer();
                mensaje_inicial_qc_recibido = "Hola Worker, soy el Master.";
                cargar_string_al_buffer(buffer_mensaje_inicial_w,mensaje_inicial_qc_recibido);
                free(buffer_mensaje_inicial_qc); // Ver si tira error.
                free(mensaje_inicial_qc_recibido);
                // CREO HILO DE COMUNICACIÓN
                pthread_t hilo_query_control;
                pthread_create(&hilo_query_control, NULL, (void*)comunicacion_con_query_control, socket_cliente);
                pthread_detach(hilo_query_control);
                break;
            case HANDSHAKE_KERNEL_WORKER:
                log_info(log_master, "Handshake de WORKER recibido.");
                // MENSAJE RECIBIDO
                buffer_t* buffer_mensaje_inicial_w = recibir_buffer(*socket_cliente);
                char* mensaje_inicial_w_recibido = extraer_string_del_buffer(buffer_mensaje_inicial_w);
                log_info(log_master, "Mensaje recibido de WORKER: %s", mensaje_inicial_w_recibido);
                free(buffer_mensaje_inicial_w); // Ver si tira error.
                free(mensaje_inicial_w_recibido);
                // MENSAJE DE RESPUESTA
                cargar_mensaje_inicial_w = crear_buffer();
                mensaje_inicial_w_recibido = "Hola Worker, soy el Master.";
                cargar_string_al_buffer(buffer_mensaje_inicial_w,mensaje_inicial_w_recibido);
                free(buffer_mensaje_inicial_w); // Ver si tira error.
                free(mensaje_inicial_w_recibido);
                // CREO HILO DE COMUNICACIÓN
                pthread_t hilo_worker;
                pthread_create(&hilo_worker, NULL, (void*)comunicacion_con_worker, socket_cliente);
                pthread_detach(hilo_worker);
                break;
            default:
                log_warning(log_master, "Handshake desconocido. Cerrando conexión.");
                close(*socket_cliente);
                free(socket_cliente);
                break;
        }
    }
}

void comunicacion_con_query_control(int* socket_qc){
    bool key = true;
    int socket_query_control = *(int*)socket_qc;
    while (key) {
        op_code cod_op_qc = recibir_operacion(socket_query_control);
        log_info(log_master, "Codigo de operacion QUERY_CONTROL: %d",cod_op_qc);
        switch (cod_op_qc) {
        default:
            log_warning(log_master,"Operacion desconocida. Numero de operación recibida: %d", cod_op_qc);
            key = false;
        }
    }
}

void comunicacion_con_worker(int* socket_w){
    bool key = true;
    int socket_worker = *(int*)socket_w;
    while (key) {
        op_code cod_op_w = recibir_operacion(socket_worker);
        log_info(log_master, "Codigo de operacion QUERY_CONTROL: %d",cod_op_w);
        switch (cod_op_w) {
        default:
            log_warning(log_master,"Operacion desconocida. Numero de operación recibida: %d", cod_op_w);
            key = false;
        }
    }
}