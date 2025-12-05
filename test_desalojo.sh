#!/bin/bash

# Script para probar el desalojo por prioridad

echo "=========================================="
echo "  PRUEBA DE DESALOJO POR PRIORIDAD"
echo "=========================================="

# Limpiar logs anteriores
echo "Limpiando logs anteriores..."
rm -f master/master.log
rm -f worker/worker.log
rm -f query_control/query_control.log
rm -f storage/storage.log

# Verificar que los binarios existen
if [ ! -f "master/bin/master" ]; then
    echo "Error: master/bin/master no existe. Compilar primero."
    exit 1
fi

if [ ! -f "worker/bin/worker" ]; then
    echo "Error: worker/bin/worker no existe. Compilar primero."
    exit 1
fi

if [ ! -f "storage/bin/storage" ]; then
    echo "Error: storage/bin/storage no existe. Compilar primero."
    exit 1
fi

if [ ! -f "query_control/bin/query_control" ]; then
    echo "Error: query_control/bin/query_control no existe. Compilar primero."
    exit 1
fi

echo ""
echo "Iniciando módulos..."
echo ""

# Iniciar Storage
echo "1. Iniciando Storage..."
cd storage
./bin/storage storage_stable.config > /dev/null 2>&1 &
STORAGE_PID=$!
cd ..
sleep 2

# Iniciar Master con PRIORIDADES
echo "2. Iniciando Master (algoritmo PRIORIDADES)..."
cd master
./bin/master master_plani_aging.config > /dev/null 2>&1 &
MASTER_PID=$!
cd ..
sleep 2

# Iniciar un solo Worker
echo "3. Iniciando Worker 1..."
cd worker
./bin/worker worker1_stable.config 1 > /dev/null 2>&1 &
WORKER1_PID=$!
cd ..
sleep 2

echo ""
echo "=========================================="
echo "  ESCENARIO DE PRUEBA:"
echo "  1. Enviar query LARGA con prioridad 5"
echo "  2. Esperar 3 segundos"
echo "  3. Enviar query CORTA con prioridad 1 (desaloja)"
echo "=========================================="
echo ""

# Enviar primera query (baja prioridad = número alto)
echo "Enviando Query 1 (prioridad 5 - BAJA)..."
cd query_control
echo "query_larga.txt 5" | ./bin/query_control query_control.config > /dev/null 2>&1 &
QC1_PID=$!
cd ..

# Esperar un poco para que la query empiece a ejecutarse
sleep 3

# Enviar segunda query (alta prioridad = número bajo)
echo "Enviando Query 2 (prioridad 1 - ALTA) - Debería desalojar Query 1..."
cd query_control
echo "query_test.txt 1" | ./bin/query_control query_control.config > /dev/null 2>&1 &
QC2_PID=$!
cd ..

# Esperar a que las queries terminen
echo ""
echo "Esperando 10 segundos para que terminen las ejecuciones..."
sleep 10

echo ""
echo "=========================================="
echo "  RESULTADOS - LOGS DEL WORKER"
echo "=========================================="
echo ""

# Buscar evidencia de desalojo en los logs
if grep -q "Desalojada por pedido del Master" worker/worker.log; then
    echo "✓ DESALOJO DETECTADO en worker.log:"
    echo ""
    grep "Desalojada por pedido del Master" worker/worker.log
    echo ""
else
    echo "✗ NO SE DETECTÓ DESALOJO en worker.log"
    echo ""
fi

echo "----------------------------------------"
echo "Log de FLUSHes realizados:"
echo ""
grep "FLUSH" worker/worker.log | tail -10

echo ""
echo "----------------------------------------"
echo "Log de Queries recibidas:"
echo ""
grep "Se recibe la Query" worker/worker.log

echo ""
echo "=========================================="
echo "  LOGS DEL MASTER"
echo "=========================================="
echo ""

if grep -q "DESALOJO" master/master.log; then
    echo "✓ DESALOJO DETECTADO en master.log:"
    echo ""
    grep "DESALOJO" master/master.log
    echo ""
else
    echo "✗ NO SE DETECTÓ DESALOJO en master.log"
    echo ""
fi

echo "----------------------------------------"
echo "Log de asignaciones de queries:"
echo ""
grep "Se envía la Query" master/master.log

echo ""
echo "=========================================="
echo "  Finalizando procesos..."
echo "=========================================="

# Terminar todos los procesos
kill $STORAGE_PID $MASTER_PID $WORKER1_PID $QC1_PID $QC2_PID 2>/dev/null
sleep 1
killall -9 storage master worker query_control 2>/dev/null

echo ""
echo "Prueba completada. Revisa los logs para más detalles:"
echo "  - master/master.log"
echo "  - worker/worker.log"
echo "  - storage/storage.log"
echo ""
