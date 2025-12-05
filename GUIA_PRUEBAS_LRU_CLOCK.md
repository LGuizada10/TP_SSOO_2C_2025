# 🧪 PRUEBAS DE ALGORITMOS DE REEMPLAZO DE PÁGINAS

## 📋 Configuración del Entorno

**Memoria del Worker:** 4096 bytes (1 página)  
**Tamaño de Página:** 4096 bytes (BLOCK_SIZE)  
**Objetivo:** Forzar reemplazo de páginas al acceder a más de 1 página

---

## 🎯 PRUEBA 1: ALGORITMO LRU

### **Configuración:**
- Algoritmo: **LRU (Least Recently Used)**
- Archivo de config: `worker.config`
- Query: `query_test_lru.txt`

### **Escenario de Prueba:**

```
CREATE test_lru:VERSION1
TRUNCATE test_lru:VERSION1 16384    # 4 páginas (0, 1, 2, 3)
WRITE test_lru:VERSION1 0 Pagina_0_Primera        # Carga Página 0
WRITE test_lru:VERSION1 4096 Pagina_1_Segunda     # Carga Página 1 → REEMPLAZO (P0 es LRU)
WRITE test_lru:VERSION1 8192 Pagina_2_Tercera     # Carga Página 2 → REEMPLAZO (P1 es LRU)
WRITE test_lru:VERSION1 12288 Pagina_3_Cuarta     # Carga Página 3 → REEMPLAZO (P2 es LRU)
READ test_lru:VERSION1 0 16                       # Carga Página 0 → REEMPLAZO (P3 es LRU)
COMMIT test_lru:VERSION1
END
```

### **Ejecución:**

```bash
# Terminal 1: Iniciar sistema con LRU
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-
./iniciar_sistema.sh

# Terminal 2: Esperar 5 segundos y enviar query
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin
./query_control ../query_ctrl.config query_test_lru.txt
```

### **Logs Esperados:**

```
[INFO] Query X: - Memoria Miss - File: test_lru - Tag: VERSION1 - Pagina: 0
[INFO] Query X: - Memoria Add - File: test_lru - Tag: VERSION1 - Pagina: 0 - Marco: 0

[INFO] Query X: - Memoria Miss - File: test_lru - Tag: VERSION1 - Pagina: 1
[INFO] LRU: Seleccionada víctima página 0 del file test_lru:VERSION1
[INFO] Query X: Se reemplaza la página test_lru:VERSION1/0 por la test_lru:VERSION1/1
[INFO] Escribiendo página 0 del file test_lru:VERSION1 en storage
[INFO] Query X: Se libera el Marco: 0 perteneciente al - File: test_lru - Tag: VERSION1
[INFO] Query X: - Memoria Add - File: test_lru - Tag: VERSION1 - Pagina: 1 - Marco: 0

[INFO] Query X: - Memoria Miss - File: test_lru - Tag: VERSION1 - Pagina: 2
[INFO] LRU: Seleccionada víctima página 1 del file test_lru:VERSION1
...
```

---

## 🎯 PRUEBA 2: ALGORITMO CLOCK-M

### **Configuración:**
- Algoritmo: **CLOCK-M (Clock Modificado)**
- Archivo de config: `worker_clock.config`
- Query: `query_test_clock.txt`

### **Escenario de Prueba:**

```
CREATE test_clock:VERSION1
TRUNCATE test_clock:VERSION1 20480    # 5 páginas (0, 1, 2, 3, 4)
WRITE test_clock:VERSION1 0 Pag0_Clock           # Carga P0, clock_bit=1
WRITE test_clock:VERSION1 4096 Pag1_Clock        # Carga P1 → REEMPLAZO
WRITE test_clock:VERSION1 8192 Pag2_Clock        # Carga P2 → REEMPLAZO
READ test_clock:VERSION1 0 10                    # Carga P0 → REEMPLAZO
WRITE test_clock:VERSION1 12288 Pag3_Clock       # Carga P3 → REEMPLAZO
WRITE test_clock:VERSION1 16384 Pag4_Clock       # Carga P4 → REEMPLAZO
READ test_clock:VERSION1 4096 10                 # Carga P1 → REEMPLAZO
COMMIT test_clock:VERSION1
END
```

### **Ejecución:**

```bash
# Detener sistema anterior
pkill -f "./storage"
pkill -f "./master"
pkill -f "./worker"

# Terminal 1: Iniciar Storage y Master manualmente
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/storage/bin
./storage ../storage.config &

cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/master/bin
./master ../master.config &

# Iniciar Worker con configuración CLOCK-M
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin
./worker ../worker_clock.config 1 &

# Terminal 2: Enviar query
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin
./query_control ../query_ctrl.config query_test_clock.txt
```

### **Logs Esperados:**

```
[INFO] Query X: - Memoria Miss - File: test_clock - Tag: VERSION1 - Pagina: 0
[INFO] Query X: - Memoria Add - File: test_clock - Tag: VERSION1 - Pagina: 0 - Marco: 0

[INFO] Query X: - Memoria Miss - File: test_clock - Tag: VERSION1 - Pagina: 1
[INFO] CLOCK-M: Seleccionada víctima página 0 del file test_clock:VERSION1
[INFO] Query X: Se reemplaza la página test_clock:VERSION1/0 por la test_clock:VERSION1/1
[INFO] Escribiendo página 0 del file test_clock:VERSION1 en storage
...
```

---

## 📊 VERIFICACIÓN DE RESULTADOS

### **Logs a Revisar:**

```bash
# Ver logs del worker
tail -f /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin/worker.log

# Buscar líneas específicas de reemplazo
grep "Seleccionada víctima" /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin/worker.log
grep "Se reemplaza la página" /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin/worker.log
grep "Se libera el Marco" /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin/worker.log
grep "Escribiendo página" /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin/worker.log
```

### **Verificar Archivos en Storage:**

```bash
# Ver estructura de archivos creados
ls -la /home/utnso/storage/files/test_lru/
ls -la /home/utnso/storage/files/test_clock/

# Ver metadata
cat /home/utnso/storage/files/test_lru/VERSION1/metadata.config
cat /home/utnso/storage/files/test_clock/VERSION1/metadata.config

# Ver contenido de bloques físicos
hexdump -C /home/utnso/storage/physical_blocks/block0004.dat | head -20
hexdump -C /home/utnso/storage/physical_blocks/block0005.dat | head -20
```

---

## 🔍 ANÁLISIS DE DIFERENCIAS LRU vs CLOCK-M

### **LRU (Least Recently Used):**
- ✅ Selecciona la página con acceso más antiguo
- ✅ Requiere actualizar timestamp en cada acceso
- ✅ Siempre óptimo para minimizar page faults
- ❌ Mayor overhead por tracking de timestamps

### **CLOCK-M (Clock Modificado):**
- ✅ Usa bit de referencia (clock_bit)
- ✅ Segunda oportunidad para páginas referenciadas
- ✅ Menor overhead que LRU
- ❌ Aproximación a LRU (no siempre óptima)

### **Comportamiento Esperado:**

**LRU:**
- Selecciona páginas en orden de acceso temporal
- Ejemplo: Si accesos fueron P0→P1→P2, victima será P0

**CLOCK-M:**
- Recorre páginas en orden circular
- Da segunda oportunidad (clock_bit=0) antes de reemplazar
- Ejemplo: Si clock_bit=1, lo pone a 0 y salta a siguiente

---

## 🎯 COMANDOS RÁPIDOS

### **Prueba LRU Completa:**
```bash
# Terminal 1
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-
bash iniciar_sistema.sh

# Terminal 2 (después de 5 segundos)
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin
./query_control ../query_ctrl.config query_test_lru.txt

# Terminal 3
tail -f ../worker/bin/worker.log | grep -E "Memoria Miss|Seleccionada víctima|Se reemplaza"
```

### **Prueba CLOCK-M Completa:**
```bash
# Detener todo
pkill -f "./storage"; pkill -f "./master"; pkill -f "./worker"
sleep 2

# Terminal 1: Storage
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/storage/bin && ./storage ../storage.config &

# Terminal 2: Master
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/master/bin && ./master ../master.config &

# Terminal 3: Worker con CLOCK-M
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin && ./worker ../worker_clock.config 1 &

# Terminal 4: Query (después de 5 segundos)
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin
./query_control ../query_ctrl.config query_test_clock.txt
```

---

## ✅ CRITERIOS DE ÉXITO

### **Ambas Pruebas Deben Mostrar:**

1. ✅ **Memory Miss** en primera carga de cada página
2. ✅ **Selección de Víctima** cuando memoria está llena
3. ✅ **Reemplazo de Página** con logs de antes/después
4. ✅ **Liberación de Marco** de la página víctima
5. ✅ **Escritura en Storage** de páginas dirty (modificadas)
6. ✅ **Asignación de Marco** a la nueva página
7. ✅ **Persistencia** de todas las páginas en COMMIT

### **Diferencias Observables:**

- **LRU:** Logs muestran "LRU: Seleccionada víctima página X"
- **CLOCK-M:** Logs muestran "CLOCK-M: Seleccionada víctima página X"
- **LRU:** Selecciona basado en `last_access` timestamp
- **CLOCK-M:** Selecciona basado en `clock_bit` y puntero circular

---

## 🎊 ¡LISTO PARA PROBAR!

Ejecuta primero la **Prueba LRU**, analiza los logs, luego ejecuta la **Prueba CLOCK-M** y compara los comportamientos de selección de víctimas.
