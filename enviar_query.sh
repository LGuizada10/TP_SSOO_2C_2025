#!/bin/bash
# Script para enviar queries al master de forma fácil

QUERY_CONTROL_BIN="/home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin/query_control"
CONFIG="../query_ctrl.config"

# Verificar argumentos
if [ $# -lt 1 ]; then
    echo "Uso: $0 <archivo_query> [prioridad]"
    echo ""
    echo "Ejemplos:"
    echo "  $0 query_simple.txt          # Prioridad por defecto (1)"
    echo "  $0 query_completa.txt 5      # Prioridad 5"
    echo ""
    echo "Queries disponibles en /home/tobiasrf22/queries/:"
    ls -1 /home/tobiasrf22/queries/*.txt 2>/dev/null | xargs -n1 basename
    exit 1
fi

QUERY_FILE="$1"
PRIORIDAD="${2:-}"  # Dejar vacío para que query_control use su default

echo "📤 Enviando query: $QUERY_FILE"
if [ -n "$PRIORIDAD" ]; then
    echo "🎯 Prioridad: $PRIORIDAD"
else
    echo "🎯 Prioridad: 1 (por defecto)"
fi
echo ""

cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin

# Ejecutar query_control (con o sin prioridad explícita)
if [ -n "$PRIORIDAD" ]; then
    $QUERY_CONTROL_BIN $CONFIG "$QUERY_FILE" "$PRIORIDAD"
else
    $QUERY_CONTROL_BIN $CONFIG "$QUERY_FILE"
fi
