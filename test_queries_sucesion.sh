#!/bin/bash

# Script para probar una sucesión de queries
# Colores para output
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE}  PRUEBA DE SUCESIÓN DE QUERIES${NC}"
echo -e "${BLUE}========================================${NC}"
echo ""

# Cambiar al directorio de query_control
cd /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/query_control/bin

# Array de queries a ejecutar en orden
queries=(
    "query_simple.txt"
    "query_memoria.txt"
    "query_test_lru.txt"
)

query_count=0
success_count=0
fail_count=0

# Ejecutar cada query
for query in "${queries[@]}"; do
    ((query_count++))
    echo -e "${YELLOW}----------------------------------------${NC}"
    echo -e "${YELLOW}Query $query_count de ${#queries[@]}: $query${NC}"
    echo -e "${YELLOW}----------------------------------------${NC}"
    
    # Esperar un momento entre queries
    if [ $query_count -gt 1 ]; then
        echo "Esperando 2 segundos antes de la siguiente query..."
        sleep 2
    fi
    
    # Ejecutar la query
    echo "Ejecutando: ./query_control ../query_ctrl.config $query 5"
    ./query_control ../query_ctrl.config "$query" 5
    
    exit_code=$?
    
    if [ $exit_code -eq 0 ]; then
        echo -e "${GREEN}✓ Query $query completada exitosamente${NC}"
        ((success_count++))
    else
        echo -e "${RED}✗ Query $query falló con código de salida: $exit_code${NC}"
        ((fail_count++))
    fi
    
    echo ""
done

# Resumen final
echo -e "${BLUE}========================================${NC}"
echo -e "${BLUE}  RESUMEN DE EJECUCIÓN${NC}"
echo -e "${BLUE}========================================${NC}"
echo -e "Total de queries ejecutadas: ${query_count}"
echo -e "${GREEN}Exitosas: ${success_count}${NC}"
echo -e "${RED}Fallidas: ${fail_count}${NC}"
echo ""

if [ $fail_count -eq 0 ]; then
    echo -e "${GREEN}¡Todas las queries se ejecutaron exitosamente!${NC}"
    exit 0
else
    echo -e "${RED}Algunas queries fallaron. Revisa los logs para más detalles.${NC}"
    exit 1
fi
