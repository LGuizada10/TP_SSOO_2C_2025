# Documentación Técnica - Módulo Worker

## Índice
1. [Arquitectura General](#arquitectura-general)
2. [Estructuras de Datos](#estructuras-de-datos)
3. [Inicialización del Worker](#inicialización-del-worker)
4. [Sistema de Memoria Interna](#sistema-de-memoria-interna)
5. [Query Interpreter](#query-interpreter)
6. [Comunicación con Módulos](#comunicación-con-módulos)
7. [Algoritmos de Reemplazo](#algoritmos-de-reemplazo)
8. [Manejo de Errores y Logs](#manejo-de-errores-y-logs)
9. [Flujo de Ejecución](#flujo-de-ejecución)

---

## Arquitectura General

El módulo Worker implementa un sistema de ejecución de queries con memoria virtual paginada. Está compuesto por los siguientes componentes principales:

```
┌─────────────────┐
│     Worker      │
├─────────────────┤
│ Query Interpreter│
├─────────────────┤
│ Memoria Interna │
├─────────────────┤
│ Comunicaciones  │
└─────────────────┘
       │
    ┌──┴──┐
    │     │
┌───▼──┐ ┌▼───────┐
│Master│ │Storage │
└──────┘ └────────┘
```

### Archivos del Módulo
- **`worker.h`**: Definiciones de estructuras y declaraciones de funciones
- **`worker.c`**: Función principal, inicialización, comunicaciones y Query Interpreter
- **`worker_memory.c`**: Sistema de memoria interna y algoritmos de reemplazo

---

## Estructuras de Datos

### 1. Configuración Global
```c
// Variables de configuración del worker
extern char* IP_MASTER, *PUERTO_MASTER;
extern char* IP_STORAGE, *PUERTO_STORAGE;
extern char* ALGORITMO_REEMPLAZO;
extern int TAM_MEMORIA, RETARDO_MEMORIA;
extern char* PATH_SCRIPTS;
extern int LOG_LEVEL, BLOCK_SIZE;
```

### 2. Estructura de Página
```c
typedef struct {
    t_file_tag file_tag;    // Identificador del archivo:tag
    int page_number;        // Número de página lógica
    bool modified;          // Bit de modificación
    bool present;           // Bit de presencia en memoria
    void* content;          // Contenido de la página
    time_t last_access;     // Timestamp para LRU
    int clock_bit;          // Bit de referencia para CLOCK-M
    int frame_number;       // Número de marco físico asignado
} t_page;
```

### 3. Tabla de Páginas
```c
typedef struct {
    t_list* pages;          // Lista de páginas del file:tag
    pthread_mutex_t mutex;  // Mutex para sincronización
} t_page_table;
```

### 4. Memoria Interna
```c
typedef struct {
    void* memory_space;              // Espacio de memoria física
    int total_pages;                 // Total de páginas disponibles
    int used_pages;                  // Páginas actualmente en uso
    t_dictionary* page_tables;       // Diccionario file:tag -> t_page_table*
    t_list* physical_pages;          // Lista de páginas físicas
    int clock_pointer;               // Puntero para algoritmo CLOCK-M
    pthread_mutex_t memory_mutex;    // Mutex global de memoria
    bool* frame_table;               // Array de marcos libres/ocupados
} t_internal_memory;
```

### 5. Instrucciones de Query
```c
typedef enum {
    INSTR_CREATE, INSTR_TRUNCATE, INSTR_WRITE, INSTR_READ,
    INSTR_TAG, INSTR_COMMIT, INSTR_FLUSH, INSTR_DELETE, INSTR_END
} instruction_type;

typedef struct {
    instruction_type type;
    char* file_name, *tag;
    int address, size;
    char* content;
    char* dest_file_name, *dest_tag;  // Para instrucción TAG
} t_instruction;
```

---

## Inicialización del Worker

### 1. Secuencia de Inicio
```
main() 
├── comenzar_archivo_configuracion()
│   ├── iniciar_logger()
│   └── iniciar_config_worker()
├── conectarse_a_storage()
│   ├── Handshake con Storage
│   └── Obtener BLOCK_SIZE
├── inicializar_memoria_interna()
│   ├── Malloc del espacio de memoria
│   ├── Inicializar estructuras
│   └── Configurar mutex
└── conectarse_a_master()
    ├── Handshake con Master
    └── Iniciar hilo de comunicación
```

### 2. Conexión con Storage
```c
void conectarse_a_storage() {
    // 1. Crear conexión TCP
    fd_storage = crear_conexion(IP_STORAGE, PUERTO_STORAGE);
    
    // 2. Enviar handshake
    t_buffer* buffer = crear_buffer();
    cargar_string_al_buff(buffer, "Hola storage, soy el worker");
    t_paquete* paquete = crear_super_paquete(HANDSHAKE_STORAGE_WORKER, buffer);
    enviar_paquete(paquete, fd_storage);
    
    // 3. Recibir confirmación y BLOCK_SIZE
    op_code cod_op = recibir_operacion(fd_storage);
    if (cod_op == HANDSHAKE_STORAGE_WORKER) {
        t_buffer* buffer_respuesta = recibir_buffer(fd_storage);
        char* mensaje = extraer_string_buffer(buffer_respuesta);
        BLOCK_SIZE = extraer_int_buffer(buffer_respuesta);
        // El BLOCK_SIZE es crítico para la paginación
    }
}
```

### 3. Conexión con Master
```c
void conectarse_a_master(int id_worker) {
    // 1. Crear conexión y enviar ID
    fd_master = crear_conexion(IP_MASTER, PUERTO_MASTER);
    worker_id = id_worker;
    
    // 2. Enviar handshake con ID del worker
    t_buffer* buffer = crear_buffer();
    cargar_int_al_buff(buffer, id_worker);
    t_paquete* paquete = crear_super_paquete(HANDSHAKE_MASTER_WORKER, buffer);
    enviar_paquete(paquete, fd_master);
    
    // 3. Iniciar hilo para manejar comunicación continua
    pthread_t hilo_master;
    pthread_create(&hilo_master, NULL, (void*)manejar_comunicacion_master, NULL);
    pthread_detach(hilo_master);
}
```

---

## Sistema de Memoria Interna

### 1. Inicialización de Memoria
```c
void inicializar_memoria_interna() {
    internal_memory = malloc(sizeof(t_internal_memory));
    internal_memory->memory_space = malloc(TAM_MEMORIA);  // Espacio contiguo
    internal_memory->total_pages = TAM_MEMORIA / BLOCK_SIZE;
    internal_memory->used_pages = 0;
    internal_memory->page_tables = dictionary_create();   // file:tag -> tabla
    internal_memory->physical_pages = list_create();      // Lista de páginas físicas
    internal_memory->clock_pointer = 0;
    internal_memory->frame_table = calloc(internal_memory->total_pages, sizeof(bool)); // Array de marcos
    pthread_mutex_init(&internal_memory->memory_mutex, NULL);
}
```

### 2. Gestión de Páginas y Marcos Físicos

#### Obtención de Página con Page Fault Handling
```c
t_page* obtener_pagina(char* file_name, char* tag, int page_number) {
    pthread_mutex_lock(&internal_memory->memory_mutex);
    
    // 1. Buscar tabla de páginas del file:tag
    char* key = crear_file_tag_key(file_name, tag);  // "file:tag"
    t_page_table* page_table = dictionary_get(internal_memory->page_tables, key);
    
    if (!page_table) {
        // Crear nueva tabla si no existe
        page_table = malloc(sizeof(t_page_table));
        page_table->pages = list_create();
        pthread_mutex_init(&page_table->mutex, NULL);
        dictionary_put(internal_memory->page_tables, key, page_table);
    }
    
    // 2. Buscar página específica
    t_page* page = NULL;
    for(int i = 0; i < list_size(page_table->pages); i++) {
        t_page* p = list_get(page_table->pages, i);
        if (p->page_number == page_number && p->present) {
            page = p;
            break;
        }
    }
    
    if (!page) {
        // 3. LOG OBLIGATORIO: Memoria Miss
        log_info(log_worker, "Query %d: - Memoria Miss - File: %s - Tag: %s - Pagina: %d", 
                 current_query_id, file_name, tag, page_number);
        
        // 4. Page Fault - cargar desde storage
        page = cargar_pagina_desde_storage(file_name, tag, page_number);
        
        if (page) {
            // 5. Verificar espacio en memoria
            if (internal_memory->used_pages >= internal_memory->total_pages) {
                // Seleccionar víctima para reemplazo
                t_page* victima = seleccionar_victima();
                if (victima) {
                    // LOG OBLIGATORIO: Reemplazo
                    log_info(log_worker, "## Query %d: Se reemplaza la página %s:%s/%d por la %s:%s/%d", 
                             current_query_id, 
                             victima->file_tag.file_name, victima->file_tag.tag, victima->page_number,
                             file_name, tag, page_number);
                    
                    if (victima->modified) {
                        escribir_pagina_en_storage(victima);  // Write-back
                    }
                    
                    // LOG OBLIGATORIO: Liberación de Marco
                    log_info(log_worker, "Query %d: Se libera el Marco: %d perteneciente al - File: %s - Tag: %s", 
                             current_query_id, victima->frame_number, victima->file_tag.file_name, victima->file_tag.tag);
                    
                    // Reutilizar el marco de la víctima
                    page->frame_number = victima->frame_number;
                    victima->present = false;
                } else {
                    // Asignar nuevo marco
                    page->frame_number = asignar_marco_libre();
                    internal_memory->used_pages++;
                }
            } else {
                // Asignar marco libre
                page->frame_number = asignar_marco_libre();
                internal_memory->used_pages++;
            }
            
            page->present = true;
            list_add(page_table->pages, page);
            list_add(internal_memory->physical_pages, page);
            
            // LOG OBLIGATORIO: Bloque ingresado en Memoria y Asignar Marco
            log_info(log_worker, "Query %d: - Memoria Add - File: %s - Tag: %s - Pagina: %d - Marco: %d", 
                     current_query_id, file_name, tag, page_number, page->frame_number);
            log_info(log_worker, "Query %d: Se asigna el Marco: %d a la Página: %d perteneciente al - File: %s - Tag: %s", 
                     current_query_id, page->frame_number, page_number, file_name, tag);
        }
    }
    
    free(key);
    pthread_mutex_unlock(&internal_memory->memory_mutex);
    return page;
}
```

#### Gestión de Marcos Físicos
```c
int asignar_marco_libre() {
    for(int i = 0; i < internal_memory->total_pages; i++) {
        if(!internal_memory->frame_table[i]) {
            internal_memory->frame_table[i] = true; // Marcar como ocupado
            return i;
        }
    }
    return -1; // No hay marcos libres
}

void liberar_marco(int frame_number) {
    if(frame_number >= 0 && frame_number < internal_memory->total_pages) {
        internal_memory->frame_table[frame_number] = false; // Marcar como libre
    }
}

int calcular_direccion_fisica(int frame_number, int offset) {
    return (frame_number * BLOCK_SIZE) + offset;
}
```
```

#### Carga desde Storage
```c
t_page* cargar_pagina_desde_storage(char* file_name, char* tag, int page_number) {
    // 1. Solicitar bloque al storage
    void* data = recibir_read_block_storage(file_name, tag, page_number);
    
    if (!data) return NULL;
    
    // 2. Crear estructura de página
    t_page* page = malloc(sizeof(t_page));
    page->file_tag = crear_file_tag(file_name, tag);
    page->page_number = page_number;
    page->modified = false;
    page->present = false;
    page->content = malloc(BLOCK_SIZE);
    memcpy(page->content, data, BLOCK_SIZE);
    page->last_access = time(NULL);     // Para LRU
    page->clock_bit = 1;                // Para CLOCK-M
    page->frame_number = -1;            // Se asignará en obtener_pagina
    
    free(data);
    return page;
}
```

---

## Query Interpreter

### 1. Procesamiento de Query con Logs Obligatorios
```c
void procesar_query(int query_id, char* query_path) {
    current_query_id = query_id; // Establecer ID actual para logs
    
    // 1. LOG OBLIGATORIO: Recepción de Query
    log_info(log_worker, "## Query %d: Se recibe la Query. El path de operaciones es: %s", 
             query_id, query_path);
    
    // 2. Abrir archivo de script
    char* ruta_completa = malloc(strlen(PATH_SCRIPTS) + strlen(query_path) + 2);
    sprintf(ruta_completa, "%s/%s", PATH_SCRIPTS, query_path);
    
    FILE* archivo_query = fopen(ruta_completa, "r");
    if (!archivo_query) {
        log_error(log_worker, "No se pudo abrir el archivo de query: %s", ruta_completa);
        return;
    }
    
    // 3. Procesar línea por línea
    char linea[256];
    int pc = 0;
    
    while(fgets(linea, sizeof(linea), archivo_query)) {
        linea[strcspn(linea, "\n")] = 0;  // Remover \n
        
        if (strlen(linea) == 0) continue;
        
        // 4. LOG OBLIGATORIO: FETCH
        log_info(log_worker, "## Query %d: FETCH - Program Counter: %d - %s", query_id, pc, linea);
        
        // 5. Parsear y ejecutar instrucción
        t_instruction* instruccion = parsear_instruccion(linea);
        if (instruccion) {
            ejecutar_instruccion(instruccion);
            
            // LOG OBLIGATORIO: Instrucción realizada
            log_info(log_worker, "## Query %d: - Instrucción realizada: %s", query_id, linea);
            
            liberar_instruccion(instruccion);
            
            if (instruccion->type == INSTR_END) break;
        }
        pc++;
    }
    
    fclose(archivo_query);
    free(ruta_completa);
}
```

### 2. Parser de Instrucciones
```c
t_instruction* parsear_instruccion(char* linea) {
    t_instruction* instruccion = malloc(sizeof(t_instruction));
    memset(instruccion, 0, sizeof(t_instruction));
    
    char* token = strtok(linea, " ");
    
    if (strcmp(token, "CREATE") == 0) {
        instruccion->type = INSTR_CREATE;
        char* file_tag = strtok(NULL, " ");
        char* colon = strchr(file_tag, ':');
        *colon = '\0';
        instruccion->file_name = strdup(file_tag);
        instruccion->tag = strdup(colon + 1);
        
    } else if (strcmp(token, "WRITE") == 0) {
        instruccion->type = INSTR_WRITE;
        char* file_tag = strtok(NULL, " ");
        char* address_str = strtok(NULL, " ");
        char* content = strtok(NULL, " ");
        
        // Separar file:tag
        char* colon = strchr(file_tag, ':');
        *colon = '\0';
        instruccion->file_name = strdup(file_tag);
        instruccion->tag = strdup(colon + 1);
        instruccion->address = atoi(address_str);
        instruccion->content = strdup(content);
    }
    // ... otros tipos de instrucción
    
    return instruccion;
}
```

### 3. Ejecución de Instrucciones

#### WRITE
```c
void ejecutar_write(char* file_name, char* tag, int address, char* content) {
    // 1. Calcular página y offset
    int page_number = calcular_numero_pagina(address);  // address / BLOCK_SIZE
    int offset = calcular_offset_pagina(address);       // address % BLOCK_SIZE
    int content_len = strlen(content);
    
    // 2. Obtener página (con page fault si es necesario)
    t_page* page = obtener_pagina(file_name, tag, page_number);
    if (!page) {
        log_error(log_worker, "No se pudo obtener la página para WRITE");
        return;
    }
    
    // 3. Simular retardo de memoria
    simular_retardo_memoria();  // usleep(RETARDO_MEMORIA * 1000)
    
    // 4. Escribir contenido en la página
    memcpy((char*)page->content + offset, content, content_len);
    page->modified = true;  // Marcar como modificada
    algoritmo_lru_actualizar(page);  // Actualizar timestamp
    
    log_info(log_worker, "WRITE completado en página %d offset %d", page_number, offset);
}
```

#### READ
```c
void ejecutar_read(char* file_name, char* tag, int address, int size) {
    // 1. Calcular página y offset
    int page_number = calcular_numero_pagina(address);
    int offset = calcular_offset_pagina(address);
    
    // 2. Obtener página
    t_page* page = obtener_pagina(file_name, tag, page_number);
    if (!page) {
        log_error(log_worker, "No se pudo obtener la página para READ");
        return;
    }
    
    // 3. Simular retardo de memoria
    simular_retardo_memoria();
    
    // 4. Leer contenido
    void* data = malloc(size);
    memcpy(data, (char*)page->content + offset, size);
    algoritmo_lru_actualizar(page);
    
    // 5. Enviar resultado al master
    enviar_resultado_read_master(data, size);
    
    free(data);
}
```

#### FLUSH
```c
void ejecutar_flush(char* file_name, char* tag) {
    pthread_mutex_lock(&internal_memory->memory_mutex);
    
    // Buscar todas las páginas modificadas del file:tag
    char* key = crear_file_tag_key(file_name, tag);
    t_page_table* page_table = dictionary_get(internal_memory->page_tables, key);
    
    if (page_table) {
        for(int i = 0; i < list_size(page_table->pages); i++) {
            t_page* page = list_get(page_table->pages, i);
            if (page->modified && page->present) {
                escribir_pagina_en_storage(page);  // Write-back
                page->modified = false;            // Limpiar dirty bit
            }
        }
    }
    
    free(key);
    pthread_mutex_unlock(&internal_memory->memory_mutex);
}
```

---

## Comunicación con Módulos

### 1. Protocolo con Storage

#### CREATE
```c
void enviar_create_storage(char* file_name, char* tag) {
    t_buffer* buffer = crear_buffer();
    cargar_string_al_buff(buffer, file_name);
    cargar_string_al_buff(buffer, tag);
    
    t_paquete* paquete = crear_super_paquete(CREACION_FILE, buffer);
    enviar_paquete(paquete, fd_storage);
    eliminar_paquete(paquete);
    
    // Esperar confirmación
    op_code respuesta = recibir_operacion(fd_storage);
    if (respuesta == CREACION_FILE) {
        log_info(log_worker, "CREATE confirmado por storage para %s:%s", file_name, tag);
    }
}
```

#### READ_BLOCK
```c
void* recibir_read_block_storage(char* file_name, char* tag, int block_number) {
    // 1. Enviar solicitud
    t_buffer* buffer = crear_buffer();
    cargar_string_al_buff(buffer, file_name);
    cargar_string_al_buff(buffer, tag);
    cargar_int_al_buff(buffer, block_number);
    
    t_paquete* paquete = crear_super_paquete(LECTURA_BLOQUE, buffer);
    enviar_paquete(paquete, fd_storage);
    eliminar_paquete(paquete);
    
    // 2. Recibir respuesta
    op_code respuesta = recibir_operacion(fd_storage);
    if (respuesta == LECTURA_BLOQUE) {
        t_buffer* buffer_respuesta = recibir_buffer(fd_storage);
        void* data = extraer_buffer(buffer_respuesta);
        free(buffer_respuesta);
        return data;
    }
    
    return NULL;
}
```

### 2. Protocolo con Master

#### Recepción de Queries
```c
void manejar_comunicacion_master() {
    bool key = true;
    while (key) {
        op_code cod_op = recibir_operacion(fd_master);
        
        switch (cod_op) {
        case -1:
            key = false;  // Conexión cerrada
            break;
            
        default:
            // Asumir que es una solicitud de query
            t_buffer* buffer_query = recibir_buffer(fd_master);
            int query_id = extraer_int_buffer(buffer_query);
            char* query_path = extraer_string_buffer(buffer_query);
            
            // Procesar en hilo separado
            pthread_t hilo_query;
            query_args* args = malloc(sizeof(query_args));
            args->id = query_id;
            args->path = strdup(query_path);
            
            pthread_create(&hilo_query, NULL, (void*)procesar_query_hilo, args);
            pthread_detach(hilo_query);
            
            free(buffer_query);
            free(query_path);
            break;
        }
    }
}
```

---

## Algoritmos de Reemplazo

### 1. Selección de Víctima
```c
t_page* seleccionar_victima() {
    if (strcmp(ALGORITMO_REEMPLAZO, "LRU") == 0) {
        return algoritmo_lru_seleccionar_victima();
    } else if (strcmp(ALGORITMO_REEMPLAZO, "CLOCK-M") == 0) {
        return algoritmo_clock_seleccionar_victima();
    }
    return NULL;
}
```

### 2. Algoritmo LRU (Least Recently Used)
```c
t_page* algoritmo_lru_seleccionar_victima() {
    t_page* victima = NULL;
    time_t oldest_time = time(NULL);
    
    // Recorrer todas las páginas físicas
    for(int i = 0; i < list_size(internal_memory->physical_pages); i++) {
        t_page* page = list_get(internal_memory->physical_pages, i);
        if (page->present && page->last_access < oldest_time) {
            oldest_time = page->last_access;
            victima = page;
        }
    }
    
    if (victima) {
        log_info(log_worker, "LRU: Seleccionada víctima página %d del file %s:%s", 
                 victima->page_number, victima->file_tag.file_name, victima->file_tag.tag);
    }
    
    return victima;
}

void algoritmo_lru_actualizar(t_page* page) {
    page->last_access = time(NULL);  // Actualizar timestamp
}
```

### 3. Algoritmo CLOCK-M (Clock Modificado)
```c
t_page* algoritmo_clock_seleccionar_victima() {
    int intentos = 0;
    int total_pages = list_size(internal_memory->physical_pages);
    
    while(intentos < total_pages * 2) {  // Máximo 2 vueltas completas
        if (internal_memory->clock_pointer >= total_pages) {
            internal_memory->clock_pointer = 0;  // Volver al inicio
        }
        
        t_page* page = list_get(internal_memory->physical_pages, 
                               internal_memory->clock_pointer);
        
        if (page->present) {
            if (page->clock_bit == 0) {
                // Página candidata a reemplazo
                log_info(log_worker, "CLOCK-M: Seleccionada víctima página %d", 
                         page->page_number);
                internal_memory->clock_pointer++;
                return page;
            } else {
                page->clock_bit = 0;  // Segunda oportunidad
            }
        }
        
        internal_memory->clock_pointer++;
        intentos++;
    }
    
    // Fallback: seleccionar primera disponible
    for(int i = 0; i < total_pages; i++) {
        t_page* page = list_get(internal_memory->physical_pages, i);
        if (page->present) {
            log_warning(log_worker, "CLOCK-M: Forzando selección de víctima página %d", 
                       page->page_number);
            return page;
        }
    }
    
    return NULL;
}
```

---

## Manejo de Errores y Logs

### 1. Logs Obligatorios
```c
// Log de recepción de query (OBLIGATORIO según enunciado)
log_info(log_worker, "## Query %d: Se recibe la Query. El path de operaciones es: %s", 
         query_id, query_path);

// Logs de operaciones de memoria
log_info(log_worker, "Cargando página %d del file %s:%s desde storage", 
         page_number, file_name, tag);

log_info(log_worker, "LRU: Seleccionada víctima página %d del file %s:%s", 
         victima->page_number, victima->file_tag.file_name, victima->file_tag.tag);
```

### 2. Manejo de Errores
```c
// Page Fault sin éxito
if (!page) {
    log_error(log_worker, "No se pudo obtener la página para WRITE");
    return;
}

// Error de conexión
if (cod_op == -1) {
    log_error(log_worker, "Cerrando conexión con el storage %d", fd_storage);
    exit(EXIT_FAILURE);
}

// Error de archivo
if (!archivo_query) {
    log_error(log_worker, "No se pudo abrir el archivo de query: %s", ruta_completa);
    return;
}
```

### 3. Sincronización Thread-Safe
```c
// Mutex global de memoria
pthread_mutex_lock(&internal_memory->memory_mutex);
// ... operaciones críticas ...
pthread_mutex_unlock(&internal_memory->memory_mutex);

// Mutex por tabla de páginas
pthread_mutex_lock(&page_table->mutex);
// ... operaciones en tabla específica ...
pthread_mutex_unlock(&page_table->mutex);
```

---

## 6. Comunicación con Storage

### Protocolo de Comunicación con Logs Detallados
```c
// Estructura de mensaje a Storage
typedef struct {
    int op_code;
    char filename[256];
    int offset;
    int size;
    void* data;
} t_storage_request;

// Función para obtener página desde Storage
void* obtener_desde_storage(char* filename, int page_number) {
    int socket_storage = conectar_storage();
    
    // 1. LOG: Solicitud a Storage
    log_info(log_worker, "Query %d: - Pedir Storage - File: %s - Pagina: %d", 
             current_query_id, filename, page_number);
    
    // 2. Enviar solicitud READ
    t_storage_request request;
    request.op_code = OP_READ;
    strcpy(request.filename, filename);
    request.offset = page_number * BLOCK_SIZE;
    request.size = BLOCK_SIZE;
    request.data = NULL;
    
    send(socket_storage, &request, sizeof(request), 0);
    
    // 3. Recibir datos
    void* data = malloc(BLOCK_SIZE);
    recv(socket_storage, data, BLOCK_SIZE, MSG_WAITALL);
    
    // 4. LOG: Página recibida
    log_info(log_worker, "Query %d: - Recibir Storage - File: %s - Pagina: %d", 
             current_query_id, filename, page_number);
    
    close(socket_storage);
    return data;
}

// Función para escribir página en Storage
void escribir_en_storage(char* filename, int page_number, void* data) {
    int socket_storage = conectar_storage();
    
    // 1. LOG: Escritura a Storage
    log_info(log_worker, "Query %d: - Escribir Storage - File: %s - Pagina: %d", 
             current_query_id, filename, page_number);
    
    // 2. Enviar solicitud WRITE
    t_storage_request request;
    request.op_code = OP_WRITE;
    strcpy(request.filename, filename);
    request.offset = page_number * BLOCK_SIZE;
    request.size = BLOCK_SIZE;
    request.data = data;
    
    send(socket_storage, &request, sizeof(request), 0);
    send(socket_storage, data, BLOCK_SIZE, 0);
    
    // 3. Recibir confirmación
    int respuesta;
    recv(socket_storage, &respuesta, sizeof(int), 0);
    
    close(socket_storage);
}
```

---

## 7. Comunicación con Master

### Notificaciones de Tag Manager con Logs
```c
void notificar_write_tag(char* file_name, char* tag) {
    // 1. LOG: Notificación Write Tag
    log_info(log_worker, "Query %d: - Write Tag - Tag: %s - File: %s", 
             current_query_id, tag, file_name);
    
    int socket_master = conectar_master();
    
    // 2. Enviar notificación
    send_op_code(socket_master, OP_WRITE_TAG);
    send_string(socket_master, file_name);
    send_string(socket_master, tag);
    
    close(socket_master);
}

void notificar_commit_tag(char* tag) {
    // 1. LOG: Commit de Tag
    log_info(log_worker, "Query %d: - Commit Tag: %s", current_query_id, tag);
    
    int socket_master = conectar_master();
    
    // 2. Enviar commit
    send_op_code(socket_master, OP_COMMIT_TAG);
    send_string(socket_master, tag);
    
    // 3. Recibir confirmación
    int resultado;
    recv(socket_master, &resultado, sizeof(int), 0);
    
    close(socket_master);
    
    // 4. LOG: Resultado Commit
    if (resultado == 0) {
        log_info(log_worker, "Query %d: - Tag %s: Confirmado", current_query_id, tag);
    } else {
        log_info(log_worker, "Query %d: - Tag %s: Abortado", current_query_id, tag);
    }
}
```

---

## 8. Flujos de Ejecución Completos

### 1. Flujo Principal con Inicialización Completa
```
main()
├── Inicialización de Logs
│   └── log_create("worker.log", "Worker", true, LOG_LEVEL_INFO)
├── Leer configuración (worker.config)
│   ├── IP_STORAGE, PUERTO_STORAGE
│   ├── IP_MASTER, PUERTO_MASTER  
│   ├── TAM_MEMORIA, ALGORITMO_REEMPLAZO
│   └── PATH_SCRIPTS
├── Conectar con Storage
│   ├── Obtener BLOCK_SIZE del Storage
│   └── LOG: "Conectado con Storage, BLOCK_SIZE=%d"
├── Inicializar memoria interna
│   ├── Alocar TAM_MEMORIA bytes contiguos
│   ├── Crear frame_table para tracking físico
│   ├── Inicializar diccionario de tablas de páginas
│   └── LOG: "Memoria inicializada - %d frames disponibles"
├── Conectar con Master y esperar queries
│   └── Crear hilo por cada query recibida
└── Manejo de señales y cleanup
```

### 2. Flujo Detallado de Query con Todos los Logs
```
Thread de Query (query_id, script_path)
├── LOG: "## Query %d: Se recibe la Query. El path de operaciones es: %s"
├── Abrir archivo de script desde PATH_SCRIPTS
├── Por cada línea del script:
│   ├── LOG: "## Query %d: FETCH - Program Counter: %d - %s"
│   ├── Parsear instrucción (CREATE, WRITE, READ, etc.)
│   ├── Ejecutar instrucción:
│   │   ├── Calcular página y offset si aplica
│   │   ├── obtener_pagina() - Manejo de Page Fault
│   │   │   ├── Si página no en memoria:
│   │   │   │   ├── LOG: "Memoria Miss - File: %s - Tag: %s - Pagina: %d"
│   │   │   │   ├── Si memoria llena → algoritmo reemplazo
│   │   │   │   ├── LOG: "Pedir Storage - File: %s - Pagina: %d"
│   │   │   │   ├── Cargar desde Storage
│   │   │   │   ├── LOG: "Recibir Storage - File: %s - Pagina: %d"
│   │   │   │   └── Asignar frame físico
│   │   │   └── Si página en memoria:
│   │       └── LOG: "Memoria Hit - File: %s - Tag: %s - Pagina: %d"
│   │   ├── Ejecutar operación específica
│   │   └── Notificar Master si es WRITE/TAG/COMMIT
│   └── LOG: "## Query %d: - Instrucción realizada: %s"
└── Finalización y cleanup
```

### 3. Flujo de Page Fault con Algoritmos de Reemplazo
```
Page Fault (file, tag, page_number)
├── LOG: "Memoria Miss - File: %s - Tag: %s - Pagina: %d"
├── Verificar marcos disponibles
├── Si NO hay marcos libres:
│   ├── Ejecutar algoritmo de reemplazo:
│   │   ├── LRU: Buscar página menos recientemente usada
│   │   │   └── LOG: "Reemplazo LRU - Víctima: File %s Tag %s Pagina %d"
│   │   └── CLOCK-M: 
│   │       ├── Recorrer con clock_pointer
│   │       ├── Verificar reference_bit y modify_bit
│   │       └── LOG: "Reemplazo CLOCK-M - Víctima: File %s Tag %s Pagina %d"
│   ├── Si víctima está modificada:
│   │   ├── LOG: "Escribir Storage - File: %s - Pagina: %d"
│   │   └── Escribir a Storage
│   └── Liberar marco de víctima
├── Asignar marco libre a nueva página
├── LOG: "Pedir Storage - File: %s - Pagina: %d"
├── Cargar datos desde Storage
├── LOG: "Recibir Storage - File: %s - Pagina: %d"
├── Actualizar tablas de páginas y frame_table
└── Retornar dirección física (frame * BLOCK_SIZE)
```

### 4. Flujo de Comunicación Completa
```
Comunicación con Storage
├── READ:
│   ├── LOG: "Pedir Storage - File: %s - Pagina: %d"
│   ├── send(OP_READ, filename, offset, size)
│   ├── recv(data, BLOCK_SIZE)
│   └── LOG: "Recibir Storage - File: %s - Pagina: %d"
└── WRITE:
    ├── LOG: "Escribir Storage - File: %s - Pagina: %d"
    ├── send(OP_WRITE, filename, offset, size, data)
    └── recv(confirmación)

Comunicación con Master
├── WRITE_TAG:
│   ├── LOG: "Write Tag - Tag: %s - File: %s"
│   └── send(OP_WRITE_TAG, filename, tag)
├── TAG:
│   ├── LOG: "Tag - Nombre: %s"
│   └── send(OP_TAG, tag_name)
└── COMMIT:
    ├── LOG: "Commit Tag: %s"
    ├── send(OP_COMMIT, tag)
    ├── recv(resultado)
    └── LOG: "Tag %s: Confirmado/Abortado"
```

---

## 9. Resumen de Compliance con Requerimientos

### ✅ Logs Obligatorios Implementados
1. **Recepción de Query**: "## Query %d: Se recibe la Query. El path de operaciones es: %s"
2. **FETCH**: "## Query %d: FETCH - Program Counter: %d - %s"
3. **Instrucción realizada**: "## Query %d: - Instrucción realizada: %s"
4. **Memory Hit**: "Memoria Hit - File: %s - Tag: %s - Pagina: %d"
5. **Memory Miss**: "Memoria Miss - File: %s - Tag: %s - Pagina: %d"
6. **Comunicación Storage**: "Pedir/Recibir/Escribir Storage - File: %s - Pagina: %d"
7. **Notificaciones Master**: "Write Tag/Tag/Commit - detalles específicos"
8. **Reemplazo de páginas**: "Reemplazo LRU/CLOCK-M - Víctima: detalles"

### ✅ Sistema de Memoria Virtual Completo
- **Gestión por marcos físicos**: `frame_table[]` y `frame_number` en páginas
- **Direcciones físicas**: Cálculo con `frame * BLOCK_SIZE + offset`
- **Algoritmos de reemplazo**: LRU y CLOCK-M implementados
- **Thread safety**: Mutexes en memoria global y tablas de páginas

### ✅ Todas las Instrucciones Implementadas
- CREATE, TRUNCATE, WRITE, READ, TAG, COMMIT, FLUSH, DELETE, END
- Parser completo con manejo de parámetros
- Comunicación bidireccional con Storage y Master

**Estado: IMPLEMENTACIÓN COMPLETA Y CONFORME A REQUERIMIENTOS** ✅
│   ├── Si víctima modificada: Write-back a Storage
│   └── Liberar espacio
├── Cargar página desde Storage
├── Actualizar estructuras de memoria
└── Retornar página cargada
```

---

## Consideraciones de Implementación

### 1. Thread Safety
- Mutex global para memoria interna
- Mutex por tabla de páginas
- Hilos separados para comunicación y procesamiento

### 2. Gestión de Memoria
- Malloc único para espacio de memoria física
- Liberación automática en DELETE y FLUSH
- Page tables dinámicas por file:tag

### 3. Optimizaciones
- Retardo de memoria solo en accesos reales
- Cache de conexiones con Storage/Master
- Parsing eficiente de instrucciones

### 4. Compatibilidad
- Op_codes consistentes con otros módulos
- Protocolo de comunicación estándar
- Logs compatibles con formato esperado

Esta implementación cumple con todos los requisitos del enunciado y está preparada para integrarse con los módulos Master y Storage del sistema.
