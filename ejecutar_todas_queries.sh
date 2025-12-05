#!/bin/bash

# Script para ejecutar todas las queries de prueba

QUERY_DIR="queries"
QC_BIN="./query_control/bin/query_control"
QC_CONFIG="./query_ctrl.config"
PRIORIDAD=5

# Colores para output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE}   EJECUTANDO TODAS LAS QUERIES${NC}"
echo -e "${BLUE}========================================${NC}"
echo ""

# Verificar que el sistema esté corriendo
if ! pgrep -x "master" > /dev/null; then
    echo -e "${RED}ERROR: El sistema no está corriendo. Ejecuta primero ./iniciar_sistema.sh${NC}"
    exit 1
fi

# Contador de queries ejecutadas
TOTAL=0
EXITOSAS=0
FALLIDAS=0

# Función para ejecutar una query
ejecutar_query() {
    local query_file=$1
    local nombre=$(basename "$query_file")
    
    echo -e "${YELLOW}------------------------------------------${NC}"
    echo -e "${YELLOW}Ejecutando: ${nombre}${NC}"
    echo -e "${YELLOW}------------------------------------------${NC}"
    
    # Ejecutar la query
    cd query_control/bin
    timeout 60s ./query_control ../../query_ctrl.config "../../${query_file}" ${PRIORIDAD}
    EXIT_CODE=$?
    cd ../..
    
    TOTAL=$((TOTAL + 1))
    
    if [ $EXIT_CODE -eq 0 ]; then
        echo -e "${GREEN}✓ Query ${nombre} completada exitosamente${NC}"
        EXITOSAS=$((EXITOSAS + 1))
    else
        echo -e "${RED}✗ Query ${nombre} falló o timeout (código: ${EXIT_CODE})${NC}"
        FALLIDAS=$((FALLIDAS + 1))
    fi
    
    echo ""
    sleep 2  # Pausa entre queries
}

# Ejecutar queries por categoría

echo -e "${BLUE}=== PRUEBAS DE STORAGE ===${NC}"
for query in ${QUERY_DIR}/STORAGE_*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        ejecutar_query "$query"
    fi
done

echo -e "${BLUE}=== PRUEBAS DE MEMORIA WORKER ===${NC}"
for query in ${QUERY_DIR}/MEMORIA_WORKER*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        ejecutar_query "$query"
    fi
done

echo -e "${BLUE}=== PRUEBAS DE FIFO ===${NC}"
for query in ${QUERY_DIR}/FIFO_*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        ejecutar_query "$query"
    fi
done

echo -e "${BLUE}=== PRUEBAS DE AGING ===${NC}"
for query in ${QUERY_DIR}/AGING_*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        ejecutar_query "$query"
    fi
done

echo -e "${BLUE}=== OTRAS PRUEBAS ===${NC}"
for query in ${QUERY_DIR}/*; do
    if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
        nombre=$(basename "$query")
        # Saltar las que ya ejecutamos
        if [[ ! "$nombre" =~ ^STORAGE_ ]] && \
           [[ ! "$nombre" =~ ^MEMORIA_WORKER ]] && \
           [[ ! "$nombre" =~ ^FIFO_ ]] && \
           [[ ! "$nombre" =~ ^AGING_ ]]; then
            ejecutar_query "$query"
        fi
    fi
done

# Resumen final
echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE}   RESUMEN DE EJECUCIÓN${NC}"
echo -e "${BLUE}========================================${NC}"
echo -e "Total de queries ejecutadas: ${TOTAL}"
echo -e "${GREEN}Exitosas: ${EXITOSAS}${NC}"
echo -e "${RED}Fallidas: ${FALLIDAS}${NC}"
echo ""

if [ $FALLIDAS -eq 0 ]; then
    echo -e "${GREEN}¡Todas las queries se ejecutaron exitosamente! ✓${NC}"
else
    echo -e "${YELLOW}Algunas queries fallaron. Revisa los logs para más detalles.${NC}"
fi
