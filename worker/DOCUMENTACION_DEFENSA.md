# Documentación para Defensa - Módulo Worker

## Índice
1. [Resumen General](#resumen-general)
2. [Arquitectura y Componentes](#arquitectura-y-componentes)
3. [Flujos Principales](#flujos-principales)
4. [Decisiones de Diseño](#decisiones-de-diseño)
5. [Manejo de Errores](#manejo-de-errores)
6. [Casos de Uso Críticos](#casos-de-uso-críticos)
7. [Preguntas Hipotéticas y Respuestas](#preguntas-hipotéticas-y-respuestas)

---

## Resumen General

El **Worker** es el módulo encargado de:
- Ejecutar queries recibidas desde el Master
- Gestionar una memoria interna con paginación bajo demanda
- Comunicarse con Storage para operaciones de lectura/escritura de bloques
- Implementar algoritmos de reemplazo de páginas (LRU o CLOCK-M)
- Manejar desalojos por prioridad solicitados por Master
- Detectar y reportar errores de Storage (lecturas/escrituras fuera de rango)

### Métricas del Sistema
- **Memoria Interna**: Configurable (ej: 256 bytes, 1024 bytes, 4096 bytes)
- **Tamaño de Bloque**: Recibido desde Storage al conectarse (típicamente 16 o 64 bytes)
- **Algoritmos de Reemplazo**: LRU (Least Recently Used) o CLOCK-M (Clock Modificado)
- **Concurrencia**: 1 query a la vez por Worker (mutex para serializar ejecución)

---

## Arquitectura y Componentes

### 1. Estructura de Datos Principal: `t_internal_memory`

```c
typedef struct {
    void* memory_space;              // Espacio de memoria física
    int total_pages;                 // Cantidad total de marcos
    int used_pages;                  // Marcos actualmente ocupados
    t_dictionary* page_tables;       // file:tag -> t_page_table*
    t_list* physical_pages;          // Páginas cargadas en memoria
    int clock_pointer;               // Puntero para CLOCK-M
    pthread_mutex_t memory_mutex;    // Protección de accesos concurrentes
    bool* frame_table;               // Array de marcos libres/ocupados
} t_internal_memory;
```

**Justificación del diseño**:
- `page_tables` usa un diccionario con clave `"archivo.txt:tag"` para organizar las tablas de páginas por archivo
- `physical_pages` mantiene las páginas cargadas para los algoritmos de reemplazo
- `frame_table` permite asignación/liberación eficiente de marcos

### 2. Estructura de Página: `t_page`

```c
typedef struct {
    t_file_tag file_tag;    // {file_name, tag}
    int page_number;        // Número de página lógica
    bool modified;          // Bit de modificación (dirty bit)
    bool present;           // Página cargada en memoria
    void* content;          // Contenido de BLOCK_SIZE bytes
    time_t last_access;     // Para algoritmo LRU
    int clock_bit;          // Para algoritmo CLOCK-M
    int frame_number;       // Marco físico asignado
} t_page;
```

### 3. Hilos y Sincronización

| Hilo | Propósito | Sincronización |
|------|-----------|----------------|
| `main` | Espera activa (sleep) | - |
| `manejar_comunicacion_master` | Recibe mensajes de Master (queries, desalojos) | Detached |
| `procesar_query_hilo` | Ejecuta una query en background | Detached + `mutex_query_execution` |

**Mutex críticos**:
- `mutex_query_execution`: Garantiza que solo 1 query se ejecute a la vez en el Worker
- `mutex_desalojo`: Protege el flag `desalojo_solicitado`
- `internal_memory->memory_mutex`: Protege acceso a tablas de páginas y memoria física

---

## Flujos Principales

### Flujo 1: Conexión e Inicialización

```
┌─────────┐                    ┌──────────┐                    ┌─────────┐
│ Worker  │                    │  Master  │                    │ Storage │
└────┬────┘                    └────┬─────┘                    └────┬────┘
     │                              │                                │
     │  1. Conectar a Storage       │                                │
     │ ─────────────────────────────────────────────────────────────>│
     │  HANDSHAKE_STORAGE_WORKER    │                                │
     │<─────────────────────────────────────────────────────────────│
     │  (recibe BLOCK_SIZE)         │                                │
     │                              │                                │
     │  2. Inicializar memoria      │                                │
     │  (TAM_MEMORIA / BLOCK_SIZE)  │                                │
     │                              │                                │
     │  3. Conectar a Master        │                                │
     │ ────────────────────────────>│                                │
     │  HANDSHAKE_MASTER_WORKER     │                                │
     │<────────────────────────────│                                │
     │  (confirmación)              │                                │
     │                              │                                │
     │  4. Hilo de comunicación     │                                │
     │  (queda escuchando)          │                                │
```

### Flujo 2: Ejecución de Query (Caso Normal)

```
┌─────────┐                    ┌──────────┐                    ┌─────────┐
│ Worker  │                    │  Master  │                    │ Storage │
└────┬────┘                    └────┬─────┘                    └────┬────┘
     │                              │                                │
     │<────────────────────────────│                                │
     │  MASTER_INICIA_QUERY         │                                │
     │  {query_id, path, pc}        │                                │
     │                              │                                │
     │  mutex_lock(query_execution) │                                │
     │  current_query_id = query_id │                                │
     │                              │                                │
     │  FETCH: leer instrucción     │                                │
     │                              │                                │
     │  ┌─ Si es READ/WRITE ─┐      │                                │
     │  │  obtener_pagina()  │      │                                │
     │  │   - Miss?          │      │                                │
     │  │     - Hay marco?   │      │                                │
     │  │       SÍ: cargar   │      │                                │
     │  │       NO: reemplazar      │                                │
     │  │           víctima  │      │                                │
     │  │           (LRU/CLOCK)     │                                │
     │  └────────────────────┘      │                                │
     │                              │                                │
     │  Si necesita cargar página:  │                                │
     │ ─────────────────────────────────────────────────────────────>│
     │  LECTURA_BLOQUE              │                                │
     │<─────────────────────────────────────────────────────────────│
     │  {datos del bloque}          │                                │
     │                              │                                │
     │  Ejecutar instrucción        │                                │
     │  Incrementar PC              │                                │
     │                              │                                │
     │  ┌─ Si es READ ─┐            │                                │
     │  │ enviar resultado          │                                │
     │ ────────────────────────────>│                                │
     │  WORKER_ENVIA_LECTURA        │                                │
     │                              │                                │
     │  ┌─ Si es END ─┐             │                                │
     │  │ terminar    │             │                                │
     │                              │                                │
     │ ────────────────────────────>│                                │
     │  WORKER_FIN_QUERY            │                                │
     │  {query_id, 1=éxito}         │                                │
     │                              │                                │
     │  mutex_unlock(query_execution)                                │
```

### Flujo 3: Desalojo por Prioridad

```
┌─────────┐                    ┌──────────┐
│ Worker  │                    │  Master  │
└────┬────┘                    └────┬─────┘
     │  Ejecutando Query A          │
     │  (prioridad 5)               │
     │                              │
     │                              │  Nueva Query B llega
     │                              │  (prioridad 2, mejor)
     │                              │
     │<────────────────────────────│
     │  WORKER_DESALOJAR_QUERY      │
     │  {query_id_A}                │
     │                              │
     │  mutex_lock(desalojo)        │
     │  desalojo_solicitado = true  │
     │  mutex_unlock(desalojo)      │
     │                              │
     │  [Antes de ejecutar          │
     │   siguiente instrucción]     │
     │                              │
     │  ¿desalojo_solicitado?       │
     │  SÍ: flush_todas_paginas()   │
     │      (escribir modificadas)  │
     │                              │
     │ ────────────────────────────>│
     │  WORKER_DESALOJAR_QUERY      │
     │  {query_id_A, PC_actual}     │
     │                              │
     │  mutex_unlock(query_execution)
     │                              │
     │                              │  Query A vuelve a READY
     │                              │  Query B asignada a Worker
```

### Flujo 4: Error en Lectura Fuera de Rango

```
┌─────────┐                    ┌──────────┐                    ┌─────────┐
│ Worker  │                    │  Master  │                    │ Storage │
└────┬────┘                    └────┬─────┘                    └────┬────┘
     │                              │                                │
     │  READ archivo:tag 544 4      │                                │
     │  (página 34)                 │                                │
     │                              │                                │
     │  Miss → cargar desde Storage │                                │
     │ ─────────────────────────────────────────────────────────────>│
     │  LECTURA_BLOQUE              │                                │
     │  {archivo, tag, bloque=34}   │                                │
     │                              │                                │
     │                              │  Storage verifica:             │
     │                              │  archivo tiene solo 32 bloques │
     │                              │  34 > 32 → ERROR               │
     │                              │                                │
     │<─────────────────────────────────────────────────────────────│
     │  LECTURA_BLOQUE              │                                │
     │  "Bloque logico no asignado / Lectura fuera de limite"        │
     │                              │                                │
     │  recibir_read_block_storage():                                │
     │  - Detecta mensaje de error  │                                │
     │  - Retorna NULL              │                                │
     │                              │                                │
     │  obtener_pagina():           │                                │
     │  - Recibe NULL               │                                │
     │  - Retorna NULL              │                                │
     │                              │                                │
     │  ejecutar_read():            │                                │
     │  - Detecta NULL              │                                │
     │  - LOG: "Abortando query"    │                                │
     │  - return false              │                                │
     │                              │                                │
     │  procesar_query():           │                                │
     │  - query_error = true        │                                │
     │  - break (sale del loop)     │                                │
     │                              │                                │
     │ ────────────────────────────>│                                │
     │  WORKER_FIN_QUERY            │                                │
     │  {query_id, 0=error}         │                                │
     │                              │                                │
     │  mutex_unlock(query_execution)                                │
```

---

## Decisiones de Diseño

### 1. ¿Por qué un mutex para serializar queries?

**Problema**: Si múltiples queries se ejecutan concurrentemente:
- Competencia por marcos de memoria
- Algoritmos de reemplazo se vuelven impredecibles
- Dificulta el debugging y logs ordenados

**Solución**: `mutex_query_execution`
- Solo 1 query ejecuta a la vez
- Simplifica el código y el razonamiento
- Las queries esperan en el Master si el Worker está ocupado

**Trade-off aceptado**: Menor paralelismo a cambio de simplicidad y correctitud

### 2. ¿Por qué usar `time_t` para LRU?

**Alternativa descartada**: Contador global de accesos
- Requiere sincronización adicional
- Riesgo de overflow en ejecuciones largas

**Solución adoptada**: `time(NULL)`
- Simple y sin estado global
- Precisión de segundos es suficiente para el granularidad de accesos
- No requiere sincronización extra

### 3. ¿Por qué verificar `desalojo_solicitado` antes de cada instrucción?

**Objetivo**: Desalojo "rápido" (no esperar a que termine la query completa)

**Implementación**:
```c
while(fgets(linea, sizeof(linea), archivo_query)) {
    // Verificar ANTES de ejecutar
    pthread_mutex_lock(&mutex_desalojo);
    if(desalojo_solicitado) {
        // Desalojar inmediatamente
    }
    pthread_mutex_unlock(&mutex_desalojo);
    
    ejecutar_instruccion(linea);
}
```

**Ventaja**: Latencia de desalojo ≈ tiempo de 1 instrucción (< 1s típicamente)

### 4. ¿Por qué hacer FLUSH antes de desalojar?

**Motivo**: Preservar consistencia de datos

Si una query fue desalojada con páginas modificadas en memoria:
1. Al replanificarla en otro Worker, ese Worker NO tiene esas modificaciones
2. Podría leer datos desactualizados desde Storage

**Solución**: `flush_todas_las_paginas_modificadas()`
- Escribe todas las páginas modificadas a Storage
- Marca `modified = false`
- Garantiza que el próximo Worker vea los cambios

### 5. ¿Por qué retornar `NULL` en lugar de lanzar señales?

**Contexto**: Errores de Storage (lectura fuera de rango, archivo commited)

**Diseño adoptado**: Propagación de errores mediante valores de retorno
```c
void* recibir_read_block_storage(...) {
    if (error) return NULL;
    return datos;
}

t_page* obtener_pagina(...) {
    void* data = recibir_read_block_storage(...);
    if (!data) return NULL;
    return page;
}

bool ejecutar_read(...) {
    t_page* page = obtener_pagina(...);
    if (!page) {
        log_error(...);
        return false;
    }
    return true;
}
```

**Ventajas**:
- Código explícito y fácil de seguir
- Cada nivel puede loguear contexto específico
- Sin efectos laterales inesperados

---

## Manejo de Errores

### Categorías de Errores

| Error | Origen | Detección | Acción |
|-------|--------|-----------|--------|
| Lectura fuera de límite | Storage | `recibir_read_block_storage()` | Finalizar query con error |
| Escritura en archivo commited | Storage | `enviar_write_block_storage()` | Finalizar query con error |
| Página no asignable (sin marcos) | Worker | `obtener_pagina()` | Reemplazo de víctima |
| Archivo/Tag inexistente | Storage | Respuesta de CREATE/TRUNCATE | Finalizar query con error |
| Desconexión de Storage | Worker | Verificación en envío | Reconexión automática |

### Estrategia de Reconexión a Storage

```c
bool verificar_conexion_storage() {
    if (fd_storage <= 0) return false;
    
    int error = 0;
    socklen_t len = sizeof(error);
    int retval = getsockopt(fd_storage, SOL_SOCKET, SO_ERROR, &error, &len);
    
    return (retval == 0 && error == 0);
}

void reconectar_storage() {
    log_info(log_worker, "Reconectando a Storage...");
    if (fd_storage > 0) close(fd_storage);
    conectarse_a_storage(worker_id);
}
```

**Cuándo se verifica**: Al inicio de cada query en `procesar_query()`

### Diferenciación de Finalizaciones

Worker envía a Master:
```c
// Éxito
buffer: {query_id, 1}

// Error
buffer: {query_id, 0}
```

Master interpreta:
```c
int status = extraer_int_buffer(b);  // 1 o 0
if (status == 1) {
    enviar_a_QC("OK");
} else {
    enviar_a_QC("ERROR");
}
```

---

## Casos de Uso Críticos

### Caso 1: Memoria llena - Reemplazo con Escritura

**Escenario**:
- Memoria: 256 bytes, BLOCK_SIZE=64 → 4 marcos
- 4 páginas cargadas (todas modificadas)
- Llega una instrucción READ que requiere página nueva

**Flujo**:
1. `obtener_pagina()` → Miss
2. `asignar_marco_libre()` → Retorna -1 (sin marcos)
3. `seleccionar_victima()` → Usa LRU/CLOCK para elegir
4. `escribir_pagina_en_storage(victima)` → Si falla (archivo commited):
   - Retorna `false`
   - `obtener_pagina()` retorna `NULL`
   - Query termina con error
5. Si escritura exitosa:
   - Libera marco de víctima
   - Carga nueva página en ese marco
   - Continúa ejecución

**Log esperado**:
```
[INFO] Query 5: - Memoria Miss - File: archivo - Tag: v1 - Pagina: 10
[INFO] Query 5: - Se selecciona víctima LRU - File: otro - Tag: v2 - Pagina: 3
[INFO] Query 5: - Se libera el Marco: 2 perteneciente al - File: otro - Tag: v2
[INFO] Escribiendo página 3 del file otro:v2 en storage
[INFO] Query 5: - Memoria Add - File: archivo - Tag: v1 - Pagina: 10 - Marco: 2
```

### Caso 2: Desalojo con Múltiples Archivos Modificados

**Escenario**:
- Query está ejecutando
- Tiene páginas modificadas de 3 archivos diferentes
- Llega orden de desalojo

**Flujo**:
1. Master envía `WORKER_DESALOJAR_QUERY`
2. Worker recibe y setea `desalojo_solicitado = true`
3. En el loop de ejecución, antes de próxima instrucción:
   - Detecta flag
   - Llama `flush_todas_las_paginas_modificadas()`
   - Itera sobre TODAS las tablas de páginas
   - Por cada página con `modified=true` y `present=true`:
     - Llama `escribir_pagina_en_storage()`
     - Marca `modified=false`
4. Envía respuesta a Master con PC actual
5. Libera `mutex_query_execution`

**Importante**: Las páginas permanecen en memoria (no se liberan marcos)
- Ventaja: Si la query vuelve pronto, puede reutilizar páginas en memoria
- Marca `present=true` se mantiene

### Caso 3: Query con WRITE de String Largo (Multi-página)

**Escenario**:
```
WRITE archivo:v1 50 "Este es un contenido muy largo que ocupa múltiples páginas"
```

**Flujo de `ejecutar_write()`**:
```c
content_len = 60 bytes
BLOCK_SIZE = 16 bytes

Iteración 1:
  address = 50
  page = 50/16 = 3
  offset = 50%16 = 2
  bytes_left_in_page = 16-2 = 14
  bytes_to_write = min(60, 14) = 14
  → Escribe "Este es un con" en página 3, offset 2
  bytes_written = 14

Iteración 2:
  address = 64
  page = 64/16 = 4
  offset = 64%16 = 0
  bytes_left_in_page = 16
  bytes_to_write = min(60-14, 16) = 16
  → Escribe "tenido muy largo" en página 4, offset 0
  bytes_written = 30

Iteración 3:
  address = 80
  page = 80/16 = 5
  offset = 0
  bytes_to_write = 30
  → Escribe " que ocupa múltiples páginas" en página 5
  bytes_written = 60
```

**Logs generados**:
```
[INFO] WRITE archivo:v1 50 Este es un contenido muy largo que ocupa múltiples páginas
[INFO] Query 1: - Memoria Miss - File: archivo - Tag: v1 - Pagina: 3
[INFO] Query 1: Acción: ESCRIBIR - Dirección Física: 50 - Valor: Este es un con
[INFO] Query 1: - Memoria Miss - File: archivo - Tag: v1 - Pagina: 4
[INFO] Query 1: Acción: ESCRIBIR - Dirección Física: 64 - Valor: tenido muy largo
[INFO] Query 1: - Memoria Miss - File: archivo - Tag: v1 - Pagina: 5
[INFO] Query 1: Acción: ESCRIBIR - Dirección Física: 80 - Valor:  que ocupa múltiples páginas
[INFO] WRITE completado: 60 bytes escritos desde dirección 50
```

---

## Preguntas Hipotéticas y Respuestas

### Preguntas de Arquitectura

**P1: ¿Por qué Worker solo ejecuta 1 query a la vez? ¿No sería más eficiente ejecutar múltiples?**

R: Decisión consciente de diseño. Ventajas:
- **Simplicidad**: Código más simple, menos bugs
- **Predecibilidad**: Algoritmos de reemplazo son determinísticos
- **Debugging**: Logs ordenados y fáciles de seguir
- **Correctitud sobre performance**: En este contexto educativo, priorizo correctitud

Trade-off: Menor throughput, pero el sistema puede escalar horizontalmente (múltiples Workers).

**P2: ¿Qué pasa si llegan 2 queries simultáneamente al Worker?**

R: 
1. Primera query adquiere `mutex_query_execution`
2. Segunda query queda bloqueada esperando el mutex
3. Primera query termina, libera mutex
4. Segunda query adquiere mutex y ejecuta

Desde el punto de vista del Master:
- Master mantiene al Worker en estado "ocupado" mientras tiene query_id asignado
- No debería enviar segunda query hasta que Worker responda con `WORKER_FIN_QUERY`
- El mutex es una defensa extra por si hay race condition en Master

**P3: ¿Cómo se coordina el desalojo con la ejecución de la query?**

R: Mediante un flag compartido (`desalojo_solicitado`) y verificación en el loop:

```c
// Hilo de comunicación con Master
case WORKER_DESALOJAR_QUERY:
    pthread_mutex_lock(&mutex_desalojo);
    desalojo_solicitado = true;
    pthread_mutex_unlock(&mutex_desalojo);
    break;

// Hilo de ejecución de query
while(fgets(linea, ...)) {
    pthread_mutex_lock(&mutex_desalojo);
    if(desalojo_solicitado) {
        // Desalojar ahora
        flush_todas_las_paginas_modificadas();
        enviar_respuesta_con_PC();
        desalojo_solicitado = false;
        pthread_mutex_unlock(&mutex_desalojo);
        break;
    }
    pthread_mutex_unlock(&mutex_desalojo);
    
    ejecutar_instruccion(linea);
}
```

**Latencia de desalojo**: Máximo el tiempo de 1 instrucción (típicamente < 500ms).

### Preguntas de Gestión de Memoria

**P4: ¿Cómo funciona el algoritmo LRU exactamente?**

R: Uso **timestamp-based LRU**:

```c
typedef struct {
    time_t last_access;  // Último acceso en segundos UNIX
    // ...
} t_page;

void algoritmo_lru_actualizar(t_page* page) {
    page->last_access = time(NULL);  // Actualizar timestamp
}

t_page* algoritmo_lru_seleccionar_victima() {
    t_page* victima = NULL;
    time_t oldest_time = LONG_MAX;
    
    for(página en physical_pages) {
        if(página->present && página->last_access < oldest_time) {
            oldest_time = página->last_access;
            victima = página;
        }
    }
    
    return victima;
}
```

**Complejidad**: O(n) donde n = cantidad de páginas en memoria física.

**Cuándo se actualiza**: Cada acceso a página (READ o WRITE).

**P5: ¿Qué es CLOCK-M y en qué se diferencia de LRU?**

R: **CLOCK-M** (Clock Modificado) es un algoritmo de aproximación a LRU:

**Estructura**:
- Puntero circular (`clock_pointer`) que recorre páginas
- Bit de referencia (`clock_bit`): 0 o 1
- Bit de modificación (`modified`): dirty bit

**Algoritmo**:
```c
while(true) {
    página_actual = pages[clock_pointer];
    
    if (!presente) {
        clock_pointer++;
        continue;
    }
    
    if (clock_bit == 0) {
        // Víctima encontrada
        return página_actual;
    } else {
        // Segunda oportunidad
        clock_bit = 0;
        clock_pointer++;
    }
}
```

**Ventajas sobre LRU**:
- Menor overhead (no necesita timestamp en cada acceso)
- Mejor aproximación a patrones de acceso reciente
- Considera bit de modificación (puede evitar escrituras innecesarias)

**Diferencias**:
| Aspecto | LRU | CLOCK-M |
|---------|-----|---------|
| Precisión | Exacta | Aproximada |
| Overhead | `time()` en cada acceso | Setear bit en acceso |
| Complejidad | O(n) por selección | O(n) peor caso, O(1) mejor caso |
| Fairness | Páginas viejas siempre removidas | Segunda oportunidad |

**P6: ¿Qué pasa si no hay marcos disponibles al cargar una página?**

R: **Proceso de reemplazo de víctima**:

1. `asignar_marco_libre()` retorna -1 (sin marcos)
2. `seleccionar_victima()` elige página a reemplazar (LRU/CLOCK)
3. Si víctima tiene `modified=true`:
   - Llamar `escribir_pagina_en_storage(victima)`
   - Si falla (ej: archivo commited):
     - Retornar `NULL` → query termina con error
4. Liberar marco de víctima: `liberar_marco(victima->frame_number)`
5. Marcar víctima como no presente: `victima->present = false`
6. Cargar nueva página en el marco liberado
7. Actualizar estructuras (page_table, physical_pages)

**Invariante**: `used_pages <= total_pages` siempre se mantiene.

### Preguntas de Comunicación

**P7: ¿Qué información intercambia Worker con Storage?**

R: **Worker → Storage**:

| Operación | Op Code | Datos Enviados |
|-----------|---------|----------------|
| CREATE | `CREACION_FILE` | query_id, file_name, tag |
| TRUNCATE | `TRUNCADO_ARCHIVO` | query_id, file_name, tag, size |
| WRITE_BLOCK | `ESCRITURA_BLOQUE` | query_id, file_name, tag, block_num, data[BLOCK_SIZE] |
| READ_BLOCK | `LECTURA_BLOQUE` | query_id, file_name, tag, block_num |
| COMMIT | `COMMIT_TAG` | query_id, file_name, tag |
| DELETE | `ELIMINAR_TAG` | query_id, file_name, tag |
| TAG | `TAG_FILE` | query_id, src_file, src_tag, dest_file, dest_tag |

**Storage → Worker (respuestas)**:

| Caso | Respuesta |
|------|-----------|
| Éxito CREATE/TRUNCATE/etc | Mismo op_code + "OK" |
| Error (archivo inexistente, commited, etc) | Mismo op_code + mensaje de error |
| READ_BLOCK exitoso | `LECTURA_BLOQUE` + data[BLOCK_SIZE] |
| READ_BLOCK error | `LECTURA_BLOQUE` + "Bloque logico no asignado / Lectura fuera de limite" |

**Cómo Worker diferencia éxito/error**:
```c
char* respuesta = extraer_string_buffer(buffer);
if (strcmp(respuesta, "OK") == 0) {
    return true;  // Éxito
} else {
    log_error(..., respuesta);
    return false; // Error
}
```

**P8: ¿Cómo Worker notifica a Master sobre resultados de queries?**

R: **Mensajes Worker → Master**:

1. **READ completado**:
```c
op_code: WORKER_ENVIA_LECTURA
buffer: {query_id, file_name, tag, contenido_leído}
```

2. **Query finalizada exitosamente**:
```c
op_code: WORKER_FIN_QUERY
buffer: {query_id, 1}  // 1 = éxito
```

3. **Query finalizada con error**:
```c
op_code: WORKER_FIN_QUERY
buffer: {query_id, 0}  // 0 = error
```

4. **Desalojo completado**:
```c
op_code: WORKER_DESALOJAR_QUERY
buffer: {query_id, PC_actual}
```

**Importante**: El flag de éxito/error (1/0) permite a Master distinguir:
- Enviar "OK" a Query Control si éxito
- Enviar "ERROR" a Query Control si fallo

### Preguntas de Manejo de Errores

**P9: ¿Qué errores puede detectar Worker y cómo los maneja?**

R: **Categorías de errores**:

**1. Errores de Storage (irrecuperables para la query)**:
- Archivo/tag inexistente
- Lectura/escritura fuera de rango
- Escritura en archivo commited
- File:tag ya existe en CREATE

**Manejo**:
```c
if (!ejecutar_instruccion(instruccion)) {
    log_error("Query terminada por error en Storage");
    query_error = true;
    break;  // Salir del loop de ejecución
}

// Luego...
if (query_error) {
    enviar_a_master(WORKER_FIN_QUERY, {query_id, 0});
}
```

**2. Errores de conexión (recuperables)**:
- Desconexión de Storage

**Manejo**:
```c
if (!verificar_conexion_storage()) {
    log_warning("Conexión perdida, reconectando...");
    reconectar_storage();
}
```

**3. Errores internos (programación defensiva)**:
- `malloc()` falla
- Archivo de query no existe
- Instrucción inválida

**Manejo**:
```c
if (!archivo_query) {
    log_error("No se pudo abrir archivo de query");
    pthread_mutex_unlock(&mutex_query_execution);
    return;  // Terminar ejecución del hilo
}
```

**P10: ¿Cómo se diferencia una lectura fuera de límite de una lectura exitosa?**

R: **Storage envía el mismo op_code** (`LECTURA_BLOQUE`) en ambos casos, pero con contenido diferente:

**Lectura exitosa**:
```c
// Storage envía
op_code: LECTURA_BLOQUE
buffer: [bytes del bloque] (BLOCK_SIZE bytes)

// Worker recibe
void* data = extraer_buffer(buffer);  // Datos válidos
```

**Lectura fuera de límite**:
```c
// Storage envía
op_code: LECTURA_BLOQUE
buffer: "Bloque logico no asignado / Lectura fuera de limite"

// Worker recibe y detecta
char* mensaje = extraer_string_buffer(buffer);
if (strcmp(mensaje, "Bloque logico no asignado / Lectura fuera de limite") == 0) {
    log_error("Error en READ_BLOCK: lectura fuera de límite");
    return NULL;  // Propagar error
}
```

**Flujo de propagación**:
```
recibir_read_block_storage() retorna NULL
    ↓
cargar_pagina_desde_storage() retorna NULL
    ↓
obtener_pagina() retorna NULL
    ↓
ejecutar_read() retorna false
    ↓
ejecutar_instruccion() retorna false
    ↓
procesar_query() marca query_error = true
    ↓
enviar WORKER_FIN_QUERY con flag=0
```

### Preguntas de Concurrencia

**P11: ¿Qué race conditions podría haber y cómo las previene?**

R: **Race conditions identificadas y soluciones**:

**1. Acceso concurrente a memoria interna**:
- **Problema**: Múltiples hilos modifican `page_tables` o `physical_pages`
- **Solución**: `internal_memory->memory_mutex`
```c
pthread_mutex_lock(&internal_memory->memory_mutex);
// Operaciones críticas sobre memoria
pthread_mutex_unlock(&internal_memory->memory_mutex);
```

**2. Desalojo mientras se ejecuta instrucción**:
- **Problema**: Master solicita desalojo mientras Worker está en medio de WRITE
- **Solución**: Flag + verificación entre instrucciones
```c
// Verificación ANTES de cada instrucción
pthread_mutex_lock(&mutex_desalojo);
if (desalojo_solicitado) {
    // Desalojar ahora (estado consistente)
}
pthread_mutex_unlock(&mutex_desalojo);

ejecutar_instruccion();  // Ejecuta completa sin interrupciones
```

**3. Múltiples queries concurrentes**:
- **Problema**: 2 queries intentan ejecutar simultáneamente
- **Solución**: `mutex_query_execution` serializa ejecución

**4. Incremento de `pid_query` en Master**:
- **Problema**: 2 Query Controls conectan simultáneamente
- **Solución**: (En Master) `mutex_pid_query` protege asignación de IDs

**P12: ¿Por qué algunos hilos son detached y otros no?**

R: 
**Detached** (`pthread_detach()`):
- `manejar_comunicacion_master`: Se ejecuta durante toda la vida del Worker
- `procesar_query_hilo`: Cada query es independiente, no necesitamos `join()`

**Ventajas**:
- No hay memory leaks de thread descriptors
- No necesitamos guardar thread IDs
- Recursos se liberan automáticamente al terminar

**No detached** (si existieran):
- Hilos que necesitamos `pthread_join()` para sincronización
- En nuestro caso, no hay hilos así

### Preguntas de Optimización

**P13: ¿Qué optimizaciones aplicaste y cuáles descartaste?**

R: **Aplicadas**:

1. **Dictionary para page_tables**: O(1) búsqueda de tabla por file:tag
2. **Frame table booleana**: O(1) asignación/liberación de marcos
3. **Verificación temprana de desalojo**: Evita ejecutar instrucciones innecesarias

**Descartadas** (por simplicidad/correctitud):

1. **Multi-threading de queries**:
   - Complejidad de sincronización >> beneficio
   - Scaling horizontal (múltiples Workers) es suficiente

2. **Cache de bloques en Worker**:
   - La memoria interna YA es un cache
   - Cache adicional sería redundante

3. **Prefetching de páginas**:
   - Accesos secuenciales podrían beneficiarse
   - Pero patrones de acceso son impredecibles
   - Complejidad no justifica beneficio marginal

4. **Compresión de páginas**:
   - Overhead de CPU > ahorro de memoria
   - Tamaños típicos (256B-4KB) no justifican compresión

**P14: ¿Cómo se podría mejorar el rendimiento?**

R: **Mejoras posibles**:

1. **Paralelización de queries** (difícil):
   - Particionar memoria por query
   - Algoritmos de reemplazo por partición
   - Complejidad alta

2. **Algoritmo de reemplazo más sofisticado**:
   - ARC (Adaptive Replacement Cache)
   - 2Q (Two Queues)
   - Beneficio: Mejor hit rate

3. **Batching de escrituras a Storage**:
   - Agrupar múltiples WRITE_BLOCK en un solo mensaje
   - Reducir overhead de red
   - Beneficio: ~20-30% menos latencia en FLUSH

4. **Asincronía en comunicación con Storage**:
   - WRITE_BLOCK no bloqueante
   - Callback cuando completa
   - Beneficio: Overlap de I/O con CPU

5. **Estadísticas y tuning adaptivo**:
   - Medir hit rate de cada file:tag
   - Asignar más marcos a files frecuentes
   - Ajustar algoritmo según carga

---

## Logs y Debugging

### Logs Obligatorios Implementados

```c
// 1. FETCH de instrucción
log_info(log_worker, "## Query %d: FETCH - Program Counter: %d - %s", 
         query_id, pc, linea);

// 2. Memoria Miss
log_info(log_worker, "Query %d: - Memoria Miss - File: %s - Tag: %s - Pagina: %d",
         current_query_id, file_name, tag, page_number);

// 3. Memoria Add (asignación de marco)
log_info(log_worker, "Query %d: - Memoria Add - File: %s - Tag: %s - Pagina: %d - Marco: %d",
         current_query_id, file_name, tag, page_number, frame_number);

// 4. Acciones LEER/ESCRIBIR
log_info(log_worker, "Query %d: Acción: ESCRIBIR - Dirección Física: %d - Valor: %s",
         current_query_id, direccion_fisica, valor);

log_info(log_worker, "Query %d: Acción: LEER - Dirección Física: %d - Valor: %s",
         current_query_id, direccion_fisica, valor);

// 5. Reemplazo de página
log_info(log_worker, "## Query %d: Se reemplaza la página %s:%s/%d por la %s:%s/%d",
         current_query_id, 
         victima->file_tag.file_name, victima->file_tag.tag, victima->page_number,
         file_name, tag, page_number);

// 6. Instrucción realizada
log_info(log_worker, "## Query %d: - Instrucción realizada: %s", query_id, linea);

// 7. Desalojo
log_info(log_worker, "## Query %d: Desalojada por pedido del Master", query_id);
```

### Cómo Interpretar Logs

**Ejemplo de ejecución exitosa**:
```
[INFO] ## Query 3: FETCH - Program Counter: 0 - CREATE archivo:v1
[INFO] CREATE archivo:v1
[INFO] ## Query 3: - Instrucción realizada: CREATE

[INFO] ## Query 3: FETCH - Program Counter: 1 - WRITE archivo:v1 0 Hola
[INFO] WRITE archivo:v1 0 Hola
[INFO] Query 3: - Memoria Miss - File: archivo - Tag: v1 - Pagina: 0
[INFO] Cargando página 0 del file archivo:v1 desde storage
[INFO] Query 3: - Memoria Add - File: archivo - Tag: v1 - Pagina: 0 - Marco: 0
[INFO] Query 3: Acción: ESCRIBIR - Dirección Física: 0 - Valor: Hola
[INFO] ## Query 3: - Instrucción realizada: WRITE

[INFO] ## Query 3: FETCH - Program Counter: 2 - END
[INFO] Finalizando query
[INFO] ## Query 3: - Instrucción realizada: END
[INFO] Query 3 finalizada exitosamente
```

**Ejemplo con error**:
```
[INFO] ## Query 5: FETCH - Program Counter: 0 - READ metroid:v1 544 4
[INFO] READ metroid:v1 544 4
[INFO] Query 5: - Memoria Miss - File: metroid - Tag: v1 - Pagina: 34
[INFO] Cargando página 34 del file metroid:v1 desde storage
[ERROR] Query 5: Error en READ_BLOCK para metroid:v1 bloque 34: Bloque logico no asignado / Lectura fuera de limite
[WARNING] No se pudo cargar página desde storage
[ERROR] Query 5: No se pudo obtener la página 34 para READ - Abortando query
[ERROR] Query 5 terminada por error en Storage al ejecutar: READ
[INFO] Query 5 finalizada con error
```

---

## Checklist de Defensa

### ✅ Conceptos que debes dominar

- [ ] Diferencia entre página lógica y marco físico
- [ ] Cálculo de dirección física: `frame * BLOCK_SIZE + offset`
- [ ] Page fault y sus causas
- [ ] Algoritmos LRU vs CLOCK-M (ventajas/desventajas)
- [ ] Dirty bit (modified) y su propósito
- [ ] Sincronización con mutexes y cuándo usarlos
- [ ] Comunicación cliente-servidor (buffers, paquetes)
- [ ] Diferencia entre detached threads y joinable
- [ ] Propagación de errores mediante valores de retorno
- [ ] Consistencia de datos durante desalojo

### ✅ Preguntas que debes poder responder

- [ ] ¿Qué hace Worker? (elevator pitch de 30 segundos)
- [ ] ¿Por qué solo 1 query a la vez?
- [ ] ¿Cómo se comunica Worker con Master y Storage?
- [ ] ¿Qué pasa cuando la memoria está llena?
- [ ] ¿Cómo funciona el desalojo por prioridad?
- [ ] ¿Por qué hacer FLUSH antes de desalojar?
- [ ] ¿Cómo detecta Worker errores de Storage?
- [ ] ¿Qué información envía Worker a Master al finalizar?
- [ ] ¿Cuál es la complejidad de seleccionar víctima en LRU?
- [ ] ¿Qué logs son obligatorios y por qué?

### ✅ Código que debes poder explicar

- [ ] `procesar_query()` - flujo principal
- [ ] `obtener_pagina()` - lógica de paginación
- [ ] `seleccionar_victima()` - algoritmos de reemplazo
- [ ] `recibir_read_block_storage()` - detección de errores
- [ ] Sección de desalojo en el loop de ejecución
- [ ] `flush_todas_las_paginas_modificadas()` - por qué y cuándo

---

## Diagrama de Estados de una Query

```
         ┌────────────┐
         │   MASTER   │
         │   (READY)  │
         └─────┬──────┘
               │ Asigna a Worker
               ▼
       ┌───────────────┐
       │    WORKER     │
       │  Recibe Query │
       └───────┬───────┘
               │ mutex_lock(query_execution)
               ▼
       ┌───────────────┐
       │  Ejecutando   │◄────┐
       │  Instrucciones│     │
       └───┬───────┬───┘     │
           │       │         │ Siguiente
           │       │         │ instrucción
           │       └─────────┘
           │
   ┌───────┼───────────┐
   │       │           │
   │       │           │ Desalojo
   │       │           │ solicitado
   ▼       ▼           ▼
ERROR     END      DESALOJO
   │       │           │
   │       │           │ FLUSH
   │       │           │ páginas
   │       │           │
   ▼       ▼           ▼
 FIN_    FIN_     DESALOJAR_
QUERY   QUERY      QUERY
(flag=0)(flag=1)  (PC)
   │       │           │
   └───────┴───────────┘
           │
           ▼ mutex_unlock
       ┌───────────────┐
       │    MASTER     │
       │  (Libera WK)  │
       └───────────────┘
```

---

## Resumen de Comandos de Testing

```bash
# Compilar Worker
cd worker
make clean && make

# Ejecutar Worker individual
./bin/worker worker.config 1

# Ejecutar sistema completo
cd ..
./iniciar_sistema.sh

# Enviar query de prueba
cd query_control/bin
./query_control ../query_ctrl.config LECTURA_FUERA_DEL_LIMITE 1

# Ver logs en tiempo real
tail -f worker/bin/worker.log
tail -f master/bin/master.log
tail -f storage/bin/storage.log
```

---

## Conclusión

Este documento cubre:
- ✅ Arquitectura completa del Worker
- ✅ Todos los flujos principales (normal, desalojo, errores)
- ✅ Decisiones de diseño justificadas
- ✅ Manejo exhaustivo de errores
- ✅ Casos de uso críticos explicados
- ✅ 14+ preguntas hipotéticas con respuestas detalladas
- ✅ Diagramas y logs de ejemplo
- ✅ Checklist de defensa

**Consejo final para la defensa**:
1. **Entiende el flujo completo** antes de detalles técnicos
2. **Prepara un ejemplo concreto** (ej: query con desalojo) que puedas explicar paso a paso
3. **Sé honesto** sobre trade-offs: "elegí simplicidad sobre performance porque..."
4. **Conoce los logs**: muestra cómo debuggear con ellos
5. **Practica explicar** en voz alta el código crítico

¡Buena suerte en la defensa! 🚀
