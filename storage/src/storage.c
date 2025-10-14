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
            char* creacion_tag = extraer_string_buffer(buffer_creacion_file);

            usleep(RETARDO_OPERACION * 1000);

            funcion_para_create_file (nombre_file, creacion_tag);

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
            char* file_name = extraer_string_buffer(buffer_truncado);
            char* tag = extraer_string_buffer(buffer_truncado);
            char* size_new = extraer_int_buffer(buffer_truncado);
            char* ruta_file = construir_ruta(path_files_dir, file_name);
            struct stat st;
            if (stat(ruta_file, &st) != 0) {
                log_info(log_storage, " El archivo destino '%s' no existe.", ruta_file);
                enviar_respuesta_a_worker("File / Tag inexistente", socket_del_worker, TRUNCADO_ARCHIVO);
                break;
            }
            char* ruta_tag = construir_ruta(ruta_file, tag);
            if (stat(ruta_tag, &st) != 0) {
                log_info(log_storage, " El directorio FILE / TAG '%s' no existe.", ruta_tag);
                enviar_respuesta_a_worker("File / Tag inexistente", socket_del_worker, TRUNCADO_ARCHIVO);
                break;
            }
            char* ruta_metadata = construir_ruta(ruta_tag, "metadata.config");
            t_config* config_file_tag = config_create(ruta_metadata);
            char* size_old = string_new();
            size_old = config_get_string_value(config_file_tag, "TAMANIO");
            log_info(log_storage, "TRUNCADO DE %s:%s de %s a %s", file_name, tag, size_old, size_new);
            config_set_value(config_file_tag, "TAMANIO", size_new);
            char* ruta_logical_blocks = construir_ruta(ruta_tag, "logical_blocks");
            char* str_cant_bloques_actuales = string_new();
            if(atoi(size_new) > atoi(size_old)){
                int cant_bloques_a_asignar = (atoi(size_new) - atoi(size_old) / BLOCK_SIZE);
                log_info(log_storage, "Se deben asignar %d bloques", cant_bloques_a_asignar);
                int cant_bloques_actuales = atoi(size_old) / BLOCK_SIZE;
                char* block0 = string_new();
                char* nuevo_bloque = string_new();
                char* ruta_nuevo_bloque = string_new();
                for(int i; i=0; i < cant_bloques_a_asignar){
                    cant_bloques_actuales++;
                    str_cant_bloques_actuales = string_itoa(cant_bloques_actuales);
                    int cant_digitos = strlen(str_cant_bloques_actuales);
                    if(cant_digitos == 1){
                        nuevo_bloque = string_from_format("block000%s.dat", str_cant_bloques_actuales);
                        ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                        block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");
                        link(block0, ruta_nuevo_bloque);
                    }else if(cant_digitos == 2){
                        nuevo_bloque = string_from_format("block00%s.dat", str_cant_bloques_actuales);
                        ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                        block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");
                        link(block0, ruta_nuevo_bloque);
                    }else if(cant_digitos == 3){
                        nuevo_bloque = string_from_format("block0%s.dat", str_cant_bloques_actuales);
                        ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                        block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");
                        link(block0, ruta_nuevo_bloque);
                    }else if(cant_digitos == 4){
                        nuevo_bloque = string_from_format("block%s.dat", str_cant_bloques_actuales);
                        ruta_nuevo_bloque = construir_ruta(ruta_logical_blocks, nuevo_bloque);
                        block0 = construir_ruta(path_physical_blocks_dir, "block0000.dat");
                        link(block0, ruta_nuevo_bloque);
                    }
                }
                free(block0);
                free(ruta_nuevo_bloque);
                free(nuevo_bloque);
            }else if(atoi(size_new < atoi(size_old))){
                int cant_bloques_a_desasignar = (atoi(size_old) - atoi(size_new) / BLOCK_SIZE);
                log_info(log_storage, "Se deben desasignar %d bloques", cant_bloques_a_desasignar);
                for(int i=0; i < cant_bloques_a_desasignar; i++){
                    int cant_bloques_actuales = atoi(size_old) / BLOCK_SIZE;
                    char* str_cant_bloques_actuales = string_new();
                    str_cant_bloques_actuales = string_itoa(cant_bloques_actuales);
                    int cant_digitos = strlen(str_cant_bloques_actuales);
                    char* bloque_a_eliminar = string_new();
                    char* ruta_bloque_a_eliminar = string_new();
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
                    char** array_bloques_fisicos = config_get_array_value(config_file_tag, "BLOQUES");
                    char* num_bloque_fisico = string_new();
                    num_bloque_fisico = array_bloques_fisicos[cant_bloques_actuales - 1 - i];
                    int cant_digitos_fis = strlen(num_bloque_fisico);
                    char* bloque_fisico_a_eliminar = string_new();
                    if(cant_digitos_fis == 1){
                        bloque_fisico_a_eliminar = string_from_format("block000%s.dat", num_bloque_fisico);
                    }else if(cant_digitos_fis == 2){
                        bloque_fisico_a_eliminar = string_from_format("block00%s.dat", num_bloque_fisico);
                    }else if(cant_digitos_fis == 3){
                        bloque_fisico_a_eliminar = string_from_format("block0%s.dat", num_bloque_fisico);
                    }else if(cant_digitos_fis == 4){
                        bloque_fisico_a_eliminar = string_from_format("block%s.dat", num_bloque_fisico);
                    }
                    char* ruta_bloque_fisico_a_eliminar = string_new();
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
                    free(num_bloque_fisico);
                    free(bloque_fisico_a_eliminar);
                    string_array_destroy(array_bloques_fisicos);
                    free(bloque_a_eliminar);
                    free(ruta_bloque_a_eliminar);  
                }
                
            }else if(atoi(size_new) == atoi(size_old)){
                log_info(log_storage, "No se realiza ningun cambio en el truncado");
            }
            free(str_cant_bloques_actuales);
            free(ruta_logical_blocks);
            free(size_old);
            free(size_new);
            free(ruta_file);
            free(ruta_tag);
            config_save(config_file_tag);
            config_destroy(config_file_tag);
            enviar_respuesta_a_worker("OK", socket_del_worker, TRUNCADO_ARCHIVO);
            break;
        case TAG_FILE:
            t_buffer* buff_tag = recibir_buffer(*socket_del_worker);
            char* src_file = extraer_string_buffer(buff_tag); // origen
            char* src_tag = extraer_string_buffer(buff_tag); //origen
            char* dest_file = extraer_string_buffer(buff_tag);
            char* dest_tag = extraer_string_buffer(buff_tag);
            
            if(duplicar_tag(src_file,src_tag,dest_file,dest_tag)){
                enviar_respuesta_a_worker("OK",socket_del_worker,TAG_FILE);
            }else{
                enviar_respuesta_a_worker("NO",socket_del_worker,TAG_FILE);
            }
            
            free(src_file);
            free(src_tag);
            free(dest_file);
            free(dest_tag);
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
            log_info(log_storage,"Directorio %s ya existe.\n", path);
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
            // Calcular cantidad de bloques físicos
        int cantidad_bloques = FS_SIZE / BLOCK_SIZE;
        log_info(log_storage, "Cantidad de bloques físicos a crear: %d", cantidad_bloques);

            // Crear los bloques físicos
        char* nombre_bloque = string_new();
        for (int i = 0; i < cantidad_bloques; i++) {

            sprintf(nombre_bloque, "block%04d.dat", i);  // el %04d pone 4 ceros con el i, para la primera iteracion seria 0000, la prox 0001,etc
            char* ruta_bloque = construir_ruta(path_physical_blocks_dir, nombre_bloque);
 
            // Si el bloque no existe, crearlo
            if (access(ruta_bloque, F_OK) == -1) {
                FILE* bloque = fopen(ruta_bloque, "a+");
                if (bloque == NULL) {
                    log_error(log_storage, "No se pudo crear el bloque %s", ruta_bloque);
                    free(ruta_bloque);
                    continue;
                }

                fclose(bloque);
                log_info(log_storage, "Bloque creado: %s", ruta_bloque);
            } else {
                log_info(log_storage, "El bloque %s ya existe, se omite creación.", ruta_bloque);
            }

            free(ruta_bloque);
        }
        free(nombre_bloque);

        log_info(log_storage, "Inicialización de bloques físicos completada correctamente.");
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
    char* ruta_logical_block = construir_ruta(ruta_bloques_file_init, "0000.dat");

    if (access(ruta_logical_block, F_OK) != 0) {
        // Si no existe el enlace simbólico, lo crea
        link(block0, ruta_logical_block);
        log_info(log_storage, "Enlace simbólico creado: %s", ruta_logical_block);
    } else {
        log_info(log_storage, "Enlace simbólico %s ya existe.", ruta_logical_block);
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

        const char* tamanio = config_get_string_value(metadata_config, "TAMANIO");
        const char* estado = config_get_string_value(metadata_config, "ESTADO");
        const char* bloques = config_get_string_value(metadata_config, "BLOQUES");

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
    global_files_metadata = dictionary_create();



    comenzar_archivo_configuracion(argv[1]);
    int fd_storage = iniciar_servidor(PUERTO_ESCUCHA, log_storage, "SERVIDOR STORAGE");
    log_info(log_storage, "SE CREA EL SERVIDOR STORAGE");
    inicializar_el_fs ( );
    funcion_para_create_file ("arch1", "tag_1_0_0"); 
    funcion_para_create_file ("arch2", "tag_2_0_0"); 
    //duplicar_tag(src_file,src_tag,dest_file,dest_tag);
    //creacion_de_hilos_para_escuchar_workers(fd_storage);

    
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


bool duplicar_tag(char* nombre_archivo_origen, char* tag_origen, char* nombre_archivo_destino, char* tag_destino) {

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
    char* bloques = config_get_string_value(metadata, "BLOQUES"); // "[14,4,5,2,1]"
    config_save(metadata);
    config_destroy(metadata);

//-------------------- creamos una lista que contiene los bloques linkeados 
    bloques++; // saltar '['
    char* fin = bloques + strlen(bloques) - 1;
    *fin = '\0';
    
    t_list* lista_bloques = list_create();
    char* token = strtok(bloques, ",");
    while (token != NULL) {
        list_add(lista_bloques, strdup(token)); // guardamos cada número como string
        token = strtok(NULL, ",");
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

        log_info(log_storage, "[INDICE %d] Bloque físico a linkear: %s", i, bloque_fisico);

        // Nombre lógico nuevo (secuencial)
        char bloque_logico_dest[512];
        sprintf(bloque_logico_dest, "%s/%06d.dat", path_logical_destino, i);

        // Crear hard link
        if (link(bloque_fisico, bloque_logico_dest) == -1) {
            log_info(log_storage, "Error al crear hard link de %s --> %s (%s)",
                     bloque_fisico, bloque_logico_dest, strerror(errno));
        } else {
            log_info(log_storage, "Hard link creado: %s --> %s", bloque_logico_dest, bloque_fisico);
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

void prueba_bloque(char* ruta_del_FILE, char* nombre_tag) {
    // --- Construir rutas base ---
    char* ruta_file_arch = buscar_directorio(path_files_dir, ruta_del_FILE, nombre_tag);
    char* ruta_bloques_file_init = construir_ruta(ruta_file_arch, "logical_blocks");

    // --- Crear directorio logical_blocks si no existe ---
    mkdir(ruta_bloques_file_init, 0777);

    // --- Contar bloques existentes ---
    int contador_bloques = 0;
    DIR* dir = opendir(ruta_bloques_file_init);
    if (dir != NULL) {
        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL) {
            if (strncmp(entry->d_name, "block", 5) == 0 && strstr(entry->d_name, ".dat")) {
                contador_bloques++;
            }
        }
        closedir(dir);
    }

    // --- Generar nombre del nuevo bloque lógico ---
    char nuevo_bloque_nombre[64];
    sprintf(nuevo_bloque_nombre, "block%04d.dat", contador_bloques);

    char* ruta_nuevo_bloque = construir_ruta(ruta_bloques_file_init, nuevo_bloque_nombre);
    log_info(log_storage, "Se generará nuevo bloque lógico: %s", ruta_nuevo_bloque);

    // --- Crear bloque físico si no existe (en physical_blocks) ---
    char* bloque_fisico = construir_ruta(path_physical_blocks_dir, nuevo_bloque_nombre);
    FILE* archivo = fopen(bloque_fisico, "r+");
    if (archivo == NULL) {
        archivo = fopen(bloque_fisico, "w+");
        if (archivo == NULL) {
            log_error(log_storage, "No se pudo crear el archivo físico %s", bloque_fisico);
            free(bloque_fisico);
            free(ruta_file_arch);
            free(ruta_bloques_file_init);
            free(ruta_nuevo_bloque);
            return;
        }

        log_info(log_storage, "Archivo físico creado: %s", bloque_fisico);
        char cero = '0';
        for (int i = 0; i < BLOCK_SIZE; i++) {
            fwrite(&cero, sizeof(char), 1, archivo);
        }
        fflush(archivo);
        fseek(archivo, 0, SEEK_SET);
    } else {
        log_info(log_storage, "Archivo físico %s ya existe.", bloque_fisico);
    }

    // --- Leer contenido ---
    char* contenido = malloc(BLOCK_SIZE + 1);
    memset(contenido, 0, BLOCK_SIZE + 1);
    fread(contenido, sizeof(char), BLOCK_SIZE, archivo);
    fclose(archivo);

    log_info(log_storage, "Contenido del bloque antes del hash: %s", contenido);

    // --- Calcular hash ---
    char* hash = crypto_md5(contenido, BLOCK_SIZE);
    log_info(log_storage, "HASH : %s", hash);

    // --- Actualizar índice de hashes ---
    t_config* hash_config = config_create(path_blocks_hash_index_config_file);
    config_set_value(hash_config, nuevo_bloque_nombre, hash);
    config_save(hash_config);
    config_destroy(hash_config);

    // --- Crear hard link en logical_blocks ---
    if (link(bloque_fisico, ruta_nuevo_bloque) == -1) {
        log_error(log_storage, "Error al crear enlace: %s -> %s (%s)",
                  ruta_nuevo_bloque, bloque_fisico, strerror(errno));
    } else {
        log_info(log_storage, "Enlace lógico creado: %s → %s", ruta_nuevo_bloque, bloque_fisico);
    }

    // --- Actualizar metadata del FILE ---
    char* ruta_meta = construir_ruta(ruta_file_arch, "metadata.config");
    t_config* metadata_config = config_create(ruta_meta);

    char* tamanio_del_metadata = string_itoa(BLOCK_SIZE);
    char* bloques_actuales = config_get_string_value(metadata_config, "BLOQUES");

    // Crear nuevo string de bloques con el nuevo índice agregado
    char* nuevo_bloques = string_new();
    if (bloques_actuales != NULL) {
        nuevo_bloques = string_duplicate(bloques_actuales);
        nuevo_bloques[strlen(nuevo_bloques) - 1] = '\0'; // eliminar ']'
        string_append_with_format(&nuevo_bloques, ",%d]", contador_bloques);
    } else {
        nuevo_bloques = string_from_format("[%d]", contador_bloques);
    }

    config_set_value(metadata_config, "TAMANIO", tamanio_del_metadata);
    config_set_value(metadata_config, "ESTADO", "COMMITED");
    config_set_value(metadata_config, "BLOQUES", nuevo_bloques);
    config_save(metadata_config);
    config_destroy(metadata_config);

    // --- Liberar memoria ---
    free(tamanio_del_metadata);
    free(contenido);
    free(hash);
    free(bloque_fisico);
    free(ruta_file_arch);
    free(ruta_bloques_file_init);
    free(ruta_nuevo_bloque);
    free(ruta_meta);
    free(nuevo_bloques);

    log_info(log_storage, "Bloque %s agregado correctamente al tag '%s'.", nuevo_bloque_nombre, nombre_tag);
}