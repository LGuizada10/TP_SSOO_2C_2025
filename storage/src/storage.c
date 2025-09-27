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
    FRESH_START = config_get_string_value(config_storage, "FRESH_START");//en caso de true borro todo menos superblock. en base a el superbloque, reconstruis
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
        config_save(config_superblock);
        log_info(log_storage,"Valores leídos:\n  FS_SIZE=%d\n  BLOCK_SIZE=%d\n", FS_SIZE, BLOCK_SIZE);
        config_destroy(config_superblock);
        return;
    }
}


void inicializar_bitmap(char* ruta_bitMap) {
    FILE* archivo_bitmap = fopen(ruta_bitMap, "rb+");
    
    // Caso A: Inicialización desde cero (archivo no existe o se eliminó)
    if (archivo_bitmap == NULL) {
        log_info(log_storage, "Inicializando bitmap desde cero...");
        
        // Calcular cantidad de bloques
        uint32_t cantidad_bloques = FS_SIZE / BLOCK_SIZE;
        
        // Calcular tamaño en bytes del bitarray
        size_t tamanio_bytes = (cantidad_bloques + 7) / 8; // Redondeo hacia arriba
        log_info(log_storage,"tamanio en bytes del bitarray : %d", tamanio_bytes);
        // Crear buffer inicializado en ceros
        uint8_t* buffer = calloc(tamanio_bytes, sizeof(uint8_t));
        if (buffer == NULL) {
            log_error(log_storage, "Error al asignar memoria para el bitmap");
            return -1;
        }
        
        // Crear la estructura bitarray
        global_bitmap = bitarray_create_with_mode(buffer, tamanio_bytes, LSB_FIRST);
        if (global_bitmap == NULL) {
            log_error(log_storage, "Error al crear la estructura bitarray");
            free(buffer);
            return -1;
        }
        
        // Marcar bloque 0 como ocupado (para el initial_file)
        bitarray_set_bit(global_bitmap, 0);
        log_info(log_storage, "Bloque 0 marcado como ocupado para initial_file");
        
        // Persistir el bitmap en disco
        archivo_bitmap = fopen(ruta_bitMap, "wb");
        if (archivo_bitmap == NULL) {
            log_error(log_storage, "Error al crear el archivo bitmap.bin");
            bitarray_destroy(global_bitmap);
            return -1;
        }
        
        size_t escritos = fwrite(buffer, sizeof(uint8_t), tamanio_bytes, archivo_bitmap);
        if (escritos != tamanio_bytes) {
            log_error(log_storage, "Error al escribir el bitmap en disco");
            fclose(archivo_bitmap);
            bitarray_destroy(global_bitmap);
            return -1;
        }
        
        fclose(archivo_bitmap);
        log_info(log_storage, "Bitmap inicializado correctamente desde cero. Tamaño: %d bloques (%zu bytes)", 
                 cantidad_bloques, tamanio_bytes);
        
    } 
    // Caso B: Restauración de FS existente
    else {
        log_info(log_storage, "Cargando bitmap existente...");
        
        // Obtener tamaño del archivo
        fseek(archivo_bitmap, 0, SEEK_END);
        long file_size = ftell(archivo_bitmap);
        rewind(archivo_bitmap);
        
        // Calcular cantidad de bloques esperada
        uint32_t cantidad_bloques = FS_SIZE / BLOCK_SIZE;
        size_t tamanio_esperado = (cantidad_bloques + 7) / 8;
        
        // Verificar consistencia del tamaño
        if (file_size < tamanio_esperado) {
            log_warning(log_storage, "El archivo bitmap.bin es más pequeño de lo esperado. Puede haber bloques no considerados.");
        } else if (file_size > tamanio_esperado) {
            log_warning(log_storage, "El archivo bitmap.bin es más grande de lo esperado. Se truncará a %zu bytes.", tamanio_esperado);
        }
        
        // Leer el contenido del archivo
        size_t tamanio_leer = (file_size < tamanio_esperado) ? file_size : tamanio_esperado;
        uint8_t* buffer = malloc(tamanio_leer);
        if (buffer == NULL) {
            log_error(log_storage, "Error al asignar memoria para cargar el bitmap");
            fclose(archivo_bitmap);
            return -1;
        }
        
        size_t leidos = fread(buffer, sizeof(uint8_t), tamanio_leer, archivo_bitmap);
        if (leidos != tamanio_leer) {
            log_error(log_storage, "Error al leer el archivo bitmap.bin");
            free(buffer);
            fclose(archivo_bitmap);
            return -1;
        }
        
        fclose(archivo_bitmap);
        
        // Si el archivo era más pequeño, completar con ceros
        if (tamanio_leer < tamanio_esperado) {
            buffer = realloc(buffer, tamanio_esperado);
            if (buffer == NULL) {
                log_error(log_storage, "Error al realocar memoria para el bitmap");
                return -1;
            }
            memset(buffer + tamanio_leer, 0, tamanio_esperado - tamanio_leer);
        }
        
        // Crear la estructura bitarray
        global_bitmap = bitarray_create_with_mode(buffer, tamanio_esperado, LSB_FIRST);
        if (global_bitmap == NULL) {
            log_error(log_storage, "Error al crear la estructura bitarray");
            free(buffer);
            return -1;
        }
        
        log_info(log_storage, "Bitmap cargado correctamente. Tamaño: %d bloques (%zu bytes)", 
                 cantidad_bloques, tamanio_esperado);
    }
    
    return 0;
}



void eliminar_contenido(char *path,  char *preservar) {
    DIR *dir = opendir(path);
    if (!dir) {
        perror("opendir");
        return;
    }

    struct dirent *entry;
    char full_path[1024];

    while ((entry = readdir(dir)) != NULL) {
        // ignorar "." y ".."
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;

        snprintf(full_path, sizeof(full_path), "%s/%s", path, entry->d_name);

        // Si es el archivo que queremos preservar (superblock.config), saltar
        if (preservar && strcmp(entry->d_name, preservar) == 0) {
            continue;
        }

        struct stat st;
        if (stat(full_path, &st) == -1) {
            perror("stat");
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            // Eliminar contenido recursivamente
            eliminar_contenido(full_path, NULL);
            if (rmdir(full_path) == -1) {
                perror("rmdir");
            } else {
                printf("Directorio eliminado: %s\n", full_path);
            }
        } else {
            // Es archivo → eliminar
            if (remove(full_path) == -1) {
                perror("remove");
            } else {
                printf("Archivo eliminado: %s\n", full_path);
            }
        }
    }

    closedir(dir);
}
  
void inicializar_el_fs ( ){

    log_info(log_storage, "Inicializando el FileSystem en %s...", PUNTO_MONTAJE);


    // Crear directorio raíz 
    crear_directorio(PUNTO_MONTAJE);
    
    // Si FRESH_START=TRUE → limpiar FS previo
    if (strcmp(FRESH_START, "TRUE") == 0) {
        log_info(log_storage,"FRESH_START=TRUE → se formateará el FS desde cero.\n");
        eliminar_contenido(PUNTO_MONTAJE, SUPERBLOCK_FILE);
    }
    path_superblock_config_file = construir_ruta(PUNTO_MONTAJE, SUPERBLOCK_FILE);

    inicializar_superblock(path_superblock_config_file);

    
    path_bitmap_bin_file = construir_ruta(PUNTO_MONTAJE, BITMAP_FILE);

    inicializar_bitmap(path_bitmap_bin_file);
                
    // Crear blocks_hash_index.config si no existe
    path_blocks_hash_index_config_file = construir_ruta(PUNTO_MONTAJE, HASH_INDEX_FILE);
    if (access(path_blocks_hash_index_config_file, F_OK) == -1) {
        FILE* f = fopen(path_blocks_hash_index_config_file, "a");
        fclose(f);
        log_info(log_storage, "Archivo %s creado.", path_blocks_hash_index_config_file);
    } else {
        log_info(log_storage, "Archivo %s ya existe.", path_blocks_hash_index_config_file);
    }

    // Crear directorios físicos y lógicos
    path_physical_blocks_dir = construir_ruta(PUNTO_MONTAJE, DIR_BLOCKS);
    crear_directorio(path_physical_blocks_dir);
    log_info(log_storage,"ruta del blocks: %s",path_physical_blocks_dir);
    

    path_files_dir = construir_ruta(PUNTO_MONTAJE, DIR_FILES);
    log_info(log_storage,"ruta de path_files_dir: %s",path_files_dir);
    crear_directorio(path_files_dir);
    
    funcion_para_create_file ("initial_file", "BASE");
    crear_bloque_inicial();

    log_info(log_storage, "FileSystem inicializado correctamente en %s", PUNTO_MONTAJE);
}

void crear_bloque_inicial(){//creacion de bloques fisicos. ESTA MODELADO SOLO PARA EL BLOQUE 0 X AHORA
    char* block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");
    FILE* archivo = fopen(block0, "w+");
    log_info(log_storage, "Archivo %s creado.", block0);
    char cero = '0';
    for(int i=0;i<BLOCK_SIZE;i++){
        fwrite(&cero, sizeof(char), 1, archivo);
    
    }
    // se lee el archivo block0000.dat
    char* contenido = malloc(BLOCK_SIZE + 1);
    memset(contenido, 0, BLOCK_SIZE + 1); // Inicializa la memoria con ceros
    fread(contenido, sizeof(char), BLOCK_SIZE, archivo);

    log_info(log_storage, "Contenido del bloque 0 antes del hash: %s", contenido);
    // se hashea todo el contenido del archivo
    char* hash = crypto_md5(contenido, BLOCK_SIZE);
    log_info(log_storage, "HASH : %s", hash);
    fclose(archivo);

    // se abre el otro  archivo del hash
    t_config* hash_config = config_create(path_blocks_hash_index_config_file);
    config_set_value(hash_config, "block0000" ,hash);
    config_save(hash_config); 
    config_destroy(hash_config);
    free(hash);
    free(contenido);

    char* ruta_file_init_ = buscar_directorio(path_files_dir,"initial_file","BASE");
    char* ruta_bloques_file_init = construir_ruta(ruta_file_init_, "logical_blocks");
    char * ruta_logical_block = construir_ruta(ruta_bloques_file_init, "block0000.dat");
    log_info(log_storage, "Ruta del enlace simbolico: %s", ruta_logical_block);
    link(block0, ruta_logical_block);

    char* ruta_meta = construir_ruta(ruta_file_init_, "metadata.config");
    char* tamanio_del_metadata = malloc(10);
    tamanio_del_metadata= string_itoa(BLOCK_SIZE);
    t_config* metadata_config = config_create(ruta_meta);
    config_set_value(metadata_config, "TAMANIO", tamanio_del_metadata);
    config_set_value(metadata_config, "ESTADO", "COMMITED");
    config_set_value(metadata_config, "BLOQUES", "[0]");
    config_save(metadata_config);

    free(block0);
    free(ruta_logical_block);
    free(ruta_file_init_);
    free(ruta_bloques_file_init);
    free(ruta_meta);
    free(tamanio_del_metadata);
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

    FILE* archivo_metadata = fopen(ruta_metadata, "a");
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
    
    creacion_de_hilos_para_escuchar_workers(fd_storage);

    
    pthread_mutex_destroy(&mutex_global_bitmap);
    pthread_mutex_destroy(&mutex_global_blocks_hash_index);
    pthread_mutex_destroy(&mutex_global_files_metadata);
    pthread_mutex_destroy(&mutex_connected_workers_list);
    return 0;
}

char* buscar_directorio(char* base_path, char* padre, char* objetivo) {
    DIR* dir;
    struct dirent* entry;
    char ruta[PATH_MAX];

    // Construir la ruta del "padre" dentro del punto de montaje
    snprintf(ruta, sizeof(ruta), "%s/%s", base_path, padre);

    dir = opendir(ruta);
    if (!dir) {
        fprintf(stderr, "No se pudo abrir %s: %s\n", ruta, strerror(errno));
        return NULL;
    }

    // Recorremos lo que esta dentro del directorio padre
    while ((entry = readdir(dir)) != NULL) {
        // Ignorar "." y ".."
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        char subruta[PATH_MAX];
        snprintf(subruta, sizeof(subruta), "%s/%s", ruta, entry->d_name);

        struct stat st;
        if (stat(subruta, &st) == -1)
            continue;

        if (S_ISDIR(st.st_mode)) {
            // Si encontramos el directorio objetivo --> devolver ruta completa
            if (strcmp(entry->d_name, objetivo) == 0) {
                closedir(dir);
                return strdup(subruta);
            }

            // Buscar recursivamente dentro
            char* encontrado = buscar_directorio(subruta, "", objetivo);
            if (encontrado) {
                closedir(dir);
                return encontrado;
            }
        }
    }

    closedir(dir);
    return NULL;
}