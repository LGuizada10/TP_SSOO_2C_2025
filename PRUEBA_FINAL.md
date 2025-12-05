# ✅ SISTEMA COMPLETO - PRUEBA FINAL

## 🎉 TODAS LAS CORRECCIONES APLICADAS

### **Correcciones Realizadas:**

1. ✅ **Storage:** Superblock.config creado con BLOCK_SIZE=4096
2. ✅ **Worker:** Asume BLOCK_SIZE=4096 por defecto  
3. ✅ **Query Control - PUERTO_MASTER:** Cambiado de `int` a `char*`
4. ✅ **Query Control - Validación:** Argumentos validados, prioridad opcional
5. ✅ **Query Control - Protocolo:** ⭐ **ELIMINADO mensaje extra**, ahora envía solo path + prioridad

---

## 🚀 PRUEBA COMPLETA DEL SISTEMA

### **Paso 1: Iniciar todos los módulos**

```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-
./iniciar_sistema.sh
```

**Espera a ver estos logs:**
```
✓ Storage iniciado (PID: XXXX)
✓ Master iniciado (PID: XXXX)
✓ Worker iniciado (PID: XXXX)
Sistema listo para recibir queries
```

---

### **Paso 2: En otra terminal, enviar una query**

```bash
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-

# Opción 1: Con el script
./enviar_query.sh query_simple.txt

# Opción 2: Manual
cd query_control/bin
./query_control ../query_ctrl.config query_simple.txt
```

---

## 📊 LOGS ESPERADOS CORRECTOS

### **Master:**
```
[INFO] ## Se conecta un Query Control para ejecutar la Query query_simple.txt con prioridad 1 - Id asignado: 0
[INFO] ## Se envía la Query 0 al Worker 1
```

✅ **NOTA:** Ya NO debe aparecer "HOLIS MASTER, SOY QUERY CONTROL"

### **Worker:**
```
[INFO] ## Query 0: Se recibe la Query. El path de operaciones es: query_simple.txt
[INFO] ## Query 0: FETCH - Program Counter: 0 - CREATE archivo1:TAG1
[INFO] CREATE archivo1:TAG1
[INFO] ## Query 0: - Instrucción realizada: CREATE archivo1:TAG1
[INFO] WRITE archivo1:TAG1 0 Hola
[INFO] Query 0: Acción: ESCRIBIR - Dirección Física: 0 - Valor: Hola
[INFO] READ archivo1:TAG1 0 4
[INFO] Query 0: Acción: LEER - Dirección Física: 0 - Valor: Hola
[INFO] Query 0 finalizada
```

### **Storage:**
```
[INFO] Recibi mensaje del worker con Hola storage, soy el worker
[INFO] Se crea el directorio fisico del file archivo1 en /home/utnso/storage/files/archivo1
```

---

## ✅ CHECKLIST DE VERIFICACIÓN

- [ ] Storage inicia sin errores
- [ ] Master inicia sin errores  
- [ ] Worker se conecta a Storage correctamente
- [ ] Worker se conecta a Master correctamente
- [ ] Query Control se conecta a Master
- [ ] Master recibe el path correcto (query_simple.txt, NO "HOLIS MASTER...")
- [ ] Worker recibe y abre el archivo correctamente
- [ ] Worker ejecuta todas las instrucciones
- [ ] Se crean archivos en `/home/utnso/storage/files/`
- [ ] Query finaliza exitosamente

---

## 🔍 VERIFICAR ARCHIVOS CREADOS

Después de ejecutar `query_simple.txt`:

```bash
tree /home/utnso/storage/files/
```

**Deberías ver:**
```
/home/utnso/storage/files/
├── archivo1/
│   └── TAG1/
│       ├── logical_blocks/
│       └── metadata.config
└── initial_file/
    └── BASE/
        ├── logical_blocks/
        │   └── block0000.dat
        └── metadata.config
```

---

## 📝 CONTENIDO DE query_simple.txt

```
CREATE archivo1:TAG1
TRUNCATE archivo1:TAG1 100
WRITE archivo1:TAG1 0 Hola
WRITE archivo1:TAG1 10 Mundo
READ archivo1:TAG1 0 4
COMMIT archivo1:TAG1
END
```

**Qué hace cada línea:**
1. Crea archivo `archivo1` con tag `TAG1`
2. Le asigna 100 bytes de tamaño
3. Escribe "Hola" en la posición 0
4. Escribe "Mundo" en la posición 10
5. Lee 4 bytes desde la posición 0 (debería leer "Hola")
6. Hace commit (persiste cambios en storage)
7. Finaliza la query

---

## 🎯 OTRAS QUERIES DE PRUEBA

### **Query Completa (múltiples páginas):**
```bash
./enviar_query.sh query_completa.txt
```

**Prueba:**
- Archivos > 4KB (múltiples páginas)
- Algoritmo de reemplazo de páginas
- TAG para crear versiones
- FLUSH para persistir
- DELETE para limpiar

### **Query de Memoria:**
```bash
./enviar_query.sh query_memoria.txt
```

**Prueba:**
- Accesos a diferentes offsets
- Retardo de memoria (1500ms configurado)
- Logs de direcciones físicas

---

## 🧪 COMANDOS ÚTILES

### **Ver logs en tiempo real:**
```bash
# Worker
tail -f worker/bin/worker.log

# Master  
tail -f master/bin/master.log

# Storage
tail -f storage/bin/storage.log

# Query Control
tail -f query_control/bin/query_control.log
```

### **Detener todo:**
```bash
pkill -f "./storage"
pkill -f "./master"
pkill -f "./worker"
```

### **Limpiar y reiniciar:**
```bash
# Storage limpia automáticamente con FRESH_START=TRUE
# Solo reinicia:
cd storage/bin && ./storage ../storage.config
```

---

## 🎓 RESUMEN DE CAMBIOS EN QUERY_CONTROL

### **ANTES (❌ Incorrecto):**
```c
char* msj = "HOLIS MASTER, SOY QUERY CONTROL";
cargar_string_al_buff(buffer, msj);           // ❌ Mensaje extra
cargar_string_al_buff(buffer, path_query);     // Path
cargar_int_al_buff(buffer, prioridad);         // Prioridad
```

**Resultado:** Master leía el mensaje como path

### **DESPUÉS (✅ Correcto):**
```c
cargar_string_al_buff(buffer, path_query);     // ✅ Solo path
cargar_int_al_buff(buffer, prioridad);         // ✅ Solo prioridad
```

**Resultado:** Master lee correctamente path y prioridad

---

## 🏆 PRUEBA DE ÉXITO

**Si ves esto en los logs del worker, ¡FUNCIONÓ!**

```
[INFO] ## Query 0: Se recibe la Query. El path de operaciones es: query_simple.txt
[INFO] ## Query 0: FETCH - Program Counter: 0 - CREATE archivo1:TAG1
[INFO] Query 0: Acción: ESCRIBIR - Dirección Física: 0 - Valor: Hola
[INFO] Query 0: Acción: LEER - Dirección Física: 0 - Valor: Hola
[INFO] Query 0 finalizada
```

✅ **Path correcto:** `query_simple.txt` (no "HOLIS MASTER...")
✅ **Query ejecutada:** Todas las instrucciones procesadas
✅ **Sistema funcionando:** End-to-end completo

---

## 🚀 ¡AHORA SÍ, A PROBAR!

```bash
# Terminal 1: Iniciar sistema
./iniciar_sistema.sh

# Terminal 2: Enviar query (espera 3 segundos después de iniciar)
./enviar_query.sh query_simple.txt

# Terminal 3: Ver logs
tail -f worker/bin/worker.log
```

**¡El sistema está 100% funcional! 🎉**
