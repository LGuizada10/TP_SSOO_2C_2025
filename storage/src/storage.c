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

/*

LA FUNCION DE  void inicializar_el_fs hará desde [ hasta ]   lo marco con corchetes

Al iniciar leerá su archivo de configuración, "[" de ser necesario se crearán los archivos y estructuras necesarias para inicializar el FS, 
de lo contrario leerá los archivos ya existentes para poder atender las peticiones de los Workers "]"  . Creará un servidor multihilo y 
quedará a la espera de las conexiones de los Workers.

*/
void crear_directorio_si_no_existe( char* path) {
    if (access(path, F_OK) != 0) {  // Verificá si PUNTO_MONTAJE existe (archivo o directorio).
        if (mkdir(path, 0777) == -1) { 
            perror("Error creando directorio"); // si entro acá es porque no se pudo crear con los permisos para el directorio
            exit(EXIT_FAILURE);
        }
        log_info(log_storage, "Directorio %s creado.", path); // la funcion mkdir no devolvio un -1 y se creo el directorio
    } else {
        log_info(log_storage, "Directorio %s ya existe.", path);
    }
}
void crear_archivo_si_no_existe(char* path, char* nombre) {
    FILE * arch = fopen(path, "r"); // tratamos de leer el archivo para verificar si existe. 
    if (arch) {
        log_info(log_storage, "El archivo %s ya existe en %s.", nombre, path);
        fclose(arch);
        return;
    }
    arch = fopen(path, "w+");
    if (!arch) {
        log_error(log_storage, "Error creando %s en %s: %s", nombre, path, strerror(errno));
        return 0;
    }
    fclose(arch);
    log_info(log_storage, "Archivo %s creado en %s.", nombre, path);
}

void inicializar_el_fs ( ){

    log_info(log_storage, "Inicializando el FileSystem en %s...", PUNTO_MONTAJE);

    // Ruta superblock.config
    char path_superblock[256];
    snprintf(path_superblock, sizeof(path_superblock), "%s/superblock.config", PUNTO_MONTAJE);

    int FS_SIZE = 4096;
    int BLOCK_SIZE = 128;

    // Crear directorio raíz 
    crear_directorio_si_no_existe(PUNTO_MONTAJE);

    // VERIFICAR SI HAY QUE resetear el directorio EN LA CONFIG
    if(strcmp(FRESH_START,"TRUE")){ // se debe crear los archivos en el directorio ppal
        log_info(log_storage, "FRESH_START=TRUE → Formateando FS desde cero.");

        // Si existe, leemos superblock.config
        t_config* superblock = NULL;
        if (access(path_superblock, F_OK) == 0) {
            superblock = config_create(path_superblock);
            FS_SIZE = config_get_int_value(superblock, "FS_SIZE");
            BLOCK_SIZE = config_get_int_value(superblock, "BLOCK_SIZE");
            config_destroy(superblock);
            log_info(log_storage, "Superblock existente leído: FS_SIZE=%d, tam_bloque=%d", FS_SIZE, BLOCK_SIZE);
        } else {
            // Crear superblock.config si no existe
            FILE* f = fopen(path_superblock, "w+");
            if (!f) { perror("Error creando superblock.config"); exit(EXIT_FAILURE); }
            fprintf(f, "FS_SIZE=%d\nBLOCK_SIZE=%d\n", FS_SIZE, BLOCK_SIZE);
            fclose(f);
            log_info(log_storage, "Archivo superblock.config creado.");
        }

    }
}


int main(int argc, char* argv[]) {
    comenzar_archivo_configuracion(argv[1]);
    int fd_storage = iniciar_servidor(PUERTO_ESCUCHA, log_storage, "SERVIDOR STORAGE");
    log_info(log_storage, "SE CREA EL SERVIDOR STORAGE");
    creacion_de_hilos_para_escuchar_workers(fd_storage);
    return 0;
}


