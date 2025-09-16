#include "./storage.h"
#include <fcntl.h>
#include <sys/mman.h>
#define SUPERBLOCK_FILE "superblock.config"
#define BITMAP_FILE "bitmap.bin"
#define HASH_INDEX_FILE "blocks_hash_index.config"
#define DIR_BLOCKS "physical_blocks"
#define DIR_FILES "files"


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

void crear_directorio( char* path) {
    if (mkdir(path, 0777) == -1) {
        if (errno == EEXIST) {
            printf("Directorio %s ya existe.\n", path);
        } else {
            fprintf(stderr, "No se pudo crear el directorio %s: %s\n", path, strerror(errno));
            exit(EXIT_FAILURE);
        }
    } else {
        printf("Directorio %s creado.\n", path);
    }
}

char* construir_ruta( char* raiz,  char* nombre) {
    size_t len = strlen(raiz) + strlen(nombre) + 2; // +1 para '/' y +1 para '\0'
    char* ruta = malloc(len);
    if (!ruta) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    ruta[0] = '\0';
    strcat(ruta, raiz);
    strcat(ruta, "/");
    strcat(ruta, nombre);
    return ruta;
}

void inicializar_superblock(char* ruta_superblock) {
    //  PARA ESTE CASO EL ARCHIVO YA EXISTE, ENTONCES LEO Y OBTENGO SUS VALORES
    if (access(ruta_superblock, F_OK) != -1) { 
        log_info(log_storage,"El archivo %s ya existe, leyendo valores...\n", ruta_superblock);

        t_config* config_superblock = config_create(ruta_superblock);
        if (config_superblock == NULL) {
            log_error(log_storage,"Error al leer superblock.config");
            exit(EXIT_FAILURE);
        }

        FS_SIZE = config_get_int_value(config_superblock, "FS_SIZE"); // VARIABLE GLOBAL
        BLOCK_SIZE = config_get_int_value(config_superblock, "BLOCK_SIZE");// VARIABLE GLOBAL

        log_info(log_storage,"Valores leídos:\n  FS_SIZE=%d\n  BLOCK_SIZE=%d\n", FS_SIZE, BLOCK_SIZE);
        config_destroy(config_superblock);
        return;
    }


    // PARA ESTE CASO NO EXISTE ENTONCES CREO UNO NUEVO
    log_info(log_storage,"No existe %s, creando nuevo...\n", ruta_superblock);
    FILE* archivo_S_block = fopen(ruta_superblock, "w");
    if (archivo_S_block == NULL) {
        fprintf(stderr, "No se pudo crear %s: %s\n", ruta_superblock, strerror(errno));
        exit(EXIT_FAILURE);
    }
    FS_SIZE = 4096; // VARIABLE GLOBAL
    BLOCK_SIZE = 128;// VARIABLE GLOBAL

    fprintf(archivo_S_block, "FS_SIZE=%d\nBLOCK_SIZE=%d\n", FS_SIZE, BLOCK_SIZE); // escribo en el archivo los datos 
    fclose(archivo_S_block);

    log_info(log_storage,"Archivo %s creado con valores por defecto:\n  FS_SIZE=%d\n  BLOCK_SIZE=%d\n",
            ruta_superblock, FS_SIZE, BLOCK_SIZE);
}


void inicializar_bitmap(char* ruta_bitMap) {

    return ;
}
    
    
void inicializar_el_fs ( ){

    log_info(log_storage, "Inicializando el FileSystem en %s...", PUNTO_MONTAJE);


    // Crear directorio raíz 
    crear_directorio(PUNTO_MONTAJE);

    // Si FRESH_START=TRUE → limpiar FS previo
    if (strcmp(FRESH_START, "TRUE") == 0) {
        log_info(log_storage,"FRESH_START=TRUE → se formateará el FS desde cero.\n");

        char ruta[512];
        snprintf(ruta, sizeof(ruta), "%s/%s", PUNTO_MONTAJE, SUPERBLOCK_FILE); 
        unlink(ruta); // elimina un archivo (no sirve para directorios)
        
        snprintf(ruta, sizeof(ruta), "%s/%s", PUNTO_MONTAJE, BITMAP_FILE); 
        unlink(ruta); // elimina un archivo (no sirve para directorios)
        
        snprintf(ruta, sizeof(ruta), "%s/%s", PUNTO_MONTAJE, HASH_INDEX_FILE); 
        unlink(ruta); // elimina un archivo (no sirve para directorios)

        snprintf(ruta, sizeof(ruta), "%s/%s", PUNTO_MONTAJE, DIR_BLOCKS); 
        rmdir(ruta); // elimina un directorio vacío (solo funciona si está vacío).
        
        snprintf(ruta, sizeof(ruta), "%s/%s", PUNTO_MONTAJE, DIR_FILES); 
        rmdir(ruta);// elimina un directorio vacío (solo funciona si está vacío).
        //free(ruta);// libero el char
    }

    char* ruta_superblock = construir_ruta(PUNTO_MONTAJE, SUPERBLOCK_FILE);

    inicializar_superblock(ruta_superblock);

    int cantidad_bloques = FS_SIZE / BLOCK_SIZE;
    char* ruta_bitMap = construir_ruta(PUNTO_MONTAJE, BITMAP_FILE);

    inicializar_bitmap(ruta_bitMap);
                
    // 5️⃣ Crear blocks_hash_index.config si no existe
    char* ruta_hash = construir_ruta(PUNTO_MONTAJE, HASH_INDEX_FILE);
    if (access(ruta_hash, F_OK) == -1) {
        FILE* f = fopen(ruta_hash, "w");
        if (!f) {
            fprintf(stderr, "No se pudo crear %s: %s\n", ruta_hash, strerror(errno));
            free(ruta_hash);
            exit(EXIT_FAILURE);
        }
        fclose(f);
        log_info(log_storage, "Archivo %s creado.", ruta_hash);
    } else {
        log_info(log_storage, "Archivo %s ya existe.", ruta_hash);
    }
    free(ruta_hash);

    // 6️⃣ Crear directorios físicos y lógicos
    char* ruta_blocks = construir_ruta(PUNTO_MONTAJE, DIR_BLOCKS);
    crear_directorio(ruta_blocks);
    free(ruta_blocks);

    char* ruta_files = construir_ruta(PUNTO_MONTAJE, DIR_FILES);
    crear_directorio(ruta_files);
    free(ruta_files);

    log_info(log_storage, "FileSystem inicializado correctamente en %s", PUNTO_MONTAJE);

}



int main(int argc, char* argv[]) {
    comenzar_archivo_configuracion(argv[1]);
    int fd_storage = iniciar_servidor(PUERTO_ESCUCHA, log_storage, "SERVIDOR STORAGE");
    log_info(log_storage, "SE CREA EL SERVIDOR STORAGE");
    inicializar_el_fs ( );
    creacion_de_hilos_para_escuchar_workers(fd_storage);
    
    return 0;
}


