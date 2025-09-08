#include "./worker.h"

void comenzar_archivo_configuracion(char* configuracion){
    log_worker = iniciar_logger("storage.log","STORAGE", LOG_LEVEL_INFO);
	iniciar_config_worker(configuracion);    
}

void iniciar_config_worker(char* ruta_config){
    config_worker = config_create(ruta_config);
    if(config_worker  == NULL){
        printf("No se pudo encontrar la config\n");
        exit(EXIT_FAILURE);
    }
    IP_MASTER = config_get_string_value(config_worker,"IP_MASTER");
    PUERTO_MASTER = config_get_string_value(config_worker, "PUERTO_MASTER");
    IP_STORAGE = config_get_string_value(config_worker, "IP_STORAGE");
    PUERTO_STORAGE = config_get_string_value(config_worker, "PUERTO_STORAGE");
    TAM_MEMORIA = config_get_int_value(config_worker, "TAM_MEMORIA");
    RETARDO_MEMORIA = config_get_int_value(config_worker, "RETARDO_MEMORIA");
    ALGORITMO_REEMPLAZO = config_get_string_value(config_worker, "ALGORITMO_REEMPLAZO");
    PATH_SCRIPTS = config_get_string_value(config_worker, "PATH_SCRIPTS");
    LOG_LEVEL = config_get_int_value(config_worker, "LOG_LEVEL");
    
}


void conectarse_a_master(int id_worker){
    log_info(log_worker,"Conectandose al Master");
    int fd_master = crear_conexion(IP_MASTER,PUERTO_MASTER);
    t_buffer* buffer_conectar_a_master = crear_buffer();
    cargar_int_al_buff(buffer_conectar_a_master,id_worker);
    t_paquete* paquete_conectar_a_master = crear_super_paquete(HANDSHAKE_MASTER_WORKER, buffer_conectar_a_master);
    enviar_paquete(paquete_conectar_a_master, fd_master);
    eliminar_paquete(paquete_conectar_a_master);
    bool key = true;
    while (key){
        op_code cod_op = recibir_operacion(fd_master);
        log_info(log_worker, "Codigo de operacion recibido de master: %d",cod_op);
        switch (cod_op) {
        case HANDSHAKE_MASTER_WORKER:
            t_buffer* buffer_hand_master_qc = recibir_buffer(fd_master);
            char*  mensaje_recibido = extraer_string_buffer(buffer_hand_master_qc);
            log_info(log_worker,"Recibi mensaje del Master con %s", mensaje_recibido);
            free(buffer_hand_master_qc);
            free(mensaje_recibido);
            break;
        case -1:
            log_error(log_worker, "Cerrando conexion con el master %d",fd_master);
            key=false;
            break;
        default:
            log_warning(log_worker,"Respuesta desconocida del master");
            continue;
            break;
        }
    }
}


void conectarse_a_storage(){
    log_info(log_worker,"Conectandose al Storage");
    int fd_storage = crear_conexion(IP_STORAGE,PUERTO_STORAGE);
    t_buffer* buffer_conectar_a_storage = crear_buffer();
    cargar_string_al_buff(buffer_conectar_a_storage,"Hola storage, soy el worker");
    t_paquete* paquete_conectar_a_storage = crear_super_paquete(HANDSHAKE_STORAGE_WORKER, buffer_conectar_a_storage);
    enviar_paquete(paquete_conectar_a_storage, fd_storage);
    eliminar_paquete(paquete_conectar_a_storage);
    // respuesta del storage
    bool key = true;
    while (key){
        op_code cod_op = recibir_operacion(fd_storage);
        log_info(log_worker, "Codigo de operacion recibido de storage: %d",cod_op);
        switch (cod_op) {
        case HANDSHAKE_STORAGE_WORKER:
            t_buffer* buffer_hand_storage_worker = recibir_buffer(fd_storage);
            char*  mensaje_recibido = extraer_string_buffer(buffer_hand_storage_worker);
            log_info(log_worker,"Recibi mensaje del STORAGE con %s", mensaje_recibido);
            free(buffer_hand_storage_worker);
            free(mensaje_recibido);
            key=false;
            break;
        case -1:
            log_error(log_worker, "Cerrando conexion con el storage %d",fd_storage);
            key=false;
            break;
        default:
            log_warning(log_worker,"Respuesta desconocida del storage");
            continue;
            break;
        }
    }
}
    
int main(int argc, char* argv[]) {
    comenzar_archivo_configuracion(argv[1]);
    conectarse_a_storage();
    //argv[1]; // archivo de configuracion
    //argv[2]; // ID del worker
    conectarse_a_master(atoi(argv[2]));
    
    return 0;
}

