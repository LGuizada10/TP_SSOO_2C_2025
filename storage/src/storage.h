#ifndef STORAGE_H
#define STORAGE_H
#include "../../utils/src/utils/utils.h"
t_log* log_storage;
t_config* config_storage;

char* PUERTO_ESCUCHA;
char* FRESH_START;
bool is_fresh_start; // Versión booleana de FRESH_START para facilitar la lógica de inicialización.
char* PUNTO_MONTAJE;
int RETARDO_OPERACION;
int RETARDO_ACCESO_BLOQUE;
int LOG_LEVEL;
void se_conecta_un_worker_al_storage(int* socket_del_worker);

// ESTRUCTURAS ADMINISTRATIVAS
enum file_status {
    WORK_IN_PROGRESS,
    COMMITED
};
typedef struct
{
    char* tag_name;
    int size;
<<<<<<< HEAD
    //file_status status;
=======
    file_status status;
>>>>>>> refs/remotes/origin/main
    t_list* physical_blocks;
    pthread_mutex_t mutex_metadata;
} t_tag_metadata;
typedef struct
{
    char* file_name;
    t_dictionary* tags;
    pthread_mutex_t mutex_tags_map;
} t_file;
typedef struct
{
    int socket_fd;
    int worker_id;
} t_worker_connection_info;
int FS_SIZE; // Tamaño total del File System en bytes, cargado de superblock.config.
int BLOCK_SIZE; // Tamaño de cada bloque en bytes, cargado de superblock.config.
t_bitarray* global_bitmap; // Puntero al bitarray que gestiona el bitmap.bin (estado libre/ocupado de bloques físicos).
t_dictionary* global_blocks_hash_index; // Puntero al diccionario que gestiona el blocks_hash_index.config (mapeo de hashes a nombres de bloques físicos).
t_dictionary* global_files_metadata; // Diccionario principal que mapea char* file_name a t_file*.
t_list* connected_workers_list; // Lista de t_worker_connection_info* de todos los Workers conectados.

// RUTAS
char* path_physical_blocks_dir; // Ruta al directorio physical_blocks.
char* path_files_dir; // Ruta al directorio files.
char* path_superblock_config_file; // Ruta al archivo superblock.config.
char* path_bitmap_bin_file; // Ruta al archivo bitmap.bin.
char* path_blocks_hash_index_config_file; // Ruta al archivo blocks_hash_index.config.

// SEMAFOROS
pthread_mutex_t mutex_global_bitmap; // Para proteger el acceso al global_bitmap.
pthread_mutex_t mutex_global_blocks_hash_index; // Para proteger el acceso al global_blocks_hash_index.
pthread_mutex_t mutex_global_files_metadata; // Para proteger el acceso al diccionario global_files_metadata.
pthread_mutex_t mutex_connected_workers_list; // Para proteger la lista de Workers conectados.

#endif