#!/bin/bash

# Script para ejecutar suite completa de pruebas con análisis

BASE_DIR="/home/tobiasrf22/tp-2025-2c-BaaaaaastA-"
QUERY_DIR="queries"
PRIORIDAD=5

# Colores
BLUE='\033[0;34m'
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
NC='\033[0m'

# Verificar que el sistema esté corriendo
if ! pgrep -x "storage" > /dev/null || ! pgrep -x "master" > /dev/null; then
    echo -e "${RED}ERROR: El sistema no está corriendo. Ejecuta primero ./iniciar_sistema.sh${NC}"
    exit 1
fi

echo -e "${BLUE}╔══════════════════════════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║           SUITE DE PRUEBAS AUTOMATIZADA                      ║${NC}"
echo -e "${BLUE}╚══════════════════════════════════════════════════════════════╝${NC}"
echo ""

# Crear directorio de resultados
RESULTADOS_DIR="$BASE_DIR/resultados_pruebas_$(date +%Y%m%d_%H%M%S)"
mkdir -p "$RESULTADOS_DIR"

echo -e "${CYAN}Los resultados se guardarán en:${NC} $RESULTADOS_DIR"
echo ""

# Contadores
TOTAL=0
EXITOSAS=0
FALLIDAS=0

# Función para ejecutar una query y analizar
ejecutar_y_analizar() {
    local query_file=$1
    local nombre=$(basename "$query_file")
    local categoria=$2
    
    echo -e "${YELLOW}═══════════════════════════════════════════════════════${NC}"
    echo -e "${YELLOW}Ejecutando: ${nombre} (${categoria})${NC}"
    echo -e "${YELLOW}═══════════════════════════════════════════════════════${NC}"
    
    # Archivo de reporte para esta query
    local reporte="$RESULTADOS_DIR/${nombre}_reporte.txt"
    
    # Limpiar logs
    > $BASE_DIR/worker/worker.log 2>/dev/null || true
    
    # Ejecutar query
    cd query_control/bin
    START_TIME=$(date +%s)
    # Pasar solo el nombre del archivo, sin 'queries/' (worker ya tiene PATH_SCRIPTS con la ruta completa)
    timeout 120s ./query_control $BASE_DIR/query_control/query_ctrl.config "${nombre}" ${PRIORIDAD} > /dev/null 2>&1
    EXIT_CODE=$?
    END_TIME=$(date +%s)
    DURATION=$((END_TIME - START_TIME))
    cd $BASE_DIR
    
    TOTAL=$((TOTAL + 1))
    
    # Crear reporte
    echo "═══════════════════════════════════════════════════════" > "$reporte"
    echo "REPORTE DE PRUEBA: ${nombre}" >> "$reporte"
    echo "Categoría: ${categoria}" >> "$reporte"
    echo "Fecha: $(date)" >> "$reporte"
    echo "═══════════════════════════════════════════════════════" >> "$reporte"
    echo "" >> "$reporte"
    
    if [ $EXIT_CODE -eq 0 ]; then
        echo "✓ Estado: EXITOSA" >> "$reporte"
        EXITOSAS=$((EXITOSAS + 1))
        echo -e "${GREEN}✓ EXITOSA${NC} (${DURATION}s)"
    else
        echo "✗ Estado: FALLIDA (código: ${EXIT_CODE})" >> "$reporte"
        FALLIDAS=$((FALLIDAS + 1))
        echo -e "${RED}✗ FALLIDA${NC} (código: ${EXIT_CODE}, ${DURATION}s)"
    fi
    
    echo "Duración: ${DURATION} segundos" >> "$reporte"
    echo "" >> "$reporte"
    
    # Analizar logs del worker
    if [ -f "$BASE_DIR/worker/worker.log" ]; then
        MEMORIA_MISS=$(grep -c "Memoria Miss" $BASE_DIR/worker/worker.log 2>/dev/null || echo "0")
        MEMORIA_HIT=$(grep -c "Memoria Hit" $BASE_DIR/worker/worker.log 2>/dev/null || echo "0")
        REEMPLAZOS=$(grep -c "Se reemplaza la página" $BASE_DIR/worker/worker.log 2>/dev/null || echo "0")
        WRITES=$(grep -c "Acción: ESCRIBIR" $BASE_DIR/worker/worker.log 2>/dev/null || echo "0")
        READS=$(grep -c "Acción: LEER" $BASE_DIR/worker/worker.log 2>/dev/null || echo "0")
        DIRECCIONES_INVALIDAS=$(grep -c "Dirección Física: -1" $BASE_DIR/worker/worker.log 2>/dev/null || echo "0")
        
        echo "ESTADÍSTICAS DE MEMORIA:" >> "$reporte"
        echo "- Memoria Miss: $MEMORIA_MISS" >> "$reporte"
        echo "- Memoria Hit: $MEMORIA_HIT" >> "$reporte"
        echo "- Reemplazos de página: $REEMPLAZOS" >> "$reporte"
        echo "- Escrituras: $WRITES" >> "$reporte"
        echo "- Lecturas: $READS" >> "$reporte"
        echo "- Direcciones inválidas: $DIRECCIONES_INVALIDAS" >> "$reporte"
        
        if [ $MEMORIA_MISS -gt 0 ] || [ $MEMORIA_HIT -gt 0 ]; then
            TOTAL_ACCESOS=$((MEMORIA_MISS + MEMORIA_HIT))
            HIT_RATE=$(awk "BEGIN {printf \"%.2f\", ($MEMORIA_HIT * 100.0) / $TOTAL_ACCESOS}")
            echo "- Tasa de Hit: ${HIT_RATE}%" >> "$reporte"
            echo -e "  ${CYAN}Tasa de Hit: ${HIT_RATE}%${NC}"
        fi
        
        if [ $DIRECCIONES_INVALIDAS -gt 0 ]; then
            echo -e "  ${RED}⚠ Direcciones inválidas: $DIRECCIONES_INVALIDAS${NC}"
        fi
        
        echo "" >> "$reporte"
        echo "LOGS DEL WORKER:" >> "$reporte"
        echo "───────────────────────────────────────────────────────" >> "$reporte"
        cat $BASE_DIR/worker/worker.log >> "$reporte"
    fi
    
    echo ""
    sleep 2
}

# Ejecutar queries por categoría

echo -e "${BLUE}═══ PRUEBAS DE STORAGE ===${NC}"
for query in ${QUERY_DIR}/STORAGE_*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        ejecutar_y_analizar "$query" "STORAGE"
    fi
done

echo ""
echo -e "${BLUE}═══ PRUEBAS DE MEMORIA WORKER ===${NC}"
for query in ${QUERY_DIR}/MEMORIA_WORKER*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        ejecutar_y_analizar "$query" "MEMORIA_WORKER"
    fi
done

echo ""
echo -e "${BLUE}═══ PRUEBAS DE FIFO ===${NC}"
for query in ${QUERY_DIR}/FIFO_*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        ejecutar_y_analizar "$query" "FIFO"
    fi
done

echo ""
echo -e "${BLUE}═══ PRUEBAS DE AGING ===${NC}"
for query in ${QUERY_DIR}/AGING_*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        ejecutar_y_analizar "$query" "AGING"
    fi
done

echo ""
echo -e "${BLUE}═══ OTRAS PRUEBAS ===${NC}"
for query in ${QUERY_DIR}/*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        nombre=$(basename "$query")
        if [[ ! "$nombre" =~ ^STORAGE_ ]] && \
           [[ ! "$nombre" =~ ^MEMORIA_WORKER ]] && \
           [[ ! "$nombre" =~ ^FIFO_ ]] && \
           [[ ! "$nombre" =~ ^AGING_ ]]; then
            ejecutar_y_analizar "$query" "OTROS"
        fi
    fi
done

# Generar resumen final
RESUMEN="$RESULTADOS_DIR/RESUMEN_GENERAL.txt"

echo "═══════════════════════════════════════════════════════" > "$RESUMEN"
echo "RESUMEN GENERAL DE PRUEBAS" >> "$RESUMEN"
echo "Fecha: $(date)" >> "$RESUMEN"
echo "═══════════════════════════════════════════════════════" >> "$RESUMEN"
echo "" >> "$RESUMEN"
echo "Total de pruebas: $TOTAL" >> "$RESUMEN"
echo "Exitosas: $EXITOSAS" >> "$RESUMEN"
echo "Fallidas: $FALLIDAS" >> "$RESUMEN"

if [ $TOTAL -gt 0 ]; then
    PORCENTAJE=$(awk "BEGIN {printf \"%.2f\", ($EXITOSAS * 100.0) / $TOTAL}")
    echo "Porcentaje de éxito: ${PORCENTAJE}%" >> "$RESUMEN"
fi

echo "" >> "$RESUMEN"
echo "Detalles en: $RESULTADOS_DIR" >> "$RESUMEN"

# Mostrar resumen
echo ""
echo -e "${BLUE}╔══════════════════════════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║                   RESUMEN FINAL                              ║${NC}"
echo -e "${BLUE}╚══════════════════════════════════════════════════════════════╝${NC}"
echo ""
echo -e "${CYAN}Total de pruebas:${NC} $TOTAL"
echo -e "${GREEN}Exitosas:${NC} $EXITOSAS"
echo -e "${RED}Fallidas:${NC} $FALLIDAS"

if [ $TOTAL -gt 0 ]; then
    PORCENTAJE=$(awk "BEGIN {printf \"%.2f\", ($EXITOSAS * 100.0) / $TOTAL}")
    echo -e "${CYAN}Porcentaje de éxito:${NC} ${PORCENTAJE}%"
fi

echo ""
echo -e "${CYAN}Resultados guardados en:${NC}"
echo "  $RESULTADOS_DIR"
echo ""

if [ $FALLIDAS -eq 0 ]; then
    echo -e "${GREEN}╔══════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${GREEN}║  ✓✓✓ ¡TODAS LAS PRUEBAS PASARON EXITOSAMENTE! ✓✓✓          ║${NC}"
    echo -e "${GREEN}╚══════════════════════════════════════════════════════════════╝${NC}"
else
    echo -e "${YELLOW}Revisa los reportes individuales para detalles de las fallas.${NC}"
fi

echo ""
cat "$RESUMEN"
