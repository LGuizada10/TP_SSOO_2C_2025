# GUÍA DE PRUEBA DEL WORKER

## 1. INICIAR EL SISTEMA

### Opción A: Manual (en terminales separadas)

**Terminal 1 - Storage:**
```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/storage/bin
./storage ../storage.config
```

**Terminal 2 - Master:**
```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/master/bin
./master ../master.config
```

**Terminal 3 - Worker:**
```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin
./worker ../worker.config 1
```

### Opción B: Automático (un solo comando)

```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-
./iniciar_sistema.sh
```

---

## 2. ENVIAR QUERIES DE PRUEBA

Una vez que todo esté corriendo, en una **nueva terminal**:

### Prueba 1: Query Simple
```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin
./query_control ../query_ctrl.config query_simple.txt
```

**Qué prueba:**
- CREATE de archivo
- TRUNCATE para asignar tamaño
- WRITE para escribir datos
- READ para leer datos
- COMMIT para confirmar cambios

---

### Prueba 2: Query Completa (Gestión de Memoria)
```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin
./query_control ../query_ctrl.config query_completa.txt
```

**Qué prueba:**
- Múltiples páginas de memoria (cruza límite de 4KB)
- Algoritmo de reemplazo de páginas
- TAG para crear versiones
- FLUSH para persistir datos
- DELETE para limpiar memoria

---

### Prueba 3: Query de Memoria Intensiva
```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin
./query_control ../query_ctrl.config query_memoria.txt
```

**Qué prueba:**
- Accesos a diferentes offsets en una página
- Retardo de memoria (RETARDO_MEMORIA=1500ms)
- Logs obligatorios de direcciones físicas

---

## 3. QUÉ LOGS OBSERVAR

### En el Worker:
```
[INFO] Worker iniciado correctamente
[INFO] Conectandose al Storage
[INFO] Recibi mensaje del STORAGE: ...
[INFO] Memoria interna inicializada. Tamaño: 4096 bytes, Páginas disponibles: 1
[INFO] Conectandose al Master
[INFO] ## Query X: Se recibe la Query. El path de operaciones es: ...
[INFO] ## Query X: FETCH - Program Counter: 0 - CREATE archivo1:TAG1
[INFO] ## Query X: - Instrucción realizada: CREATE archivo1:TAG1
[INFO] Query X: Acción: ESCRIBIR - Dirección Física: X - Valor: Hola
[INFO] Query X: Acción: LEER - Dirección Física: X - Valor: Hola
```

### En el Storage:
```
[INFO] SE CREA EL SERVIDOR STORAGE
[INFO] FileSystem inicializado correctamente
[INFO] Recibi mensaje del worker con Hola storage, soy el worker
[INFO] Se crea el directorio fisico del file archivo1 en ...
```

### En el Master:
```
[INFO] Iniciando Master
[INFO] Esperando conexión de clientes...
[INFO] Worker conectado con ID: 1
```

---

## 4. VERIFICAR RESULTADOS

### Logs del Worker:
```bash
tail -f /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin/worker.log
```

### Logs del Storage:
```bash
tail -f /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/storage/bin/storage.log
```

### Logs del Master:
```bash
tail -f /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/master/bin/master.log
```

### Ver archivos creados en Storage:
```bash
tree /home/utnso/storage/
```

---

## 5. DETENER EL SISTEMA

Si usaste el script automático:
```bash
# Presiona Ctrl+C en la terminal donde corre iniciar_sistema.sh
```

Si iniciaste manual:
```bash
# Presiona Ctrl+C en cada terminal
# O usa:
pkill -f "./storage"
pkill -f "./master"
pkill -f "./worker"
```

---

## 6. LIMPIAR PARA NUEVA PRUEBA

Para empezar desde cero:
```bash
# Opción 1: Cambiar FRESH_START=TRUE en storage.config (ya está así)
# El storage borrará todo automáticamente al iniciar

# Opción 2: Borrar manualmente
sudo rm -rf /home/utnso/storage/*
```

---

## 7. CASOS DE PRUEBA ESPECÍFICOS

### Probar Algoritmo LRU:
Modifica `worker.config`:
```
ALGORITMO_REEMPLAZO=LRU
TAM_MEMORIA=4096  # Solo 1 página
```

Luego crea una query con 3+ páginas para forzar reemplazo.

### Probar Algoritmo CLOCK-M:
Modifica `worker.config`:
```
ALGORITMO_REEMPLAZO=CLOCK-M
```

---

## 8. TROUBLESHOOTING

**Error: "No se pudo encontrar la config"**
- Verifica que estás ejecutando desde el directorio `bin/`
- Usa ruta relativa: `../worker.config`

**Error: "Connection refused"**
- Verifica que storage y master estén corriendo primero
- Verifica puertos en los archivos .config (9001, 9002)

**Error: División por cero en storage**
- Verifica que existe `/home/utnso/storage/superblock.config`
- Contenido: `FS_SIZE=10485760` y `BLOCK_SIZE=4096`

---

## 9. MÉTRICAS A OBSERVAR

1. **Page Faults:** Cuántas veces se cargó una página desde storage
2. **Victim Selection:** Qué algoritmo selecciona víctimas (LRU vs CLOCK-M)
3. **Dirty Pages:** Cuántas páginas modificadas se escribieron en FLUSH
4. **Tiempo de operaciones:** Retardos configurados funcionando

---

## ARCHIVO DE QUERIES PERSONALIZADAS

Puedes crear tus propias queries en `/home/utnso/queries/`:

```bash
nano /home/utnso/queries/mi_prueba.txt
```

Formato:
```
CREATE file:tag
TRUNCATE file:tag SIZE
WRITE file:tag ADDRESS DATA
READ file:tag ADDRESS SIZE
TAG file:tag1 file:tag2
COMMIT file:tag
FLUSH file:tag
DELETE file:tag
END
```
