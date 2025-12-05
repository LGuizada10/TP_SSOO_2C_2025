# Guía de Verificación del Worker - Reemplazos de Página

## Problema Reportado

El equipo reporta:
1. **No saben cómo medir si los reemplazos se están haciendo bien**
2. **Los logs siempre muestran "pagina 0, marco -1, dirección física -1"**
3. **Solo cambia el offset a veces**
4. **Necesitan verificar que el desalojo esté correctamente implementado**

## Correcciones Realizadas

### 1. Corrección del Desalojo de Páginas

**Archivo**: `worker/src/worker_memory.c`

**Problema encontrado**: 
- La víctima se liberaba DESPUÉS de asignar el frame a la nueva página
- Esto podía causar que se use memoria ya liberada

**Solución implementada**:
```c
// ORDEN CORRECTO:
1. Guardar frame_number de la víctima
2. Remover víctima de las listas (page_table->pages y physical_pages)
3. Liberar memoria de la víctima (free)
4. Asignar el frame guardado a la nueva página
5. NO incrementar used_pages (porque estamos reemplazando, no agregando)
```

## Cómo Verificar que el Worker Funciona Correctamente

### Opción 1: Script de Diagnóstico Automático

```bash
# 1. Iniciar el sistema
./iniciar_sistema.sh

# 2. En otra terminal, ejecutar una query
cd query_control/bin
./query_control ../../query_ctrl.config ../../queries/MEMORIA_WORKER 5

# 3. Analizar los resultados
cd ../..
./diagnosticar_worker.sh
```

El script `diagnosticar_worker.sh` verifica:
- ✅ Direcciones físicas válidas (no -1)
- ✅ Marcos asignados correctamente (no -1)
- ✅ Distribución de páginas accedidas
- ✅ Reemplazos de página (LRU)
- ✅ Estadísticas de Hit/Miss
- ✅ Offsets correctos

### Opción 2: Ejecución Manual con Análisis

```bash
# 1. Iniciar el sistema
./iniciar_sistema.sh

# 2. Ejecutar query con análisis detallado
./ejecutar_prueba_detallada.sh MEMORIA_WORKER 5
```

Este script muestra:
- Contenido de la query
- Análisis en tiempo real
- Estadísticas de memoria
- Asignaciones de marcos
- Reemplazos de página
- Direcciones físicas calculadas
- Detección automática de problemas

### Opción 3: Suite Completa de Pruebas

```bash
# Ejecutar TODAS las queries y generar reportes
./ejecutar_suite_pruebas.sh
```

Genera reportes individuales en `resultados_pruebas_YYYYMMDD_HHMMSS/`

## Qué Buscar en los Logs

### ✅ COMPORTAMIENTO CORRECTO

```
Query X: - Memoria Miss - File: test - Tag: V1 - Pagina: 0
Query X: - Memoria Add - File: test - Tag: V1 - Pagina: 0 - Marco: 0
Query X: Se asigna el Marco: 0 a la Página: 0 perteneciente al - File: test - Tag: V1
Query X: Acción: ESCRIBIR - Dirección Física: 0 - Valor: datos

Query X: - Memoria Miss - File: test - Tag: V1 - Pagina: 1
Query X: - Memoria Add - File: test - Tag: V1 - Pagina: 1 - Marco: 1
Query X: Se asigna el Marco: 1 a la Página: 1 perteneciente al - File: test - Tag: V1
Query X: Acción: ESCRIBIR - Dirección Física: 4096 - Valor: datos

Query X: - Memoria Hit - File: test - Tag: V1 - Pagina: 0
Query X: Acción: LEER - Dirección Física: 0 - Valor: datos
```

**Verificaciones**:
- ✅ Diferentes números de página (0, 1, 2, ...)
- ✅ Marcos válidos (0, 1, 2, ... NO -1)
- ✅ Direcciones físicas válidas (0, 4096, 8192, ... NO -1)
- ✅ Memoria Hit cuando se accede a una página ya cargada

### ❌ COMPORTAMIENTO INCORRECTO (reportado)

```
Query X: - Memoria Miss - File: test - Tag: V1 - Pagina: 0
Query X: - Memoria Add - File: test - Tag: V1 - Pagina: 0 - Marco: -1
Query X: Acción: ESCRIBIR - Dirección Física: -1 - Valor: datos

Query X: - Memoria Miss - File: test - Tag: V1 - Pagina: 0
Query X: - Memoria Add - File: test - Tag: V1 - Pagina: 0 - Marco: -1
Query X: Acción: ESCRIBIR - Dirección Física: -1 - Valor: datos
```

**Problemas**:
- ❌ Siempre página 0
- ❌ Marcos = -1
- ❌ Direcciones físicas = -1

## Cómo Medir los Reemplazos

### 1. Configurar Memoria Pequeña

Editar `worker/worker1_stable.config`:
```
CANTIDAD_MEMORIA_WORKER=256    # Solo 0 páginas (256/4096 = 0.0625)
```

Esto FORZARÁ reemplazos inmediatamente.

### 2. Ejecutar Query que Acceda a Múltiples Páginas

Ejemplo: `MEMORIA_WORKER` accede a varias páginas diferentes.

### 3. Buscar en los Logs

```bash
grep "Se reemplaza la página" worker/worker.log
```

**Ejemplo de output correcto**:
```
## Query 1: Se reemplaza la página test:V1/0 por la test:V1/2
Query 1: Se libera el Marco: 0 perteneciente al - File: test - Tag: V1
Query 1: Victima removida (tabla: 1, fisica: 1), marco 0 reutilizado
```

### 4. Verificar el Algoritmo LRU

El LRU debe reemplazar la página con `last_access` más antiguo:

```bash
grep "LRU: Seleccionada víctima" worker/worker.log
```

## Métricas Importantes

### Tasa de Hit
```
Tasa de Hit = (Memoria Hit / (Memoria Hit + Memoria Miss)) * 100
```

**Esperado**: 
- Primera ejecución: ~0% (todo son misses)
- Con accesos repetidos: >50%

### Reemplazos por Página Cargada

Si `CANTIDAD_MEMORIA_WORKER` es pequeña:
```
Reemplazos ≈ Páginas Cargadas - Capacidad de Memoria
```

Ejemplo con 128 bytes (0 páginas de 4096):
- Si se cargan 10 páginas diferentes
- Reemplazos esperados: ~10 (porque solo cabe 0 en memoria)

## Casos de Prueba Específicos

### Caso 1: Verificar Cálculo de Página

**Query**: Crear archivo de 16384 bytes y escribir en diferentes offsets

```
CREATE test:V1
TRUNCATE test:V1 16384
WRITE test:V1 0 AAAA      -> Página 0
WRITE test:V1 4096 BBBB   -> Página 1  
WRITE test:V1 8192 CCCC   -> Página 2
WRITE test:V1 12288 DDDD  -> Página 3
```

**Verificar**:
```bash
grep "Pagina:" worker/worker.log | grep -E "Pagina: [0-9]+"
```

Debería mostrar: 0, 1, 2, 3

### Caso 2: Verificar Direcciones Físicas

Con las mismas escrituras anteriores:

```bash
grep "Dirección Física:" worker/worker.log
```

**Esperado**:
```
Dirección Física: 0     (marco 0 * 4096 + offset 0)
Dirección Física: 4096  (marco 1 * 4096 + offset 0)
Dirección Física: 8192  (marco 2 * 4096 + offset 0)
Dirección Física: 12288 (marco 3 * 4096 + offset 0)
```

### Caso 3: Forzar Reemplazos

**Configuración**: `CANTIDAD_MEMORIA_WORKER=8192` (2 páginas)

**Query**:
```
WRITE test:V1 0 A      -> Página 0 (Miss, carga en marco 0)
WRITE test:V1 4096 B   -> Página 1 (Miss, carga en marco 1)
WRITE test:V1 8192 C   -> Página 2 (Miss, REEMPLAZO, LRU saca página 0)
READ test:V1 0 1       -> Página 0 (Miss otra vez, REEMPLAZO)
```

**Verificar**:
```bash
grep "Se reemplaza" worker/worker.log | wc -l
```

Debe haber 2 reemplazos.

## Comandos Rápidos de Diagnóstico

```bash
# Ver solo los problemas
grep -E "Marco: -1|Dirección Física: -1" worker/worker.log

# Contar páginas únicas accedidas
grep "Pagina:" worker/worker.log | grep -oP 'Pagina: \K\d+' | sort -u

# Ver todos los reemplazos
grep "Se reemplaza" worker/worker.log

# Estadísticas rápidas
echo "Miss: $(grep -c 'Memoria Miss' worker/worker.log)"
echo "Hit: $(grep -c 'Memoria Hit' worker/worker.log)"
echo "Reemplazos: $(grep -c 'Se reemplaza' worker/worker.log)"
```

## Resumen de Cambios en el Código

### Antes (INCORRECTO):
```c
page->frame_number = victima->frame_number;
free(victima->content);
victima->content = NULL;
victima->present = false;
```

**Problema**: La víctima permanecía en las listas con memoria corrupta

### Después (CORRECTO):
```c
int frame_reusado = victima->frame_number;
list_remove_element(page_table->pages, victima);
list_remove_element(internal_memory->physical_pages, victima);
free(victima->file_tag.file_name);
free(victima->file_tag.tag);
free(victima->content);
free(victima);
page->frame_number = frame_reusado;
```

**Mejora**: La víctima se elimina completamente antes de reutilizar su marco

## Próximos Pasos

1. **Compilar worker con los cambios**:
   ```bash
   cd worker && make clean && make
   ```

2. **Iniciar sistema**:
   ```bash
   ./iniciar_sistema.sh
   ```

3. **Ejecutar prueba con análisis**:
   ```bash
   ./ejecutar_prueba_detallada.sh MEMORIA_WORKER 5
   ```

4. **Diagnosticar resultados**:
   ```bash
   ./diagnosticar_worker.sh
   ```

Si aún ves problemas después de estos pasos, revisa:
- La función `calcular_numero_pagina()` - puede estar retornando siempre 0
- La función `asignar_marco_libre()` - puede estar retornando siempre -1
- El valor de `BLOCK_SIZE` en la configuración
