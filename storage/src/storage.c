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
        case CREACION_FILE:
            t_buffer* buffer_creacion_file = recibir_buffer(*socket_del_worker);
            char* nombre_file = extraer_string_buffer(buffer_creacion_file);
            char* tag = extraer_string_buffer(buffer_creacion_file);

            usleep(RETARDO_OPERACION * 1000);

            funcion_para_create_file (nombre_file, tag);

            free(nombre_file);
            free(tag);

            t_buffer* buffer_respuesta_creacion_file = crear_buffer();
            cargar_string_al_buff(buffer_respuesta_creacion_file, "OK");
            t_paquete* paquete_respuesta_creacion_file = crear_super_paquete(CREACION_FILE, buffer_respuesta_creacion_file);
            enviar_paquete(paquete_respuesta_creacion_file, *socket_del_worker);
            eliminar_paquete(paquete_respuesta_creacion_file);
            
            break;
        case TRUNCADO_ARCHIVO:
            break;
        case TAG_FILE:
            break;
        case COMMIT_TAG:
            break;
        case ESCRITURA_BLOQUE:
            break;
        case LECTURA_BLOQUE:
            break;
        case ELIMINAR_TAG:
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

    log_info(log_storage,"Archivo %s creado con valores por defecto:\n  FS_SIZE=%d\n  BLOCK_SIZE=%d\n",ruta_superblock, FS_SIZE, BLOCK_SIZE);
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
    log_info(log_storage,"ruta del blocks: %s",ruta_blocks);
    free(ruta_blocks);

    path_files_dir = construir_ruta(PUNTO_MONTAJE, DIR_FILES);
    log_info(log_storage,"ruta de path_files_dir: %s",path_files_dir);
    crear_directorio(path_files_dir);

    log_info(log_storage, "FileSystem inicializado correctamente en %s", PUNTO_MONTAJE);

}




void funcion_para_create_file (char* nombre_file, char* tag){
    log_info(log_storage, "nombre del archivo %s ", nombre_file);
    log_info(log_storage, "direccion raiz del archivo %s ", path_files_dir);
    pthread_mutex_lock(&mutex_global_files_metadata);
    
    char* ruta_file = construir_ruta(path_files_dir,nombre_file);
    log_info(log_storage, "RUTA DEL ARCHIVO %s ", ruta_file);

    //char ruta_file[512];
    //string_append(&ruta_file, path_files_dir);
    //string_append(&ruta_file, "/");
    //string_append(&ruta_file, nombre_file);
    log_info(log_storage, "Se crea el directorio fisico del file %s en %s", nombre_file, ruta_file);
    crear_directorio(ruta_file);

    char* ruta_tag = string_new();
    string_append(&ruta_tag, ruta_file);
    string_append(&ruta_tag, "/");
    string_append(&ruta_tag, tag);
    crear_directorio(ruta_tag);

    char* ruta_metadata = string_new();
    string_append(&ruta_metadata, ruta_tag);
    string_append(&ruta_metadata, "/metadata.config");

    FILE* archivo_metadata = fopen(ruta_metadata, "w");
    t_config* metadata_config = config_create(ruta_metadata);
    config_set_value(metadata_config, "TAMANIO", "0");
    config_set_value(metadata_config, "ESTADO", "WORK_IN_PROGRESS");
    config_set_value(metadata_config, "BLOQUES", "[]");
    config_save(metadata_config);
    config_destroy(metadata_config);
    fclose(archivo_metadata);

    char* ruta_logical_blocks = string_new();
    string_append(&ruta_logical_blocks, ruta_tag);
    string_append(&ruta_logical_blocks, "/logical_blocks");
    crear_directorio(ruta_logical_blocks);

    //NO SE SI ES NECESARIO LA ESTRUCTURA T_FILE
    t_file* file = malloc(sizeof(t_file)); //NO SE SI HAY QUE HACER MALLOC!!
    file->file_name = nombre_file;
    file->tags = dictionary_create();
    pthread_mutex_init(&file->mutex_tags_map, NULL);

    //NO SE SI ES NECESARIO LA ESTRUCTURA T_TAG PERO ME CIERRA MAS QUE T_FILE
    t_tag_metadata* tag_metadata = malloc(sizeof(t_tag_metadata)); //NO SE SI HAY QUE HACER MALLOC!!
    tag_metadata->tag_name = tag;
    tag_metadata->size = 0;//aca iria el tam del archivo?
    tag_metadata->status = WORK_IN_PROGRESS;
    tag_metadata->physical_blocks = list_create();
    pthread_mutex_init(&tag_metadata->mutex_metadata, NULL);

    dictionary_put(file->tags, tag, tag_metadata);//DUDA CON SI ESTA ESTO BIEN O SI ES MEJOR UNA LISTA DE TAGS Y CHAU
    dictionary_put(global_files_metadata, nombre_file, file);

    pthread_mutex_unlock(&mutex_global_files_metadata);


    free(ruta_file);
    free(ruta_tag);
    free(ruta_metadata);
    free(ruta_logical_blocks);
}

int main(int argc, char* argv[]) {
    
    pthread_mutex_init(&mutex_global_bitmap, NULL);
    pthread_mutex_init(&mutex_global_blocks_hash_index, NULL);
    pthread_mutex_init(&mutex_global_files_metadata, NULL);
    pthread_mutex_init(&mutex_connected_workers_list, NULL);
    global_files_metadata = dictionary_create();



    comenzar_archivo_configuracion(argv[1]);
    int fd_storage = iniciar_servidor(PUERTO_ESCUCHA, log_storage, "SERVIDOR STORAGE");
    log_info(log_storage, "SE CREA EL SERVIDOR STORAGE");
    inicializar_el_fs ( );
    //ej SACAR
    funcion_para_create_file ("nombre_file_ej", "tag_ej");
    //fin ej SACAR
    creacion_de_hilos_para_escuchar_workers(fd_storage);

    
    pthread_mutex_destroy(&mutex_global_bitmap);
    pthread_mutex_destroy(&mutex_global_blocks_hash_index);
    pthread_mutex_destroy(&mutex_global_files_metadata);
    pthread_mutex_destroy(&mutex_connected_workers_list);
    return 0;
}

