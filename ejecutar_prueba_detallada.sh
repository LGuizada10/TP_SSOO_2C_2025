#!/bin/bash

# Script para ejecutar una prueba individual con análisis detallado

if [ $# -lt 1 ]; then
    echo "Uso: $0 <nombre_query> [prioridad]"
    echo ""
    echo "Queries disponibles:"
    ls -1 queries/ | grep -v ":Zone.Identifier"
    exit 1
fi

QUERY_NAME=$1
PRIORIDAD=${2:-5}
QUERY_FILE="queries/${QUERY_NAME}"
BASE_DIR="/home/tobiasrf22/tp-2025-2c-BaaaaaastA-"

# Colores
BLUE='\033[0;34m'
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
NC='\033[0m'

if [ ! -f "$QUERY_FILE" ]; then
    echo -e "${RED}Error: Query '${QUERY_NAME}' no encontrada en queries/${NC}"
    exit 1
fi

# Verificar que el sistema esté corriendo
if ! pgrep -x "storage" > /dev/null || ! pgrep -x "master" > /dev/null; then
    echo -e "${RED}ERROR: El sistema no está corriendo. Ejecuta primero ./iniciar_sistema.sh${NC}"
    exit 1
fi

# Verificar que el sistema esté corriendo
if ! pgrep -x "storage" > /dev/null || ! pgrep -x "master" > /dev/null; then
    echo -e "${RED}ERROR: El sistema no está corriendo. Ejecuta primero ./iniciar_sistema.sh${NC}"
    exit 1
fi

echo -e "${BLUE}╔════════════════════════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║          EJECUCIÓN DE PRUEBA DETALLADA                    ║${NC}"
echo -e "${BLUE}╚════════════════════════════════════════════════════════════╝${NC}"
echo ""
echo -e "${CYAN}Query:${NC} ${QUERY_NAME}"
echo -e "${CYAN}Prioridad:${NC} ${PRIORIDAD}"
echo ""

# Mostrar contenido de la query
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
echo -e "${YELLOW}Contenido de la query:${NC}"
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
cat "$QUERY_FILE" | nl -w2 -s'. '
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
echo ""

# Limpiar logs anteriores
> $BASE_DIR/worker/worker.log 2>/dev/null || true
> $BASE_DIR/master/master.log 2>/dev/null || true

echo -e "${CYAN}Iniciando monitoreo de logs...${NC}"
echo ""

# Crear archivo temporal para capturar logs del worker
TEMP_WORKER_LOG=$(mktemp)
TEMP_MASTER_LOG=$(mktemp)

# Iniciar captura de logs en background
tail -f $BASE_DIR/worker/worker.log 2>/dev/null > $TEMP_WORKER_LOG &
TAIL_WORKER_PID=$!

tail -f $BASE_DIR/master/master.log 2>/dev/null > $TEMP_MASTER_LOG &
TAIL_MASTER_PID=$!

# Esperar un poco para que los tail estén listos
sleep 0.5

# Ejecutar la query
echo -e "${GREEN}▶ Ejecutando query...${NC}"
echo ""

cd $BASE_DIR/query_control/bin
START_TIME=$(date +%s)
# Pasar solo el nombre del archivo, sin "queries/"
./query_control $BASE_DIR/query_control/query_ctrl.config "${QUERY_NAME}" ${PRIORIDAD}
EXIT_CODE=$?
END_TIME=$(date +%s)
DURATION=$((END_TIME - START_TIME))
cd $BASE_DIR

# Detener captura de logs
sleep 2  # Esperar a que se escriban los últimos logs
kill $TAIL_WORKER_PID 2>/dev/null
kill $TAIL_MASTER_PID 2>/dev/null

echo ""
echo -e "${BLUE}╔════════════════════════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║                    RESULTADOS                              ║${NC}"
echo -e "${BLUE}╚════════════════════════════════════════════════════════════╝${NC}"
echo ""

if [ $EXIT_CODE -eq 0 ]; then
    echo -e "${GREEN}✓ Query completada exitosamente${NC}"
else
    echo -e "${RED}✗ Query falló (código: ${EXIT_CODE})${NC}"
fi
echo -e "${CYAN}Tiempo de ejecución:${NC} ${DURATION} segundos"
echo ""

# Analizar logs del Worker
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
echo -e "${YELLOW}ANÁLISIS DE MEMORIA DEL WORKER:${NC}"
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"

# Contar eventos importantes
MEMORIA_MISS=$(grep -c "Memoria Miss" $TEMP_WORKER_LOG 2>/dev/null || echo "0")
MEMORIA_HIT=$(grep -c "Memoria Hit" $TEMP_WORKER_LOG 2>/dev/null || echo "0")
MEMORIA_ADD=$(grep -c "Memoria Add" $TEMP_WORKER_LOG 2>/dev/null || echo "0")
REEMPLAZOS=$(grep -c "Se reemplaza la página" $TEMP_WORKER_LOG 2>/dev/null || echo "0")
WRITES=$(grep -c "Acción: ESCRIBIR" $TEMP_WORKER_LOG 2>/dev/null || echo "0")
READS=$(grep -c "Acción: LEER" $TEMP_WORKER_LOG 2>/dev/null || echo "0")

echo -e "${CYAN}Memoria Miss:${NC} $MEMORIA_MISS"
echo -e "${CYAN}Memoria Hit:${NC} $MEMORIA_HIT"
echo -e "${CYAN}Páginas cargadas:${NC} $MEMORIA_ADD"
echo -e "${CYAN}Reemplazos de página:${NC} $REEMPLAZOS"
echo -e "${CYAN}Escrituras:${NC} $WRITES"
echo -e "${CYAN}Lecturas:${NC} $READS"

if [ $MEMORIA_MISS -gt 0 ] || [ $MEMORIA_HIT -gt 0 ]; then
    TOTAL_ACCESOS=$((MEMORIA_MISS + MEMORIA_HIT))
    if [ $TOTAL_ACCESOS -gt 0 ]; then
        HIT_RATE=$(awk "BEGIN {printf \"%.2f\", ($MEMORIA_HIT * 100.0) / $TOTAL_ACCESOS}")
        echo -e "${CYAN}Tasa de Hit:${NC} ${HIT_RATE}%"
    fi
fi

echo ""

# Mostrar asignaciones de marcos
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
echo -e "${YELLOW}ASIGNACIONES DE MARCOS:${NC}"
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
grep "Se asigna el Marco:" $TEMP_WORKER_LOG 2>/dev/null | head -20
echo ""

# Mostrar reemplazos de página (si hubo)
if [ $REEMPLAZOS -gt 0 ]; then
    echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
    echo -e "${YELLOW}REEMPLAZOS DE PÁGINA (LRU):${NC}"
    echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
    grep "Se reemplaza la página" $TEMP_WORKER_LOG 2>/dev/null
    echo ""
fi

# Mostrar direcciones físicas calculadas
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
echo -e "${YELLOW}DIRECCIONES FÍSICAS:${NC}"
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
grep -E "Acción: (ESCRIBIR|LEER) - Dirección Física:" $TEMP_WORKER_LOG 2>/dev/null | head -20
echo ""

# Verificar si hay direcciones físicas incorrectas
DIRECCIONES_INVALIDAS=$(grep "Dirección Física: -1" $TEMP_WORKER_LOG 2>/dev/null | wc -l)
if [ $DIRECCIONES_INVALIDAS -gt 0 ]; then
    echo -e "${RED}⚠ ADVERTENCIA: Se encontraron $DIRECCIONES_INVALIDAS direcciones físicas inválidas (-1)${NC}"
    echo ""
fi

# Mostrar errores si los hay
ERRORES=$(grep -i "\[ERROR\]" $TEMP_WORKER_LOG 2>/dev/null | wc -l)
if [ $ERRORES -gt 0 ]; then
    echo -e "${RED}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
    echo -e "${RED}ERRORES ENCONTRADOS:${NC}"
    echo -e "${RED}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
    grep -i "\[ERROR\]" $TEMP_WORKER_LOG 2>/dev/null
    echo ""
fi

# Información del Master
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
echo -e "${YELLOW}INFORMACIÓN DEL MASTER:${NC}"
echo -e "${YELLOW}━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━${NC}"
grep "Se envía la Query" $TEMP_MASTER_LOG 2>/dev/null
echo ""

# Limpiar archivos temporales
rm -f $TEMP_WORKER_LOG $TEMP_MASTER_LOG

echo -e "${BLUE}╔════════════════════════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║                  FIN DE LA PRUEBA                          ║${NC}"
echo -e "${BLUE}╚════════════════════════════════════════════════════════════╝${NC}"
echo ""

# Preguntar si quiere ver logs completos
echo -n "¿Ver logs completos del worker? (s/n): "
read respuesta
if [ "$respuesta" = "s" ] || [ "$respuesta" = "S" ]; then
    echo ""
    echo -e "${CYAN}Logs completos del Worker:${NC}"
    cat $BASE_DIR/worker/worker.log
fi

exit $EXIT_CODE
