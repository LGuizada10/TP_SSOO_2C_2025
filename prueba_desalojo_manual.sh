#!/bin/bash

echo "=============================================="
echo "  PRUEBA MANUAL DE DESALOJO POR PRIORIDAD"
echo "=============================================="
echo ""
echo "ESCENARIO:"
echo "  - Iniciar sistema con 1 solo worker"
echo "  - Enviar query LENTA con prioridad BAJA (5)"
echo "  - Mientras ejecuta, enviar query RAPIDA con prioridad ALTA (0)"
echo "  - La query rápida debería DESALOJAR a la lenta"
echo ""
echo "=============================================="
echo ""

# Verificar que query_control esté compilado
if [ ! -f "query_control/bin/query_ctrl" ]; then
    echo "❌ ERROR: query_control no está compilado"
    echo "   Ejecuta: cd query_control && make"
    exit 1
fi

# Matar procesos anteriores
echo "1. Limpiando procesos anteriores..."
killall -9 storage master worker query_ctrl 2>/dev/null
sleep 1

# Limpiar logs
rm -f storage/storage.log master/master.log worker/worker.log

echo "2. Iniciando Storage..."
cd storage
./bin/storage storage_stable.config > /dev/null 2>&1 &
STORAGE_PID=$!
cd ..
sleep 2

echo "3. Iniciando Master (PRIORIDADES)..."
cd master
./bin/master master_plani_aging.config > /dev/null 2>&1 &
MASTER_PID=$!
cd ..
sleep 2

echo "4. Iniciando 1 Worker..."
cd worker
./bin/worker worker1_stable.config 1 > /dev/null 2>&1 &
WORKER_PID=$!
cd ..
sleep 2

echo ""
echo "=============================================="
echo "  SISTEMA LISTO"
echo "=============================================="
echo ""
echo "Ahora ejecuta en OTRA TERMINAL:"
echo ""
echo "# Terminal 1: Enviar query LENTA con prioridad BAJA (5)"
echo "cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control"
echo "echo 'query_desalojo_lenta.txt 5' | ./bin/query_ctrl query_ctrl.config"
echo ""
echo "# ESPERA 2 SEGUNDOS y luego en Terminal 2:"
echo "cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control"
echo "echo 'query_desalojo_rapida.txt 0' | ./bin/query_ctrl query_ctrl.config"
echo ""
echo "=============================================="
echo ""
echo "Para ver los logs en tiempo real, abre otra terminal:"
echo "  tail -f worker/worker.log"
echo "  tail -f master/master.log"
echo ""
echo "Presiona ENTER cuando hayas terminado las pruebas..."
read

echo ""
echo "Mostrando evidencia de DESALOJO en logs..."
echo ""
echo "========== WORKER LOG =========="
if grep -q "Desalojada por pedido del Master" worker/worker.log; then
    echo "✅ DESALOJO DETECTADO:"
    grep "Desalojada\|FLUSH\|Desalojo" worker/worker.log
else
    echo "❌ NO SE DETECTÓ DESALOJO"
fi

echo ""
echo "========== MASTER LOG =========="
if grep -q "DESALOJO" master/master.log; then
    echo "✅ DESALOJO DETECTADO:"
    grep "DESALOJO\|desaloj" master/master.log
else
    echo "❌ NO SE DETECTÓ DESALOJO"
fi

echo ""
echo "Deteniendo sistema..."
kill $STORAGE_PID $MASTER_PID $WORKER_PID 2>/dev/null
killall -9 storage master worker 2>/dev/null

echo "✓ Sistema detenido"
