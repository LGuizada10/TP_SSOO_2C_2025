#!/bin/bash
# Script para enviar múltiples queries simultáneamente y probar el multiprocesamiento

echo "=============================================="
echo "  TEST DE QUERIES SIMULTÁNEAS"
echo "=============================================="
echo ""
echo "Enviando 5 queries simultáneamente..."
echo "- 2 x query_simple.txt"
echo "- 2 x query_memoria.txt"
echo "- 1 x query_test_lru.txt"
echo ""

QC_BIN="/home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin"
QC_CONFIG="$QC_BIN/../query_ctrl.config"

# Función para ejecutar query y mostrar resultado
run_query() {
    local query_file=$1
    local priority=$2
    local query_num=$3
    
    echo "[Query $query_num] Iniciando: $query_file (prioridad $priority)"
    
    # Ejecutar query y capturar tiempo de inicio
    start_time=$(date +%s)
    
    cd "$QC_BIN"
    ./query_control "$QC_CONFIG" "$query_file" "$priority" > "/tmp/query_${query_num}.log" 2>&1
    exit_code=$?
    
    # Capturar tiempo de finalización
    end_time=$(date +%s)
    duration=$((end_time - start_time))
    
    # Mostrar resultado
    if [ $exit_code -eq 0 ]; then
        echo "[Query $query_num] ✓ Completada: $query_file (${duration}s)"
        # Mostrar línea de finalización del log
        tail -1 "/tmp/query_${query_num}.log"
    else
        echo "[Query $query_num] ✗ ERROR: $query_file (exit code: $exit_code)"
    fi
}

# Lanzar todas las queries en paralelo
run_query "query_simple.txt" 5 1 &
PID1=$!

run_query "query_simple.txt" 3 2 &
PID2=$!

run_query "query_memoria.txt" 7 3 &
PID3=$!

run_query "query_memoria.txt" 4 4 &
PID4=$!

run_query "query_test_lru.txt" 10 5 &
PID5=$!

echo ""
echo "Esperando que todas las queries finalicen..."
echo ""

# Esperar a que todas terminen
wait $PID1 $PID2 $PID3 $PID4 $PID5

echo ""
echo "=============================================="
echo "  RESUMEN DE EJECUCIÓN"
echo "=============================================="
echo ""

# Mostrar resumen
for i in 1 2 3 4 5; do
    if [ -f "/tmp/query_${i}.log" ]; then
        echo "--- Query $i ---"
        grep "Query Finalizada" "/tmp/query_${i}.log" || echo "Sin finalización detectada"
        echo ""
    fi
done

echo "=============================================="
echo "  TEST COMPLETADO"
echo "=============================================="
echo ""
echo "Logs individuales disponibles en /tmp/query_*.log"
