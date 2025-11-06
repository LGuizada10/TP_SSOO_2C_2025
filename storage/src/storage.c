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
    int worker_id;
    while (key) {
        op_code cod_operacion = recibir_operacion(*socket_del_worker);
        log_info(log_storage, "Codigo de operacion cpu: %d",cod_operacion);
        switch (cod_operacion) {
        case HANDSHAKE_STORAGE_WORKER:
            // RECIBIR RESPUESTA DEL WORKER
            t_buffer* buffer_ejemplo = recibir_buffer(*socket_del_worker);
            worker_id = extraer_int_buffer(buffer_ejemplo);

            log_info(log_storage,"##Se conecta el Worker <%d> - Cantidad de Workers: <%d>", worker_id,cantidad_total_de_workers);
            
            pthread_mutex_lock(&mutex_cantidad_de_workers);
            cantidad_total_de_workers++; 
            pthread_mutex_unlock(&mutex_cantidad_de_workers);

            // ENVIAR RESPUESTA AL WORKER
            t_buffer* buffer_enviar_ejemplo_al_worker = crear_buffer();
            cargar_string_al_buff(buffer_enviar_ejemplo_al_worker, "OK");
            t_paquete* paquete_para_enviar_al_worker = crear_super_paquete(HANDSHAKE_STORAGE_WORKER, buffer_enviar_ejemplo_al_worker);
            log_info(log_storage, "Se envia mensaje al worker %d", *socket_del_worker);
            enviar_paquete(paquete_para_enviar_al_worker, *socket_del_worker);
            eliminar_paquete(paquete_para_enviar_al_worker);
            break;
        case CREACION_FILE: 
            t_buffer* buffer_creacion_file = recibir_buffer(*socket_del_worker);
            int query_Id = extraer_int_buffer(buffer_creacion_file);
            char* nombre_file = extraer_string_buffer(buffer_creacion_file);
            char* creacion_tag = extraer_string_buffer(buffer_creacion_file);

            usleep(RETARDO_OPERACION * 1000);

            funcion_para_create_file (nombre_file, creacion_tag);
            log_info(log_storage,"##<%d> - File Creado <%s>:<%s>", query_Id,nombre_file,creacion_tag);
            free(nombre_file);
            free(creacion_tag);

            t_buffer* buffer_respuesta_creacion_file = crear_buffer();
            cargar_string_al_buff(buffer_respuesta_creacion_file, "OK");
            t_paquete* paquete_respuesta_creacion_file = crear_super_paquete(CREACION_FILE, buffer_respuesta_creacion_file);
            enviar_paquete(paquete_respuesta_creacion_file, *socket_del_worker);
            eliminar_paquete(paquete_respuesta_creacion_file);

            

            
            break;
        case TRUNCADO_ARCHIVO:
            t_buffer* buffer_truncado = recibir_buffer(*socket_del_worker);
            int query_identificador=extraer_int_buffer(buffer_truncado);
            char* file_name = extraer_string_buffer(buffer_truncado);
            char* tag = extraer_string_buffer(buffer_truncado);
            int size_new = extraer_int_buffer(buffer_truncado);
            usleep(RETARDO_OPERACION * 1000);
            if( truncate_file(file_name,tag,size_new,query_identificador)){
                enviar_respuesta_a_worker("OK", socket_del_worker, TRUNCADO_ARCHIVO);
            }else{
                enviar_respuesta_a_worker("File / Tag inexistente",socket_del_worker,TRUNCADO_ARCHIVO);
            }
            log_info(log_storage, "##<%d> - File Truncado <%s>:<%s> - Tamaño: <%d>", query_identificador,file_name,tag,size_new);
            free(file_name);
            free(tag);
            break;
        case TAG_FILE:
            t_buffer* buff_tag = recibir_buffer(*socket_del_worker);
            int query_tag_file_ID = extraer_int_buffer(buff_tag); 
            char* src_file = extraer_string_buffer(buff_tag); // origen
            char* src_tag = extraer_string_buffer(buff_tag); //origen
            char* dest_file = extraer_string_buffer(buff_tag);
            char* dest_tag = extraer_string_buffer(buff_tag);
            usleep(RETARDO_OPERACION * 1000);
            if(duplicar_tag(src_file,src_tag,dest_file,dest_tag,query_tag_file_ID)){
                enviar_respuesta_a_worker("OK",socket_del_worker,TAG_FILE);
            }else{
                enviar_respuesta_a_worker("NO",socket_del_worker,TAG_FILE);
            }
            log_info(log_storage, "##<%d> - Tag creado <%s>:<%s>", query_tag_file_ID,dest_file,dest_tag);

            free(src_file);
            free(src_tag);
            free(dest_file);
            free(dest_tag);
            break;
        case COMMIT_TAG:
            t_buffer* buffer_commited_tag = recibir_buffer(*socket_del_worker);
            int QUERY_ID = extraer_int_buffer(buffer_commited_tag);
            char* src_file_commit = extraer_string_buffer(buffer_commited_tag);
            char* src_tag_commit = extraer_string_buffer(buffer_commited_tag);
            usleep(RETARDO_OPERACION * 1000);
            log_info(log_storage, "##<%d> - Commit de File:Tag <%s>:<%s>", QUERY_ID,src_file_commit,src_tag_commit);
            if(commitear_tag(src_file_commit,src_tag_commit,QUERY_ID)){
                enviar_respuesta_a_worker("OK",socket_del_worker,COMMIT_TAG);
            }else{
                 enviar_respuesta_a_worker("NO",socket_del_worker,COMMIT_TAG);
            }
            free(src_file_commit);
            free(src_tag_commit);
            break;
        case ESCRITURA_BLOQUE:
            t_buffer* buffer_escritura = recibir_buffer(*socket_del_worker);
            int query_id_escritura = extraer_int_buffer(buffer_escritura);
            char* nombre_file_escritura = extraer_string_buffer(buffer_escritura);
            char* tag_escritura = extraer_string_buffer(buffer_escritura);
            int numero_bloque_logico = extraer_int_buffer(buffer_escritura);
            void* data_a_escribir = extraer_buffer(buffer_escritura);
            escribir_bloque(query_id_escritura, nombre_file_escritura, tag_escritura, numero_bloque_logico, data_a_escribir, socket_del_worker);
            usleep(RETARDO_OPERACION * 1000);
            usleep(RETARDO_ACCESO_BLOQUE * 1000);
            free(nombre_file_escritura);
            free(tag_escritura);
            free(data_a_escribir);
            break;
        case LECTURA_BLOQUE:
            t_buffer* buffer_lectura = recibir_buffer(*socket_del_worker);
            int query_id_lectura = extraer_int_buffer(buffer_lectura);
            char* nombre_file_lectura = extraer_string_buffer(buffer_lectura);
            char* tag_lectura = extraer_string_buffer(buffer_lectura);
            int numero_bloque_logico_lectura = extraer_int_buffer(buffer_lectura);
            usleep(RETARDO_OPERACION * 1000);
            usleep(RETARDO_ACCESO_BLOQUE * 1000);
            lectura(query_id_lectura, nombre_file_lectura, tag_lectura, numero_bloque_logico_lectura, socket_del_worker);
            free(nombre_file_lectura);
            free(tag_lectura);

            break;
        case ELIMINAR_TAG:

            t_buffer* buffer_eliminar_tag = recibir_buffer(*socket_del_worker);
            int query_id_eliminar_tag = extraer_int_buffer(buffer_eliminar_tag);
            char* nombre_file_eliminar_tag = extraer_string_buffer(buffer_eliminar_tag);
            char* tag_eliminar_tag = extraer_string_buffer(buffer_eliminar_tag);
            usleep(RETARDO_OPERACION * 1000);
            char * ruta_file_eliminar = construir_ruta(path_files_dir, nombre_file_eliminar_tag);

            construir_ruta(ruta_file_eliminar, "metadata.config");
            eliminar_tag(ruta_file_eliminar, tag_eliminar_tag, socket_del_worker,query_id_eliminar_tag,nombre_file_eliminar_tag);
            log_info(log_storage, "##<%d> - Tag Eliminado <%s>:<%s>", query_id_eliminar_tag, nombre_file_eliminar_tag,tag_eliminar_tag);
            free(ruta_file_eliminar);
            free(buffer_eliminar_tag);
            free(nombre_file_eliminar_tag);
            free(tag_eliminar_tag);
            break;
        default:
            if (cod_operacion == -1) {
                log_error(log_storage, "Cerrando conexion con el worker %d", *socket_del_worker);
                pthread_mutex_lock(&mutex_cantidad_de_workers);
                cantidad_total_de_workers--;
                pthread_mutex_unlock(&mutex_cantidad_de_workers);
                log_info(log_storage, "##Se desconecta el Worker <%d> - Cantidad de Workers: <%d>", worker_id, cantidad_total_de_workers);
                key = false;
            } else {
                log_warning(log_storage, "Operacion desconocida de storage");
            }
            break;
        }
    }
    close(*socket_del_worker); // Cerrar el socket al finalizar
    free(socket_del_worker); // Liberar el socket
}

void lectura(int query_id_lectura, char* nombre_file_lectura, char* tag_lectura, int numero_bloque_logico_lectura, int* socket_del_worker) {
    struct stat st;
    char* ruta_lectura = construir_ruta(path_files_dir, nombre_file_lectura);
    if(stat(ruta_lectura, &st) == -1){
        log_warning(log_storage, "El File %s no existe", nombre_file_lectura);
        enviar_respuesta_a_worker("File inexistente", socket_del_worker, LECTURA_BLOQUE);
        return;
    }
    ruta_lectura = construir_ruta(ruta_lectura, tag_lectura);
    if(stat(ruta_lectura, &st) == -1){
        log_warning(log_storage, "El Tag %s no existe en el File %s", tag_lectura, nombre_file_lectura);
        enviar_respuesta_a_worker("Tag inexistente", socket_del_worker, LECTURA_BLOQUE);
        return;
    }
    char* ruta_meta_lectura = string_duplicate(ruta_lectura);
    ruta_meta_lectura = construir_ruta(ruta_meta_lectura, "metadata.config");
    t_config* config_meta_lectura = config_create(ruta_meta_lectura);
    char** bloques_asignados_lectura = config_get_array_value(config_meta_lectura, "BLOQUES");
    t_list* lista_bloques_lectura = list_create();
    for (int i = 0; bloques_asignados_lectura[i] != NULL; i++) {
        list_add(lista_bloques_lectura, strdup(bloques_asignados_lectura[i])); // strdup para copiar el string a la lista
    }
    if(numero_bloque_logico_lectura >= list_size(lista_bloques_lectura)){
        log_warning(log_storage, "El bloque lógico %d no está asignado en %s:%s, lectura fuera de limite", numero_bloque_logico_lectura, nombre_file_lectura, tag_lectura);
        enviar_respuesta_a_worker("Bloque lógico no asignado", socket_del_worker, LECTURA_BLOQUE);
        return;
    }
    char* ruta_bloque_logico_especifico_lectura = string_duplicate(ruta_lectura);
    ruta_bloque_logico_especifico_lectura = construir_ruta(ruta_bloque_logico_especifico_lectura, "logical_blocks");
    char numero_bloque_formateado[13]; // "000000.dat" + '\0'
    sprintf(numero_bloque_formateado, "%06d.dat", numero_bloque_logico_lectura);
    ruta_bloque_logico_especifico_lectura = construir_ruta(ruta_bloque_logico_especifico_lectura, numero_bloque_formateado);
    FILE* archivo_bloque_logico_lectura = fopen(ruta_bloque_logico_especifico_lectura, "rb");
    char* data_leida = malloc(BLOCK_SIZE + 1);
    fread(data_leida, sizeof(char), BLOCK_SIZE, archivo_bloque_logico_lectura);
    data_leida[BLOCK_SIZE] = '\0';
    log_info(log_storage, "##<%d> - Bloque Lógico Leído <%s>:<%s> - Número de Bloque: <%d>", query_id_lectura, nombre_file_lectura, tag_lectura, numero_bloque_logico_lectura);
    log_info(log_storage, "data leida: %s", data_leida);
    fclose(archivo_bloque_logico_lectura);
//    enviar_respuesta_a_worker(data_leida, socket_del_worker, LECTURA_BLOQUE);
    free(data_leida);
}

// Función para eliminar un Tag específico dentro de un archivo
void eliminar_tag(char* path_file_name, char* nombre_tag, int* socket_del_worker, int query_id, char* file_name_eliminar) {
    struct stat st;
    if (stat(path_file_name, &st) != 0) {
        enviar_respuesta_a_worker("Tag inexistente", socket_del_worker, ELIMINAR_TAG);
        return;
    }

    char* path_tag = construir_ruta(path_file_name, nombre_tag);

    if (access(path_tag, F_OK) != 0) {
        enviar_respuesta_a_worker("Tag inexistente", socket_del_worker, ELIMINAR_TAG);
        free(path_tag);
        return;
    }

    // Leer metadata del tag
    char* path_metadata = string_from_format("%s/metadata.config", path_tag);
    t_config* metadata = config_create(path_metadata);

    if (metadata == NULL) {
        log_info(log_storage, "No se pudo abrir el metadata del tag '%s'\n", nombre_tag);
        free(path_tag);
        free(path_metadata);
        return;
    }

    // Obtener lista de bloques lógicos
    char** bloques = config_get_array_value(metadata, "BLOQUES");

    // Ruta de bloques lógicos
    char* path_logical_blocks = construir_ruta(path_tag, "logical_blocks");

    // Recorrer y hacer unlink de cada bloque lógico
    for (int i = 0; bloques[i] != NULL; i++) {
        char* path_logico = string_from_format("%s/%06d.dat", path_logical_blocks, i);
        char* bloque_fisico = string_from_format("block%04d.dat", atoi(bloques[i]));
        char* bloque_logico = string_from_format("%06d.dat", i);

        if (unlink(path_logico) == 0) {
            log_info(log_storage, "##<%d> - <%s>:<%s> Se eliminó el hard link del bloque lógico <%s> al bloque físico <%s>",
                     query_id, file_name_eliminar, nombre_tag, bloque_logico, bloque_fisico);
        } else {
            log_error(log_storage, "Error al desvincular bloque lógico");
        }

        // Liberar memoria de las cadenas creadas
        free(path_logico);
        free(bloque_fisico);
        free(bloque_logico);
    }

    // Recorrer bloques físicos asignados y liberar en bitmap si no están referenciados
    for (int i = 0; bloques[i] != NULL; i++) {
        char* ruta_bloque = string_from_format("%s/block%04d.dat", path_physical_blocks_dir, atoi(bloques[i]));

        if (stat(ruta_bloque, &st) == 0) {
            if (st.st_nlink == 1) {
                log_info(log_storage, "El bloque físico '%s' tiene un solo enlace. Mostrando bitmap...\n", ruta_bloque);
                cambiar_estado_bloque_a_libre(atoi(bloques[i]), query_id);
            } else {
                log_info(log_storage, "El bloque físico '%s' aún tiene %lu enlaces.\n", ruta_bloque, st.st_nlink);
            }
        } else {
            log_info(log_storage, "No se pudo acceder al bloque físico '%s' (%s)\n", ruta_bloque, strerror(errno));
        }

        // Liberar memoria de la cadena creada
        free(ruta_bloque);
    }

    // Eliminar el directorio del tag recursivamente hasta que no queden archivos
    eliminar_directorio_recursivo(path_tag);
    log_info(log_storage, "Tag '%s' eliminado correctamente.\n", nombre_tag);

    // Liberar memoria
    config_destroy(metadata);
    string_array_destroy(bloques);
    free(path_tag);
    free(path_metadata);
    free(path_logical_blocks);
}

void eliminar_directorio_recursivo(char* path) {
    DIR* dir = opendir(path);
    if (!dir) return;

    struct dirent* entry;
    char full_path[512];

    while ((entry = readdir(dir)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        snprintf(full_path, sizeof(full_path), "%s/%s", path, entry->d_name);

        struct stat st;
        if (stat(full_path, &st) == 0) {
            if (S_ISDIR(st.st_mode)) {
                eliminar_directorio_recursivo(full_path);
                rmdir(full_path);
            } else {
                unlink(full_path);
            }
        }
    }

    closedir(dir);
    rmdir(path);
}


void cambiar_estado_bloque_a_libre( int indice_bloque,int id_query) {
    pthread_mutex_lock(&mutex_global_bitmap);

    if (indice_bloque < 0 || indice_bloque >= bitarray_get_max_bit(global_bitmap)) {
        log_error(log_storage, "Índice de bloque fuera de rango: %d", indice_bloque);
        pthread_mutex_unlock(&mutex_global_bitmap);
        return;
    }

    bool estado_actual = bitarray_test_bit(global_bitmap, indice_bloque);

    if (estado_actual) {
        bitarray_clean_bit(global_bitmap, indice_bloque);
        log_info(log_storage, "##<%d> - Bloque Físico Liberado - Número de Bloque: <%d>",id_query, indice_bloque);

    } 

    // Abrir archivo bitmap en modo escritura binaria
    FILE* archivo_bitmap = fopen(path_bitmap_bin_file, "wb");
    if (archivo_bitmap == NULL) {
        log_error(log_storage, "No se pudo abrir el archivo bitmap.bin para guardar cambios");
        pthread_mutex_unlock(&mutex_global_bitmap);
        return;
    }

    size_t tamanio_bytes = global_bitmap->size;
    size_t escritos = fwrite(global_bitmap->bitarray, sizeof(uint8_t), tamanio_bytes, archivo_bitmap);
    fclose(archivo_bitmap);

    if (escritos != tamanio_bytes) {
        log_error(log_storage, "Error al escribir el bitmap actualizado en disco");
    } else {
        log_info(log_storage, "Bitmap actualizado correctamente en disco");
    }

    pthread_mutex_unlock(&mutex_global_bitmap);
}






void crear_directorio( char* path) {
    if (mkdir(path, 0777) == -1) {
        if (errno == EEXIST) {
            log_info(log_storage,"Directorio %s ya existe.\n", path);
        } else {
            fprintf(stderr, "No se pudo crear el directorio %s: %s\n", path, strerror(errno));
            exit(EXIT_FAILURE);
        }
    } else {
        log_info(log_storage,"Directorio %s creado.\n", path);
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
            // Calcular cantidad de bloques físicos
        int cantidad_bloques = FS_SIZE / BLOCK_SIZE;
        log_info(log_storage, "Cantidad de bloques físicos a crear: %d", cantidad_bloques);
        // Crear los bloques físicos
        for (int i = 1; i < cantidad_bloques; i++) {
            char nombre_bloque[20]; // "block" + 4 dígitos + ".dat" + '\0' = 15, un poco más para seguridad
            sprintf(nombre_bloque, "block%04d.dat", i);
        
            char ruta_bloque[256]; // Ajustar según longitud máxima de path
            snprintf(ruta_bloque, sizeof(ruta_bloque), "%s/%s", path_physical_blocks_dir, nombre_bloque);
        
            // Si el bloque no existe, crearlo
            if (access(ruta_bloque, F_OK) == -1) {
                FILE* bloque = fopen(ruta_bloque, "w+"); // w+ para crear y permitir lectura/escritura
                if (bloque == NULL) {
                    log_error(log_storage, "No se pudo crear el bloque %s", ruta_bloque);
                    continue;
                }
                
                fclose(bloque);
                log_info(log_storage, "Bloque creado: %s", ruta_bloque);
            } else {
                log_info(log_storage, "El bloque %s ya existe, se omite creación.", ruta_bloque);
            }
        }
        log_info(log_storage, "Inicialización de bloques físicos completada correctamente.");
            return;
        }
}

int buscar_primer_bit_libre(t_bitarray* bitarray) {
    for (size_t i = 0; i < bitarray_get_max_bit(bitarray); i++) {
        if (!bitarray_test_bit(bitarray, i)) {
            return i; // Retorna la posición del primer bit en 0
        }
    }
    return -1; // No se encontró ningún bit en 0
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
        log_info(log_storage, "Tamaño en bytes del bitarray: %zu", tamanio_bytes);

        // Crear buffer inicializado en ceros
        uint8_t* buffer = calloc(tamanio_bytes, sizeof(uint8_t));
        if (buffer == NULL) {
            log_error(log_storage, "Error al asignar memoria para el bitmap");
            return;
        }

        // Crear la estructura bitarray
        global_bitmap = bitarray_create_with_mode((char *)buffer, tamanio_bytes, LSB_FIRST);
        if (global_bitmap == NULL) {
            log_error(log_storage, "Error al crear la estructura bitarray");
            free(buffer);
            return;
        }

        // Marcar bloque 0 como ocupado (para el initial_file)
        bitarray_set_bit(global_bitmap, 0);
        log_info(log_storage, "Bloque 0 marcado como ocupado para initial_file");

        // Persistir el bitmap en disco
        archivo_bitmap = fopen(ruta_bitMap, "wb");
        if (archivo_bitmap == NULL) {
            log_error(log_storage, "Error al crear el archivo bitmap.bin");
            bitarray_destroy(global_bitmap);
            free(buffer);
            return;
        }

        size_t escritos = fwrite(buffer, sizeof(uint8_t), tamanio_bytes, archivo_bitmap);
        if (escritos != tamanio_bytes) {
            log_error(log_storage, "Error al escribir el bitmap en disco");
            fclose(archivo_bitmap);
            bitarray_destroy(global_bitmap);
            free(buffer);
            return;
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
            return;
        }

        size_t leidos = fread(buffer, sizeof(uint8_t), tamanio_leer, archivo_bitmap);
        if (leidos != tamanio_leer) {
            log_error(log_storage, "Error al leer el archivo bitmap.bin");
            free(buffer);
            fclose(archivo_bitmap);
            return;
        }

        fclose(archivo_bitmap);

        // Si el archivo era más pequeño, completar con ceros
        if (tamanio_leer < tamanio_esperado) {
            uint8_t* buffer_realloc = realloc(buffer, tamanio_esperado);
            if (buffer_realloc == NULL) {
                log_error(log_storage, "Error al realocar memoria para el bitmap");
                free(buffer);
                return;
            }
            buffer = buffer_realloc;
            memset(buffer + tamanio_leer, 0, tamanio_esperado - tamanio_leer);
        }

        // Crear la estructura bitarray
        global_bitmap = bitarray_create_with_mode((char*)buffer, tamanio_esperado, LSB_FIRST);
        if (global_bitmap == NULL) {
            log_error(log_storage, "Error al crear la estructura bitarray");
            free(buffer);
            return;
        }

        log_info(log_storage, "Bitmap cargado correctamente. Tamaño: %d bloques (%zu bytes)", 
                 cantidad_bloques, tamanio_esperado);
    }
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
                log_info(log_storage,"Directorio eliminado: %s\n", full_path);
            }
        } else {
            // Es archivo → eliminar
            if (remove(full_path) == -1) {
                perror("remove");
            } else {
                log_info(log_storage,"Archivo eliminado: %s\n", full_path);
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

    // CREACION DE RUTAS 
    path_superblock_config_file = construir_ruta(PUNTO_MONTAJE, SUPERBLOCK_FILE);
    path_bitmap_bin_file = construir_ruta(PUNTO_MONTAJE, BITMAP_FILE);
    path_blocks_hash_index_config_file = construir_ruta(PUNTO_MONTAJE, HASH_INDEX_FILE);
    path_physical_blocks_dir = construir_ruta(PUNTO_MONTAJE, DIR_BLOCKS);
    path_files_dir = construir_ruta(PUNTO_MONTAJE, DIR_FILES);

    // SE CREAN LOS DIRECTORIOS Y ARCHIVOS 

    if (access(path_blocks_hash_index_config_file, F_OK) == -1) {
        FILE* f = fopen(path_blocks_hash_index_config_file, "a");
        fclose(f);
        log_info(log_storage, "Archivo %s creado.", path_blocks_hash_index_config_file);
    } else {
        log_info(log_storage, "Archivo %s ya existe.", path_blocks_hash_index_config_file);
    }
    crear_directorio(path_physical_blocks_dir);
    log_info(log_storage,"ruta del blocks: %s",path_physical_blocks_dir);
  
    crear_directorio(path_files_dir);
    log_info(log_storage,"ruta de path_files_dir: %s",path_files_dir);

    // INICIALIZACION DE SUPERBLOQUE Y BITMAP

    inicializar_superblock(path_superblock_config_file);
    inicializar_bitmap(path_bitmap_bin_file);

    funcion_para_create_file ("initial_file", "BASE"); 
    crear_bloque_inicial();
    usleep(RETARDO_ACCESO_BLOQUE * 1000);
    log_info(log_storage, "FileSystem inicializado correctamente en %s", PUNTO_MONTAJE);
}

void crear_bloque_inicial() {
    char* block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");
    FILE* archivo = fopen(block0, "r+");  // Intenta abrirlo en modo lectura/escritura

    if (archivo == NULL) {
        // El archivo no existe → se crea
        archivo = fopen(block0, "a+");
        if (archivo == NULL) {
            log_error(log_storage, "No se pudo crear el archivo %s", block0);
            free(block0);
            return;
        }

        log_info(log_storage, "Archivo %s creado.", block0);

        char cero = '0';// NOSE SI EL BLOQUE FISICO DEBERÁ CREAR 
        for (int i = 0; i < BLOCK_SIZE; i++) {
            fwrite(&cero, sizeof(char), 1, archivo);
        }

        fflush(archivo);
        fseek(archivo, 0, SEEK_SET);  // volver al inicio para leer después
    } else {
        log_info(log_storage, "Archivo %s ya existe, se leerán sus valores.", block0);
    }

    // --- Lectura del contenido ---
    char* contenido = malloc(BLOCK_SIZE + 1);
    memset(contenido, 0, BLOCK_SIZE + 1);
    fread(contenido, sizeof(char), BLOCK_SIZE, archivo);
    fclose(archivo);

    log_info(log_storage, "Contenido del bloque 0 antes del hash: %s", contenido);

    // --- Hash ---
    char* hash = crypto_md5(contenido, BLOCK_SIZE);
    log_info(log_storage, "HASH : %s", hash);

    // --- Guardar o actualizar el hash ---
    t_config* hash_config = config_create(path_blocks_hash_index_config_file);
    config_set_value(hash_config, "block0000", hash);
    config_save(hash_config);
    config_destroy(hash_config);

    // --- Crear enlace simbólico si no existe ---
    char* ruta_file_init_ = buscar_directorio(path_files_dir, "initial_file", "BASE");
    char* ruta_bloques_file_init = construir_ruta(ruta_file_init_, "logical_blocks");
    char* ruta_logical_block = construir_ruta(ruta_bloques_file_init, "000000.dat");

    if (access(ruta_logical_block, F_OK) != 0) {
        // Si no existe el enlace simbólico, lo crea
        link(block0, ruta_logical_block);
    } 
    // --- Actualizar metadata ---
    char* ruta_meta = construir_ruta(ruta_file_init_, "metadata.config");
    t_config* metadata_config = config_create(ruta_meta);

    char* tamanio_del_metadata = string_itoa(BLOCK_SIZE);
    config_set_value(metadata_config, "TAMANIO", tamanio_del_metadata);
    config_set_value(metadata_config, "ESTADO", "COMMITED");
    config_set_value(metadata_config, "BLOQUES", "[0]");
    config_save(metadata_config);

    // --- Liberación de memoria ---
    config_destroy(metadata_config);
    free(block0);
    free(ruta_logical_block);
    free(ruta_file_init_);
    free(ruta_bloques_file_init);
    free(ruta_meta);
    free(tamanio_del_metadata);
    free(hash);
    free(contenido);
}
void funcion_para_create_file(char* nombre_file, char* tag) {
    log_info(log_storage, "nombre del archivo %s ", nombre_file);
    log_info(log_storage, "direccion raiz del archivo %s ", path_files_dir);

    pthread_mutex_lock(&mutex_global_files_metadata);

    // --- Construir rutas ---
    char* ruta_file = construir_ruta(path_files_dir, nombre_file);
    char* ruta_tag = construir_ruta(ruta_file, tag);
    char* ruta_metadata = construir_ruta(ruta_tag, "metadata.config");
    char* ruta_logical_blocks = construir_ruta(ruta_tag, "logical_blocks");

    // --- Verificar si el archivo ya existe ---
    if (access(ruta_metadata, F_OK) == 0) {
        log_info(log_storage, "El archivo %s ya existe. Se cargará su metadata.", nombre_file);

        // Cargar la metadata existente
        t_config* metadata_config = config_create(ruta_metadata);
        if (metadata_config == NULL) {
            log_error(log_storage, "No se pudo abrir metadata existente en %s", ruta_metadata);
            pthread_mutex_unlock(&mutex_global_files_metadata);

        }

        char* tamanio = config_get_string_value(metadata_config, "TAMANIO");
        char* estado = config_get_string_value(metadata_config, "ESTADO");
        char* bloques = config_get_string_value(metadata_config, "BLOQUES");

        log_info(log_storage, "Metadata existente: TAMANIO=%s ESTADO=%s BLOQUES=%s",
                 tamanio, estado, bloques);

        // Reconstruir estructuras internas (file y tag)
        t_file* file = malloc(sizeof(t_file));
        file->file_name = strdup(nombre_file);
        file->tags = dictionary_create();
        pthread_mutex_init(&file->mutex_tags_map, NULL);

        t_tag_metadata* tag_metadata = malloc(sizeof(t_tag_metadata));
        tag_metadata->tag_name = strdup(tag);
        tag_metadata->size = atoi(tamanio);
        tag_metadata->status = strcmp(estado, "COMMITED") == 0 ? COMMITED : WORK_IN_PROGRESS;
        tag_metadata->physical_blocks = list_create(); // podrías parsear "BLOQUES" si querés rearmar la lista
        pthread_mutex_init(&tag_metadata->mutex_metadata, NULL);

        dictionary_put(file->tags, tag, tag_metadata);
        dictionary_put(global_files_metadata, nombre_file, file);

        config_destroy(metadata_config);
        log_info(log_storage, "Metadata cargada correctamente en memoria.");

    } else {
        // --- Crear nuevo archivo ---
        log_info(log_storage, "Creando nueva estructura para %s", nombre_file);

        crear_directorio(ruta_file);
        crear_directorio(ruta_tag);
        crear_directorio(ruta_logical_blocks);

        // Crear y configurar metadata nueva
        FILE* archivo_metadata = fopen(ruta_metadata, "w");
        if (archivo_metadata == NULL) {
            log_error(log_storage, "Error creando metadata en %s", ruta_metadata);
            pthread_mutex_unlock(&mutex_global_files_metadata);
        }

        fclose(archivo_metadata);

        t_config* metadata_config = config_create(ruta_metadata);
        config_set_value(metadata_config, "TAMANIO", "0");
        config_set_value(metadata_config, "ESTADO", "WORK_IN_PROGRESS");
        config_set_value(metadata_config, "BLOQUES", "[]");
        config_save(metadata_config);
        config_destroy(metadata_config);

        // Crear estructuras internas
        t_file* file = malloc(sizeof(t_file));
        file->file_name = strdup(nombre_file);
        file->tags = dictionary_create();
        pthread_mutex_init(&file->mutex_tags_map, NULL);

        t_tag_metadata* tag_metadata = malloc(sizeof(t_tag_metadata));
        tag_metadata->tag_name = strdup(tag);
        tag_metadata->size = 0;
        tag_metadata->status = WORK_IN_PROGRESS;
        tag_metadata->physical_blocks = list_create();
        pthread_mutex_init(&tag_metadata->mutex_metadata, NULL);

        dictionary_put(file->tags, tag, tag_metadata);
        dictionary_put(global_files_metadata, nombre_file, file);

        log_info(log_storage, "Archivo %s creado con su metadata inicial.", nombre_file);
    }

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
    pthread_mutex_init(&mutex_cantidad_de_workers, NULL);
    
    pthread_mutex_lock(&mutex_cantidad_de_workers);
    cantidad_total_de_workers=0; 
    pthread_mutex_unlock(&mutex_cantidad_de_workers);

    global_files_metadata = dictionary_create();



    comenzar_archivo_configuracion(argv[1]);
    int fd_storage = iniciar_servidor(PUERTO_ESCUCHA, log_storage, "SERVIDOR STORAGE");
    log_info(log_storage, "SE CREA EL SERVIDOR STORAGE");
    inicializar_el_fs ( );
    // -------------- PRUEBAS ---------------
    
    // Crear un archivo y asignarle un tag
    funcion_para_create_file("archivo_prueba", "tag_prueba");

    // Truncar el archivo a 2 bloques lógicos
    if (truncate_file("archivo_prueba", "tag_prueba", 2 * BLOCK_SIZE, 1)) {
        log_info(log_storage, "Archivo truncado a 2 bloques lógicos");
    } else {
        log_info(log_storage, "Error al truncar el archivo");
    }

    // Escribir el mismo contenido en ambos bloques lógicos
    void* contenido_duplicado = "este texto estaba duplicado pero ya no deberia de estarlo";
    escribir_bloque(1, "archivo_prueba", "tag_prueba", 0, contenido_duplicado, NULL);
    escribir_bloque(1, "archivo_prueba", "tag_prueba", 1, contenido_duplicado, NULL);

    // Leer los bloques para verificar que tienen el mismo contenido (opcional)
    lectura(1, "archivo_prueba", "tag_prueba", 0, NULL);
    lectura(1, "archivo_prueba", "tag_prueba", 1, NULL);

    // Commitear el tag para que se realice la deduplicación
    if (commitear_tag("archivo_prueba", "tag_prueba", 1)) {
        log_info(log_storage, ":D COMMIT TAG HECHO");
    } else {
        log_info(log_storage, "NO SE HIZO UN CARAIO del COMMIT TAG");
    }

    // ---------- PRUEBAS -----------------------
    //creacion_de_hilos_para_escuchar_workers(fd_storage);

    
    pthread_mutex_destroy(&mutex_global_bitmap);
    pthread_mutex_destroy(&mutex_global_blocks_hash_index);
    pthread_mutex_destroy(&mutex_global_files_metadata);
    pthread_mutex_destroy(&mutex_connected_workers_list);
    pthread_mutex_destroy(&mutex_cantidad_de_workers);
    return 0;
}

char* buscar_directorio(char* base_path, char* padre, char* objetivo) {
    DIR* dir;
    struct dirent* entry;
    char ruta[2048];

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


bool duplicar_tag(char* nombre_archivo_origen, char* tag_origen, char* nombre_archivo_destino, char* tag_destino,int query_id) {
    // Construir rutas base
    char* path_archivo_origen = construir_ruta(path_files_dir, nombre_archivo_origen);
    char* path_tag_origen = construir_ruta(path_archivo_origen, tag_origen);

    char* path_archivo_destino = construir_ruta(path_files_dir, nombre_archivo_destino);
    char* path_tag_destino = construir_ruta(path_archivo_destino, tag_destino);

    // Verificar existencia del archivo (directorio) destino
    struct stat st;
    if (stat(path_archivo_destino, &st) != 0) {
        log_info(log_storage, " El archivo destino '%s' no existe.", nombre_archivo_destino);

        return false;
    }

    // Verificar si el tag destino ya existe dentro del archivo destino
    if (stat(path_tag_destino, &st) == 0) {
        log_info(log_storage, " El tag destino '%s' ya existe dentro del archivo '%s'.", tag_destino, nombre_archivo_destino);
        free(path_archivo_origen);
        free(path_tag_origen);
        free(path_archivo_destino);
        free(path_tag_destino);
        return false;

    }

    // Crear el nuevo tag dentro del archivo destino
    mkdir(path_tag_destino, 0777);
    char* path_logical_destino = construir_ruta(path_tag_destino, "logical_blocks");
    mkdir(path_logical_destino, 0777);

    // Copiar metadata.config
    char* path_metadata_origen = construir_ruta(path_tag_origen, "metadata.config");
    char* path_metadata_destino = construir_ruta(path_tag_destino, "metadata.config");

    FILE* src = fopen(path_metadata_origen, "r+");
    FILE* dst = fopen(path_metadata_destino, "w+");
    if (!src || !dst) {
        if (!src) log_info(log_storage, " No se pudo abrir metadata origen: %s", path_metadata_origen);
        if (!dst) log_info(log_storage, " No se pudo crear metadata destino: %s", path_metadata_destino);
        if (src) fclose(src);
        if (dst) fclose(dst);
        free(path_archivo_origen);
        free(path_tag_origen);
        free(path_archivo_destino);
        free(path_tag_destino);
        free(path_logical_destino);
        free(path_metadata_origen);
        free(path_metadata_destino);

    }

    char buffer[1024];
    size_t n;
    while ((n = fread(buffer, 1, sizeof(buffer), src)) > 0) { //copiando todo el contenido del metadata.config del archivo original
        fwrite(buffer, 1, n, dst);
    }
    fclose(src);
    fclose(dst);

    // Modificar el estado del nuevo metadata
    t_config* metadata = config_create(path_metadata_destino);
    config_set_value(metadata, "ESTADO", "WORK_IN_PROGRESS");
    char** bloques = config_get_array_value(metadata, "BLOQUES"); // "[14,4,5,2,1]"
    config_save(metadata);
    config_destroy(metadata);
    t_list* lista_bloques = list_create();
    for (int i = 0; bloques[i] != NULL; i++) {
        list_add(lista_bloques, strdup(bloques[i])); // strdup para copiar el string a la lista
    }
// --------------------------------------

    char* num_bloque = string_new();
    for (int i = 0; i < list_size(lista_bloques); i++) {
        char* num_bloque = list_get(lista_bloques, i); // "14", "4", etc.

        // Ruta del bloque físico original
        char* bloque_fisico = string_new();
        string_append(&bloque_fisico, path_physical_blocks_dir);
        string_append(&bloque_fisico, "/block");

        char num_str[10];
        sprintf(num_str, "%04d", atoi(num_bloque));
        string_append(&bloque_fisico, num_str);
        string_append(&bloque_fisico, ".dat");

        // Nombre lógico nuevo (secuencial)
        char bloque_logico_dest[512];
        sprintf(bloque_logico_dest, "%s/%06d.dat", path_logical_destino, i);

        // Crear hard link
        if (link(bloque_fisico, bloque_logico_dest) == -1) {
            log_info(log_storage, "Error al crear hard link de %s --> %s (%s)",
                     bloque_fisico, bloque_logico_dest, strerror(errno));
        } else {
            log_info(log_storage, "##<%d> - <%s>:<%s> Se agregó el hard link del bloque lógico <%s> al bloque físico <%s>", query_id,nombre_archivo_destino,tag_destino,bloque_logico_dest,bloque_fisico);
        }

        free(bloque_fisico);
    }
    free(num_bloque);
    // ---------------- LIBERAR LISTA DE BLOQUES

    for (int i = 0; i < list_size(lista_bloques); i++) {
        free(list_get(lista_bloques, i));
    }
    list_destroy(lista_bloques);

    // -----------------------------------------

    log_info(log_storage, " Tag '%s' duplicado exitosamente como '%s' dentro de '%s'",  tag_origen, tag_destino, nombre_archivo_destino);
    free(path_archivo_origen);
    free(path_tag_origen);
    free(path_archivo_destino);
    free(path_tag_destino);
    free(path_logical_destino);
    free(path_metadata_origen);
    free(path_metadata_destino);
    if (bloques != NULL) {
        for (int i = 0; bloques[i] != NULL; i++) {
            free(bloques[i]); // liberás cada string
        }
        free(bloques); // liberás el array en sí
    }

    return true;
}

bool truncate_file(char* file_name,char* tag,int size_new,int query_identificador){ 
    char* ruta_file = construir_ruta(path_files_dir, file_name);

    log_info(log_storage, "FILE NAME %s", file_name);
    log_info(log_storage, "TTAG %s",  tag);
    log_info(log_storage, "SIZE NEW: %d", size_new);



    struct stat st;
    if (stat(ruta_file, &st) != 0) {
        log_info(log_storage, " El archivo destino '%s' no existe.", ruta_file);
        free(ruta_file);
        return false;
    }
    char* ruta_tag = construir_ruta(ruta_file, tag);
    if (stat(ruta_tag, &st) != 0) {
        log_info(log_storage, " El directorio FILE / TAG '%s' no existe.", ruta_tag);
        free(ruta_file);
        free(ruta_tag);
        return false;
    }
    char* ruta_metadata = construir_ruta(ruta_tag, "metadata.config");
    t_config* config_file_tag = config_create(ruta_metadata);
    char* viejo_size = config_get_string_value(config_file_tag, "TAMANIO");
    int size_old = atoi(viejo_size);
    int cant_bloques_previos = size_old / BLOCK_SIZE;
    log_info(log_storage, "TRUNCADO DE %s:%s de %d a %d", file_name, tag, size_old, size_new);
    char* size_str = string_itoa(size_new);
    config_set_value(config_file_tag, "TAMANIO", size_str);
    char** array_bloques_fisicos = config_get_array_value(config_file_tag, "BLOQUES");
    t_list* lista_bloques_fisicos_truncate = list_create();
    for (int i = 0; array_bloques_fisicos[i] != NULL; i++) {
        list_add(lista_bloques_fisicos_truncate, strdup(array_bloques_fisicos[i])); // strdup para copiar el string a la lista
    }
    char* ruta_logical_blocks = construir_ruta(ruta_tag, "logical_blocks");
    int cant_bloques_actuales = size_old / BLOCK_SIZE;
    if(size_new > size_old){
        int cant_bloques_a_asignar = ((size_new- size_old) / BLOCK_SIZE);
        log_info(log_storage, "Se deben asignar %d bloques", cant_bloques_a_asignar);
        
        char* block0 = NULL;
        char* nuevo_bloque = NULL;
        char* ruta_nuevo_bloque = NULL;
        for(int i=0; i < cant_bloques_a_asignar; i++){
            
            char* str_cant_bloques_actuales = string_itoa(cant_bloques_actuales);
            int cant_digitos = strlen(str_cant_bloques_actuales);
            if(cant_digitos == 1){ // 000+ num
                nuevo_bloque = string_from_format("00000%s.dat", str_cant_bloques_actuales);
                ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");
                
            }else if(cant_digitos == 2){
                nuevo_bloque = string_from_format("0000%s.dat", str_cant_bloques_actuales);
                ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");

            }else if(cant_digitos == 3){
                nuevo_bloque = string_from_format("000%s.dat", str_cant_bloques_actuales);
                ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");

            }else if(cant_digitos == 4){
                nuevo_bloque = string_from_format("00%s.dat", str_cant_bloques_actuales);
                ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");

            }else if(cant_digitos == 5){
                nuevo_bloque = string_from_format("0%s.dat", str_cant_bloques_actuales);
                ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");

            }
            else if(cant_digitos == 6){
                nuevo_bloque = string_from_format("%s.dat", str_cant_bloques_actuales);
                ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");

            }
            free(str_cant_bloques_actuales);


            link(block0, ruta_nuevo_bloque);
            list_add(lista_bloques_fisicos_truncate, strdup("0"));
            //array_bloques_fisicos[i + cant_bloques_previos]= 0; // [0,0,0,0,0,0,0,0]
            log_info(log_storage, "##<%d> - <%s>:<%s> Se agregó el hard link del bloque lógico <%s> al bloque físico <%s>", query_identificador,file_name,tag,nuevo_bloque,"block0000.dat");
            free(block0);
            free(ruta_nuevo_bloque);
            free(nuevo_bloque);
            cant_bloques_actuales++;
        }
    }else if(size_new < size_old){
        int cant_bloques_a_desasignar = ((size_old - size_new )/ BLOCK_SIZE);
        log_info(log_storage, "Se deben desasignar %d bloques", cant_bloques_a_desasignar);
        for(int i=0; i < cant_bloques_a_desasignar; i++){
            int cant_bloques_actuales = size_old / BLOCK_SIZE;
            char* str_cant_bloques_actuales = string_itoa(cant_bloques_actuales);
            int cant_digitos = strlen(str_cant_bloques_actuales);
            char* bloque_a_eliminar = NULL;
            char* ruta_bloque_a_eliminar = NULL;
            if(cant_digitos == 1){
                bloque_a_eliminar = string_from_format("block000%s.dat", str_cant_bloques_actuales);
                ruta_bloque_a_eliminar = construir_ruta(ruta_logical_blocks, bloque_a_eliminar);
                remove(ruta_bloque_a_eliminar);
            }else if(cant_digitos == 2){
                bloque_a_eliminar = string_from_format("block00%s.dat", str_cant_bloques_actuales);
                ruta_bloque_a_eliminar = construir_ruta(ruta_logical_blocks, bloque_a_eliminar);
                remove(ruta_bloque_a_eliminar);
            }else if(cant_digitos == 3){
                bloque_a_eliminar = string_from_format("block0%s.dat", str_cant_bloques_actuales);
                ruta_bloque_a_eliminar = construir_ruta(ruta_logical_blocks, bloque_a_eliminar);
                remove(ruta_bloque_a_eliminar);
            }else if(cant_digitos == 4){
                bloque_a_eliminar = string_from_format("block%s.dat", str_cant_bloques_actuales);
                ruta_bloque_a_eliminar = construir_ruta(ruta_logical_blocks, bloque_a_eliminar);
                remove(ruta_bloque_a_eliminar);
            }
            struct stat status_bloque_fisico;
            
            char* num_bloque_fisico =NULL;
            num_bloque_fisico = array_bloques_fisicos[cant_bloques_actuales - 1 - i];
            int cant_digitos_fis = strlen(num_bloque_fisico);
            char* bloque_fisico_a_eliminar = NULL;
            if(cant_digitos_fis == 1){
                bloque_fisico_a_eliminar = string_from_format("block000%s.dat", num_bloque_fisico);
            }else if(cant_digitos_fis == 2){
                bloque_fisico_a_eliminar = string_from_format("block00%s.dat", num_bloque_fisico);
            }else if(cant_digitos_fis == 3){
                bloque_fisico_a_eliminar = string_from_format("block0%s.dat", num_bloque_fisico);
            }else if(cant_digitos_fis == 4){
                bloque_fisico_a_eliminar = string_from_format("block%s.dat", num_bloque_fisico);
            }
            char* ruta_bloque_fisico_a_eliminar = NULL;
            ruta_bloque_fisico_a_eliminar = construir_ruta(path_physical_blocks_dir, bloque_fisico_a_eliminar);
            stat(ruta_bloque_fisico_a_eliminar, &status_bloque_fisico);
            if(status_bloque_fisico.st_nlink == 1){
                // ES EL UNICO ENLACE QUE TIENE, ENTONCES LIBERO EL BLOQUE EN EL BITMAP
                int indice_bloque = atoi(num_bloque_fisico);
                pthread_mutex_lock(&mutex_global_bitmap);
                bitarray_clean_bit(global_bitmap, indice_bloque);
                pthread_mutex_unlock(&mutex_global_bitmap);
                FILE* archivo_bitmap = fopen(path_bitmap_bin_file, "wb");
                if (archivo_bitmap == NULL) {
                    log_error(log_storage, "Error al abrir el archivo bitmap.bin para actualizar");
                } else {
                    size_t tamanio_bytes = global_bitmap->size;
                    size_t escritos = fwrite(global_bitmap->bitarray, sizeof(uint8_t), tamanio_bytes, archivo_bitmap);
                    if (escritos != tamanio_bytes) {
                        log_error(log_storage, "Error al escribir el bitmap actualizado en disco");
                    } else {
                        log_info(log_storage, "Bitmap actualizado correctamente en disco después de liberar bloque %d", indice_bloque);
                    }
                    fclose(archivo_bitmap);
                }
            }
            free(ruta_bloque_fisico_a_eliminar);
            
            free(bloque_fisico_a_eliminar);
            
            free(bloque_a_eliminar);
            free(ruta_bloque_a_eliminar);  
            free(str_cant_bloques_actuales);
        }
        
    }else if(size_new == size_old){
        log_info(log_storage, "No se realiza ningun cambio en el truncado");
    }

    char* string_de_bloques_truncate = NULL;
    string_de_bloques_truncate = list_to_string(lista_bloques_fisicos_truncate);
    
    config_set_value(config_file_tag, "BLOQUES", string_de_bloques_truncate); 
    config_save(config_file_tag);
    config_destroy(config_file_tag);
    string_array_destroy(array_bloques_fisicos);
    list_destroy_and_destroy_elements(lista_bloques_fisicos_truncate, free);
    free(ruta_logical_blocks);
    free(ruta_file);
    free(size_str);
    free(ruta_tag);
    free(string_de_bloques_truncate);

    free(ruta_metadata);
    return true;
}




void enviar_respuesta_a_worker(char* mensaje, int* socket_worker,op_code opcion){
    // ENVIAR RESPUESTA AL WORKER

    t_buffer* buffer_enviar_ejemplo_al_worker = crear_buffer();
    cargar_string_al_buff(buffer_enviar_ejemplo_al_worker, mensaje);
    t_paquete* paquete_para_enviar_al_worker = crear_super_paquete(opcion, buffer_enviar_ejemplo_al_worker);
    log_info(log_storage, "Se envia mensaje al worker %d", *socket_worker);
    enviar_paquete(paquete_para_enviar_al_worker, *socket_worker);
    eliminar_paquete(paquete_para_enviar_al_worker);
    free(buffer_enviar_ejemplo_al_worker);
}
bool commitear_tag(char* src_file, char* src_tag,int query_identificador){
    char* ruta_commit = construir_ruta(path_files_dir, src_file);
    struct stat st;
    if(stat(ruta_commit, &st) != 0){
        log_error(log_storage, "El file no existe en el commit");
        free(ruta_commit);

        return false;
        
    }
    char* nueva_ruta_commit = construir_ruta(ruta_commit, src_tag);
    free(ruta_commit);  // Liberar memoria previa
    ruta_commit = nueva_ruta_commit;
    if(stat(ruta_commit, &st) != 0){
        log_error(log_storage, "El tag no existe en el commit");
        
        free(ruta_commit);
        return false;
    }
    char* ruta_commit_logical_blocks = construir_ruta(ruta_commit, "logical_blocks");
    char* ruta_commit_meta = construir_ruta(ruta_commit, "metadata.config");
    t_config* metadata_commit = config_create(ruta_commit_meta);
    char* estado_commit = config_get_string_value(metadata_commit, "ESTADO");
    log_info(log_storage, "ESTADO DEL COMMIT: %s", estado_commit);
    if(strcmp(estado_commit, "COMMITED") == 0){
        log_info(log_storage, "El tag ya se encuentra commited");

        config_save(metadata_commit);

        config_destroy(metadata_commit);
        free(ruta_commit);
        free(ruta_commit_logical_blocks);
        free(ruta_commit_meta);
        return false;
        
    }else{
        config_set_value(metadata_commit, "ESTADO", "COMMITED");
        char** bloques_commit = config_get_array_value(metadata_commit, "BLOQUES");
        t_list* lista_bloques_commit = list_create();
        for(int i = 0; bloques_commit[i] != NULL; i++){
            list_add(lista_bloques_commit, strdup(bloques_commit[i]));  // Usar strdup para evitar problemas
        }
        t_config* hash_index_config = config_create(path_blocks_hash_index_config_file);
        char* bloque_key_compare = NULL;
        int value = 0;
        while (!list_is_empty(lista_bloques_commit)){
            char* bloque_key = string_new();
            char* numero_bloque_fisico_char = list_remove(lista_bloques_commit, 0);
            char* numero_bloque_fisico_char_copia = string_duplicate(numero_bloque_fisico_char);
            if(strlen(numero_bloque_fisico_char) < 4){
                char* numero_bloque_fisico_char_padded = string_repeat('0', 4 - strlen(numero_bloque_fisico_char));
                string_append(&numero_bloque_fisico_char_padded, numero_bloque_fisico_char);
                free(numero_bloque_fisico_char);
                numero_bloque_fisico_char = string_duplicate(numero_bloque_fisico_char_padded);
                free(numero_bloque_fisico_char_padded);
            }
            string_append(&bloque_key, "block");
            string_append(&bloque_key, numero_bloque_fisico_char);
            char* hash_block_fis = config_get_string_value(hash_index_config, bloque_key);

            for (int j = 0; j < list_size(lista_bloques_commit); j++) {
                char* num_bloque_fisico_char_compare = list_get(lista_bloques_commit, j);
                char* num_bloque_fisico_char_compare_padded = NULL;
                if (strlen(num_bloque_fisico_char_compare) < 4) {
                    num_bloque_fisico_char_compare_padded = string_repeat('0', 4 - strlen(num_bloque_fisico_char_compare));
                    string_append(&num_bloque_fisico_char_compare_padded, num_bloque_fisico_char_compare);
                } else {
                    num_bloque_fisico_char_compare_padded = string_duplicate(num_bloque_fisico_char_compare);
                }

                free(bloque_key_compare);
                bloque_key_compare = string_new();
                string_append(&bloque_key_compare, "block");
                string_append(&bloque_key_compare, num_bloque_fisico_char_compare_padded);

                char* siguiente_bloque_char = config_get_string_value(hash_index_config, bloque_key_compare);
                if (strcmp(bloque_key, bloque_key_compare) != 0 && siguiente_bloque_char != NULL) {
                    if (strcmp(hash_block_fis, siguiente_bloque_char) == 0) {
                        log_warning(log_storage, "ATENCION: BLOQUES CON CONTENIDO DUPLICADO DETECTADOS EN COMMIT <%s> Y <%s>", bloque_key, bloque_key_compare);
                        char* original = string_duplicate(numero_bloque_fisico_char_copia);
                        int logical_dup = value + j + 1;
                        char* num_bloque_logico_dup = string_itoa(logical_dup);
                        char* num_bloque_logico_dup_padded = NULL;
                        if (strlen(num_bloque_logico_dup) < 6) {
                            num_bloque_logico_dup_padded = string_repeat('0', 6 - strlen(num_bloque_logico_dup));
                            string_append(&num_bloque_logico_dup_padded, num_bloque_logico_dup);
                        } else {
                            num_bloque_logico_dup_padded = string_duplicate(num_bloque_logico_dup);
                        }
                        char* ruta_bloque_duplicado = construir_ruta(ruta_commit_logical_blocks, num_bloque_logico_dup_padded);
                        string_append(&ruta_bloque_duplicado, ".dat");
                        unlink(ruta_bloque_duplicado);
                        log_info(log_storage, "##<%d> - <%s>:<%s> Se eliminó el hard link del bloque lógico <%d> al bloque físico <%s>", query_identificador,src_file,src_tag,logical_dup,bloque_key_compare);
                        char* bloque_key_dat = string_duplicate(bloque_key);
                        string_append(&bloque_key_dat, ".dat");

                        char* ruta_bloque_fisico = construir_ruta(path_physical_blocks_dir, bloque_key_dat);
                        link(ruta_bloque_fisico, ruta_bloque_duplicado);
                        log_info(log_storage, "##<%d> - <%s>:<%s> Se agregó el hard link del bloque lógico <%d> al bloque físico <%s>", query_identificador,src_file,src_tag,logical_dup,bloque_key);
                        free(bloque_key_dat);
                        free(num_bloque_logico_dup);
                        free(num_bloque_logico_dup_padded);
                        bloques_commit[logical_dup] = original;
                        char* string_de_bloques = array_to_string(bloques_commit);
                        config_set_value(metadata_commit, "BLOQUES", string_de_bloques);
                        free(ruta_bloque_duplicado);
                        free(string_de_bloques);
                    }
                }
                free(num_bloque_fisico_char_compare_padded);
            }
            free(numero_bloque_fisico_char_copia);
            free(numero_bloque_fisico_char);
            free(bloque_key);
            value++;
        }
        free(bloque_key_compare);
        config_save(hash_index_config);
        config_destroy(hash_index_config);
        list_destroy_and_destroy_elements(lista_bloques_commit, free);
        string_array_destroy(bloques_commit);
        
    }

    config_save(metadata_commit);
    config_destroy(metadata_commit);
    free(ruta_commit);
    free(ruta_commit_logical_blocks);
    free(ruta_commit_meta);
    return true;
}


void escribir_bloque(int query_id_escritura, char* nombre_file_escritura, char* tag_escritura, int numero_bloque_logico, void* data_a_escribir, int* socket_del_worker) {
    struct stat st_0;
    char* ruta = construir_ruta(path_files_dir, nombre_file_escritura);

    // Verificar existencia del archivo
    if (stat(ruta, &st_0) == -1) {
        log_warning(log_storage, "El File %s no existe", nombre_file_escritura);
        enviar_respuesta_a_worker("File inexistente", socket_del_worker, ESCRITURA_BLOQUE);
        free(ruta);
        return;
    }

    // Verificar existencia del tag
    char* ruta_tag = construir_ruta(ruta, tag_escritura);
    free(ruta);  // Liberar la ruta anterior
    if (stat(ruta_tag, &st_0) == -1) {
        log_warning(log_storage, "El Tag %s no existe en el File %s", tag_escritura, nombre_file_escritura);
        enviar_respuesta_a_worker("Tag inexistente", socket_del_worker, ESCRITURA_BLOQUE);
        free(ruta_tag);
        return;
    }

    // Cargar metadata
    char* ruta_meta = construir_ruta(ruta_tag, "metadata.config");
    t_config* config_meta = config_create(ruta_meta);
    

    char* estado = config_get_string_value(config_meta, "ESTADO");
    if (strcmp(estado, "COMMITED") == 0) {
        log_warning(log_storage, "No se puede escribir en un File:Tag en estado COMMITED");
        enviar_respuesta_a_worker("File:Tag en estado COMMITED", socket_del_worker, ESCRITURA_BLOQUE);
        config_destroy(config_meta);
        free(ruta_meta);
        return;
    }

    char** bloques_asignados = config_get_array_value(config_meta, "BLOQUES");
    if (!bloques_asignados || !bloques_asignados[numero_bloque_logico]) {
        log_warning(log_storage, "El bloque lógico %d no está asignado", numero_bloque_logico);
        enviar_respuesta_a_worker("Bloque lógico no asignado", socket_del_worker, ESCRITURA_BLOQUE);
        string_array_destroy(bloques_asignados); // Liberar el array de bloques
        config_destroy(config_meta);
        free(ruta_meta);
        return;
    }

    int bloque_fisico = atoi(bloques_asignados[numero_bloque_logico]);
    char bloque_path[256];
    sprintf(bloque_path, "%s/block%04d.dat", path_physical_blocks_dir, bloque_fisico);

    struct stat st_1;
    if (stat(bloque_path, &st_1) == -1) {
        log_warning(log_storage, "El bloque físico %d no está asignado en %s:%s", bloque_fisico, nombre_file_escritura, tag_escritura);
        enviar_respuesta_a_worker("Bloque físico inexistente", socket_del_worker, ESCRITURA_BLOQUE);
        config_destroy(config_meta);
        free(ruta_meta);
        return;
    }

    if (st_1.st_nlink > 1) {
        int nuevo_bloque_fisico_index = buscar_primer_bit_libre(global_bitmap);
        if (nuevo_bloque_fisico_index == -1) {
            log_error(log_storage, "No hay bloques físicos libres disponibles");
            enviar_respuesta_a_worker("Sin bloques libres", socket_del_worker, ESCRITURA_BLOQUE);
            config_destroy(config_meta);
            free(ruta_meta);
            return;
        }

        bitarray_set_bit(global_bitmap, nuevo_bloque_fisico_index);
        char nuevo_bloque_path[256];
        sprintf(nuevo_bloque_path, "%s/block%04d.dat", path_physical_blocks_dir, nuevo_bloque_fisico_index);

        log_info(log_storage, "##<%d> - Bloque Físico Reservado - Número de Bloque: <%d>", query_id_escritura, nuevo_bloque_fisico_index);

        char* nuevo_bloque_path_bloque_logico = construir_ruta(ruta_tag, "logical_blocks");
        size_t size_ruta_bloque_logico_especifico = strlen(nuevo_bloque_path_bloque_logico) + strlen("/block") + 4 + strlen(".dat") + 1;

        char* ruta_bloque_logico_especifico = malloc(size_ruta_bloque_logico_especifico);
        if (ruta_bloque_logico_especifico == NULL) {
            log_error(log_storage, "Error al asignar memoria para ruta_bloque_logico_especifico");
            free(nuevo_bloque_path_bloque_logico);
            config_destroy(config_meta);
            free(ruta_meta);
            return;
        }
  
        sprintf(ruta_bloque_logico_especifico, "%s/%06d.dat", nuevo_bloque_path_bloque_logico, numero_bloque_logico);
        log_info(log_storage, "ruta_bloque_logico_especifico: %s", ruta_bloque_logico_especifico);
        free(ruta_tag);  // Liberar la ruta del tag
        if (unlink(ruta_bloque_logico_especifico) == 0) {
            log_info(log_storage, "##<%d> - <%s>:<%s> Se eliminó el hard link del bloque lógico <%d> al bloque físico <%d>",
                     query_id_escritura, nombre_file_escritura, tag_escritura, numero_bloque_logico, bloque_fisico);
        } else {
            log_error(log_storage, "Error al desvincular bloque físico");
        }

        if (link(nuevo_bloque_path, ruta_bloque_logico_especifico) == 0) {
            log_info(log_storage, "##<%d> - <%s>:<%s> Se agregó el hard link del bloque lógico <%d> al bloque físico <%d>",
                     query_id_escritura, nombre_file_escritura, tag_escritura, numero_bloque_logico, nuevo_bloque_fisico_index);
            bloques_asignados[numero_bloque_logico] = string_itoa(nuevo_bloque_fisico_index);
            char* string_de_bloques = array_to_string(bloques_asignados);
            config_set_value(config_meta, "BLOQUES", string_de_bloques);
            free(string_de_bloques);
        } else {
            log_error(log_storage, "Error al vincular bloque lógico al nuevo bloque físico");
        }

        FILE* archivo_nuevo_bloque_fisico = fopen(nuevo_bloque_path, "a");
        if (archivo_nuevo_bloque_fisico == NULL) {
            log_error(log_storage, "No se pudo abrir el bloque físico %d para escritura", nuevo_bloque_fisico_index);
            enviar_respuesta_a_worker("Error al abrir bloque físico", socket_del_worker, ESCRITURA_BLOQUE);
            free(ruta_bloque_logico_especifico);
            free(nuevo_bloque_path_bloque_logico);
            config_destroy(config_meta);
            free(ruta_meta);
            return;
        }

        fseek(archivo_nuevo_bloque_fisico, 0, SEEK_SET);
        fwrite(data_a_escribir, sizeof(char), BLOCK_SIZE, archivo_nuevo_bloque_fisico);
        fflush(archivo_nuevo_bloque_fisico);

        log_info(log_storage, "##<%d> - Bloque Lógico Escrito <%s>:<%s> - Número de Bloque: <%d>",
                 query_id_escritura, nombre_file_escritura, tag_escritura, numero_bloque_logico);
        //AGREGAR NUEVO VALOR HASH A LA CONFIG
        // --- Lectura del contenido ---
        char* contenido_new = malloc(BLOCK_SIZE + 1);
        memset(contenido_new, 0, BLOCK_SIZE + 1);
        fread(contenido_new, sizeof(char), BLOCK_SIZE, archivo_nuevo_bloque_fisico);
        fclose(archivo_nuevo_bloque_fisico);


        // --- Hash ---
        char* hash = crypto_md5(contenido_new, BLOCK_SIZE);
        log_info(log_storage, "HASH : %s", hash);

        // --- Guardar o actualizar el hash ---
        char* key_new_bloque_fisico = malloc(20);
        strcpy(key_new_bloque_fisico, "block");        
        if(nuevo_bloque_fisico_index<1000){
            if(nuevo_bloque_fisico_index<100){
                if(nuevo_bloque_fisico_index<10){
                    strcat(key_new_bloque_fisico, "0");
                }
                strcat(key_new_bloque_fisico, "0");
            }
            strcat(key_new_bloque_fisico, "0");
        }
        char* index_str = string_itoa(nuevo_bloque_fisico_index);
        strcat(key_new_bloque_fisico, index_str);
        free(index_str);
        t_config* hash_config = config_create(path_blocks_hash_index_config_file);
        config_set_value(hash_config, key_new_bloque_fisico, hash);
        config_save(hash_config);
        config_destroy(hash_config);
        free(key_new_bloque_fisico);
        free(contenido_new);
        //enviar_respuesta_a_worker("OK", socket_del_worker, ESCRITURA_BLOQUE);
        free(ruta_bloque_logico_especifico);
        free(nuevo_bloque_path_bloque_logico);
    } else {
        FILE* bloque_fisico_file = fopen(bloque_path, "r+");
        if (bloque_fisico_file == NULL) {
            log_error(log_storage, "No se pudo abrir el bloque físico %s para escritura", bloque_path);
            enviar_respuesta_a_worker("Error al abrir bloque físico", socket_del_worker, ESCRITURA_BLOQUE);
        } else {
            fseek(bloque_fisico_file, 0, SEEK_SET);
            fwrite(data_a_escribir, sizeof(char), BLOCK_SIZE, bloque_fisico_file);
            fflush(bloque_fisico_file);

            log_info(log_storage, "##<%d> - Bloque Lógico Escrito <%s>:<%s> - Número de Bloque: <%d>",
                     query_id_escritura, nombre_file_escritura, tag_escritura, numero_bloque_logico);
            //CAMBIAR VALOR HASH EN LA CONFIG
            // --- Lectura del contenido ---
            char* contenido = malloc(BLOCK_SIZE + 1);
            memset(contenido, 0, BLOCK_SIZE + 1);
            fread(contenido, sizeof(char), BLOCK_SIZE, bloque_fisico_file);
            fclose(bloque_fisico_file);


            // --- Hash ---
            char* hash = crypto_md5(contenido, BLOCK_SIZE);
            log_info(log_storage, "HASH : %s", hash);

            // --- Guardar o actualizar el hash ---
            char* key_bloque_fisico = malloc(20);
            strcpy(key_bloque_fisico, "block");
            if(bloque_fisico<1000){
                if(bloque_fisico<100){
                    if(bloque_fisico<10){
                        strcat(key_bloque_fisico, "0");
                    }
                    strcat(key_bloque_fisico, "0");
                }
                strcat(key_bloque_fisico, "0");
            }
            char* index_str_2 = string_itoa(bloque_fisico);
            strcat(key_bloque_fisico, index_str_2);
            free(index_str_2);
            t_config* hash_config = config_create(path_blocks_hash_index_config_file);
            config_set_value(hash_config, key_bloque_fisico, hash);
            config_save(hash_config);
            config_destroy(hash_config);
            free(contenido);
            free(key_bloque_fisico);

            enviar_respuesta_a_worker("OK", socket_del_worker, ESCRITURA_BLOQUE);
        }
    }
    string_array_destroy(bloques_asignados);
    config_save(config_meta);
    config_destroy(config_meta);
    free(ruta_meta);
}