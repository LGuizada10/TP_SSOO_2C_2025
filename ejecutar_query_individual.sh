#!/bin/bash

# Script para ejecutar una query individual

if [ $# -lt 1 ]; then
    echo "Uso: $0 <nombre_query> [prioridad]"
    echo ""
    echo "Queries disponibles:"
    ls -1 queries/ | grep -v ":Zone.Identifier"
    exit 1
fi

QUERY_NAME=$1
PRIORIDAD=${2:-5}  # Prioridad por defecto: 5
BASE_DIR="/home/tobiasrf22/tp-2025-2c-BaaaaaastA-"
QUERY_FILE="queries/${QUERY_NAME}"

# Colores
BLUE='\033[0;34m'
GREEN='\033[0;32m'
RED='\033[0;31m'
NC='\033[0m'

if [ ! -f "$QUERY_FILE" ]; then
    echo -e "${RED}Error: Query '${QUERY_NAME}' no encontrada en queries/${NC}"
    echo ""
    echo "Queries disponibles:"
    ls -1 queries/ | grep -v ":Zone.Identifier"
    exit 1
fi

echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE}Ejecutando query: ${QUERY_NAME}${NC}"
echo -e "${BLUE}Prioridad: ${PRIORIDAD}${NC}"
echo -e "${BLUE}========================================${NC}"
echo ""

# Mostrar contenido de la query
echo -e "${BLUE}Contenido de la query:${NC}"
cat "$QUERY_FILE"
echo ""
echo -e "${BLUE}========================================${NC}"
echo ""

# Verificar que el sistema esté corriendo
if ! pgrep -x "master" > /dev/null; then
    echo -e "${RED}ERROR: El sistema no está corriendo. Ejecuta primero ./iniciar_sistema.sh${NC}"
    exit 1
fi

# Ejecutar la query
cd $BASE_DIR/query_control/bin
# Pasar solo el nombre del archivo, sin "queries/"
./query_control $BASE_DIR/query_control/query_ctrl.config "${QUERY_NAME}" ${PRIORIDAD}
EXIT_CODE=$?
cd $BASE_DIR

echo ""
if [ $EXIT_CODE -eq 0 ]; then
    echo -e "${GREEN}✓ Query completada exitosamente${NC}"
else
    echo -e "${RED}✗ Query falló (código: ${EXIT_CODE})${NC}"
fi
