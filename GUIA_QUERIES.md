# Guía de Ejecución de Queries

Se han creado scripts para facilitar la ejecución de las queries de prueba.

## Scripts Disponibles

### 1. Menu Interactivo (`menu_queries.sh`)
El más fácil de usar. Proporciona un menú interactivo con opciones:

```bash
./menu_queries.sh
```

**Opciones del menú:**
- Ejecutar TODAS las queries automáticamente
- Ejecutar queries por categoría (Storage, Memoria Worker, FIFO, Aging)
- Ejecutar una query individual
- Listar queries disponibles
- Ver el contenido de una query

### 2. Ejecutar Todas las Queries (`ejecutar_todas_queries.sh`)
Ejecuta automáticamente todas las queries organizadas por categoría:

```bash
./ejecutar_todas_queries.sh
```

Muestra un resumen al final con queries exitosas y fallidas.

### 3. Ejecutar Query Individual (`ejecutar_query_individual.sh`)
Ejecuta una query específica:

```bash
./ejecutar_query_individual.sh <nombre_query> [prioridad]
```

**Ejemplos:**
```bash
./ejecutar_query_individual.sh MEMORIA_WORKER 5
./ejecutar_query_individual.sh STORAGE_1 10
./ejecutar_query_individual.sh FIFO_1
```

## Queries Disponibles

### Pruebas de Storage
- `STORAGE_1` - `STORAGE_5`: Pruebas básicas de operaciones de storage

### Pruebas de Memoria Worker
- `MEMORIA_WORKER`: Prueba completa de manejo de memoria
- `MEMORIA_WORKER_2`: Prueba adicional de memoria

### Pruebas de Algoritmo FIFO
- `FIFO_1` - `FIFO_4`: Pruebas del algoritmo de reemplazo FIFO

### Pruebas de Algoritmo AGING
- `AGING_1` - `AGING_4`: Pruebas del algoritmo de reemplazo AGING

### Otras Pruebas
- `FILE_EXISTENTE`: Prueba de archivo existente
- `TAG_EXISTENTE`: Prueba de tag existente
- `LECTURA_FUERA_DEL_LIMITE`: Prueba de lectura fuera de límite
- `ESCRITURA_ARCHIVO_COMMITED`: Prueba de escritura en archivo commiteado

## Prerrequisitos

Antes de ejecutar las queries, asegúrate de:

1. **Iniciar el sistema:**
   ```bash
   ./iniciar_sistema.sh
   ```

2. **Verificar que los procesos están corriendo:**
   ```bash
   pgrep master && pgrep storage && pgrep worker
   ```

## Ejemplos de Uso

### Uso Rápido - Menu Interactivo
```bash
./menu_queries.sh
# Selecciona opción 1 para ejecutar todas las queries
```

### Ejecutar Solo Queries de STORAGE
```bash
./menu_queries.sh
# Selecciona opción 2
```

### Ejecutar Query Específica con Prioridad
```bash
./ejecutar_query_individual.sh MEMORIA_WORKER 8
```

### Ver Contenido de una Query
```bash
cat queries/MEMORIA_WORKER
# O usar el menú interactivo, opción 8
```

## Interpretación de Resultados

Los scripts muestran:
- ✓ (verde): Query ejecutada exitosamente
- ✗ (rojo): Query falló
- Resumen final con total, exitosas y fallidas

## Logs

Para ver los logs detallados durante la ejecución:

```bash
# En otra terminal, seguir los logs del worker
tail -f worker/worker.log

# Seguir los logs del master
tail -f master/master.log

# Seguir los logs del storage
tail -f storage/storage.log
```

## Troubleshooting

### El sistema no está corriendo
```bash
./iniciar_sistema.sh
```

### Timeout en queries
Si las queries tardan mucho, puedes:
1. Revisar la configuración de retardos en los .config
2. Verificar que no haya procesos bloqueados
3. Reiniciar el sistema

### Ver queries disponibles
```bash
ls -1 queries/ | grep -v ":Zone.Identifier"
```

## Notas

- Las queries se ejecutan con prioridad 5 por defecto
- Hay una pausa de 2 segundos entre queries automáticas
- Las queries tienen timeout de 60 segundos
- Los logs muestran información detallada de memoria (marcos, direcciones físicas, etc.)
