# ✅ TODO FUNCIONANDO - GUÍA RÁPIDA

## 🎉 SISTEMA COMPLETO Y CORREGIDO

Todas las correcciones han sido aplicadas con éxito:
- ✅ Storage funcionando (superblock.config creado)
- ✅ Worker funcionando (asume BLOCK_SIZE correctamente)
- ✅ Query Control funcionando (validación de argumentos + prioridad opcional)

---

## 🚀 INICIO RÁPIDO

### **Opción 1: Script Automático**
```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-
./iniciar_sistema.sh
```

Esto inicia Storage → Master → Worker automáticamente.
Presiona `Ctrl+C` para detener todo.

---

### **Opción 2: Manual (4 Terminales)**

```bash
# Terminal 1: Storage
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/storage/bin
./storage ../storage.config

# Terminal 2: Master  
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/master/bin
./master ../master.config

# Terminal 3: Worker
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin
./worker ../worker.config 1

# Terminal 4: Enviar Query
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin
./query_control ../query_ctrl.config query_simple.txt
```

**Nota:** La prioridad es opcional, por defecto es 1.

---

## 📤 ENVIAR QUERIES

### **Forma Fácil (con script):**
```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-

# Query simple (prioridad 1 por defecto)
./enviar_query.sh query_simple.txt

# Query con prioridad específica
./enviar_query.sh query_completa.txt 5

# Query de memoria
./enviar_query.sh query_memoria.txt
```

### **Forma Manual:**
```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin

# Con prioridad por defecto (1)
./query_control ../query_ctrl.config query_simple.txt

# Con prioridad específica
./query_control ../query_ctrl.config query_completa.txt 5
```

---

## 📁 QUERIES DISPONIBLES

| Query | Descripción | Ubicación |
|-------|-------------|-----------|
| `query_simple.txt` | Operaciones básicas (CREATE, WRITE, READ, COMMIT) | `/home/utnso/queries/` |
| `query_completa.txt` | Gestión avanzada (múltiples páginas, TAG, FLUSH, DELETE) | `/home/utnso/queries/` |
| `query_memoria.txt` | Accesos a diferentes offsets, prueba de retardo | `/home/utnso/queries/` |

---

## 🔍 VER LOGS EN TIEMPO REAL

```bash
# Worker
tail -f /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/worker/bin/worker.log

# Storage
tail -f /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/storage/bin/storage.log

# Master
tail -f /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/master/bin/master.log
```

---

## 🧪 LOGS ESPERADOS DEL WORKER

Cuando ejecutes una query, deberías ver en el worker:

```
[INFO] Worker 1 iniciado correctamente
[INFO] ## Query 1: Se recibe la Query. El path de operaciones es: query_simple.txt
[INFO] ## Query 1: FETCH - Program Counter: 0 - CREATE archivo1:TAG1
[INFO] CREATE archivo1:TAG1
[INFO] ## Query 1: - Instrucción realizada: CREATE archivo1:TAG1
[INFO] ## Query 1: FETCH - Program Counter: 1 - WRITE archivo1:TAG1 0 Hola
[INFO] WRITE archivo1:TAG1 0 Hola
[INFO] Query 1: Acción: ESCRIBIR - Dirección Física: 0 - Valor: Hola
[INFO] ## Query 1: - Instrucción realizada: WRITE archivo1:TAG1 0 Hola
[INFO] ## Query 1: FETCH - Program Counter: 2 - READ archivo1:TAG1 0 4
[INFO] READ archivo1:TAG1 0 4
[INFO] Query 1: Acción: LEER - Dirección Física: 0 - Valor: Hola
[INFO] Query 1 finalizada
```

---

## 🗂️ VERIFICAR ARCHIVOS CREADOS

```bash
tree /home/utnso/storage/
```

Deberías ver:
```
/home/utnso/storage/
├── bitmap.bin
├── blocks_hash_index.config
├── files/
│   ├── initial_file/BASE/
│   └── archivo1/TAG1/  ← Creado por query_simple.txt
├── physical_blocks/
│   └── block0000.dat
└── superblock.config
```

---

## 🧹 LIMPIAR Y REINICIAR

```bash
# Si usaste el script automático:
# Presiona Ctrl+C para detener

# Para limpiar datos y empezar de nuevo:
# El storage limpia automáticamente con FRESH_START=TRUE
# Solo reinicia el storage:
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/storage/bin
./storage ../storage.config
```

---

## ⚙️ PRUEBAS ESPECÍFICAS

### Test 1: Algoritmo LRU
Edita `worker/worker.config`:
```
ALGORITMO_REEMPLAZO=LRU
TAM_MEMORIA=4096  # Solo 1 página para forzar reemplazos
```

### Test 2: Algoritmo CLOCK-M
Edita `worker/worker.config`:
```
ALGORITMO_REEMPLAZO=CLOCK-M
TAM_MEMORIA=8192  # 2 páginas
```

### Test 3: Retardo de Memoria
Edita `worker/worker.config`:
```
RETARDO_MEMORIA=3000  # 3 segundos por acceso
```

Observa los logs del worker para ver los retardos.

---

## ❓ TROUBLESHOOTING

### **Error: "Uso: ./query_control ..."**
✅ Ahora está corregido. Puedes ejecutar sin prioridad:
```bash
./query_control ../query_ctrl.config query_simple.txt
```

### **Error: "Connection refused"**
✅ Asegúrate de que storage y master estén corriendo primero.

### **Error: "No se pudo abrir el archivo de query"**
✅ Verifica que el archivo esté en `/home/utnso/queries/`:
```bash
ls /home/utnso/queries/
```

---

## 📊 CHECKLIST FINAL

- [x] Storage compilado y funcionando
- [x] Master compilado y funcionando  
- [x] Worker compilado y funcionando
- [x] Query Control compilado y funcionando
- [x] Worker se conecta a Storage correctamente
- [x] Worker se conecta a Master correctamente
- [x] Worker recibe y procesa queries
- [x] Sistema completo funciona end-to-end
- [x] Prioridad opcional en query_control
- [x] Scripts de ayuda creados
- [x] Documentación completa

---

## 🎓 DOCUMENTACIÓN ADICIONAL

- `README_SISTEMA_COMPLETO.md` - Documentación detallada del sistema
- `GUIA_PRUEBAS.md` - Guía completa de testing
- `DIAGNOSTICO_COMPLETO.md` - Análisis de problemas resueltos
- `iniciar_sistema.sh` - Script para iniciar todos los módulos
- `enviar_query.sh` - Script para enviar queries fácilmente

---

## 🏆 ¡LISTO PARA USAR!

Todo el sistema está funcionando correctamente. Ahora puedes:

1. ✅ Iniciar todos los módulos
2. ✅ Enviar queries
3. ✅ Ver logs en tiempo real
4. ✅ Probar diferentes algoritmos (LRU, CLOCK-M)
5. ✅ Verificar el correcto funcionamiento del worker

**¡Felicitaciones! El sistema está completo. 🎉**

---

## 💡 TIP RÁPIDO

Para una prueba completa rápida:

```bash
# Terminal 1: Iniciar sistema
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-
./iniciar_sistema.sh

# Terminal 2: Enviar query (después de 3 segundos)
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-
./enviar_query.sh query_simple.txt

# Terminal 3: Ver logs del worker
tail -f worker/bin/worker.log
```

¡Disfruta probando tu sistema! 🚀
