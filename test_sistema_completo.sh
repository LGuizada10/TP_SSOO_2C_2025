#!/bin/bash

# Script completo para reiniciar el sistema y probar sucesión de queries
# Colores para output
GREEN='\033[0;32m'
RED='\033[0;31m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
CYAN='\033[0;36m'
NC='\033[0m' # No Color

PROJECT_DIR="/home/tobiasrf22/tp-2025-2c-BaaaaaastA-"

echo -e "${CYAN}========================================${NC}"
echo -e "${CYAN}  PRUEBA COMPLETA DEL SISTEMA${NC}"
echo -e "${CYAN}  Sucesión de Queries${NC}"
echo -e "${CYAN}========================================${NC}"
echo ""

# Detener procesos previos
echo -e "${YELLOW}Deteniendo procesos previos...${NC}"
pkill -f "bin/storage" 2>/dev/null
pkill -f "bin/master" 2>/dev/null
pkill -f "bin/worker" 2>/dev/null
sleep 2

# Limpiar logs anteriores
echo -e "${YELLOW}Limpiando logs anteriores...${NC}"
rm -f $PROJECT_DIR/storage/bin/*.log
rm -f $PROJECT_DIR/master/bin/*.log
rm -f $PROJECT_DIR/worker/bin/*.log
rm -f $PROJECT_DIR/query_control/bin/*.log

# Iniciar el sistema
echo -e "${BLUE}Iniciando sistema...${NC}"
cd $PROJECT_DIR
./iniciar_sistema.sh &
SYSTEM_PID=$!

# Esperar a que el sistema arranque
echo "Esperando 5 segundos para que el sistema se inicialice..."
sleep 5

# Verificar que los procesos estén corriendo
if ! pgrep -f "bin/storage" > /dev/null; then
    echo -e "${RED}✗ Storage no está corriendo${NC}"
    exit 1
fi

if ! pgrep -f "bin/master" > /dev/null; then
    echo -e "${RED}✗ Master no está corriendo${NC}"
    exit 1
fi

if ! pgrep -f "bin/worker" > /dev/null; then
    echo -e "${RED}✗ Worker no está corriendo${NC}"
    exit 1
fi

echo -e "${GREEN}✓ Sistema iniciado correctamente${NC}"
echo ""

# Cambiar al directorio de query_control
cd $PROJECT_DIR/query_control/bin

# Array de queries a ejecutar en orden
queries=(
    "query_simple.txt:Simple (CREATE+TRUNCATE+COMMIT)"
    "query_memoria.txt:Memoria básica (sin reemplazo)"
    "query_simple.txt:Simple nuevamente (reuso de Worker)"
)

query_count=0
success_count=0
fail_count=0

# Ejecutar cada query
for query_info in "${queries[@]}"; do
    IFS=':' read -r query_file query_desc <<< "$query_info"
    ((query_count++))
    
    echo -e "${CYAN}========================================${NC}"
    echo -e "${CYAN}Query $query_count de ${#queries[@]}: $query_desc${NC}"
    echo -e "${CYAN}Archivo: $query_file${NC}"
    echo -e "${CYAN}========================================${NC}"
    
    # Esperar un momento entre queries
    if [ $query_count -gt 1 ]; then
        echo "Esperando 3 segundos antes de la siguiente query..."
        sleep 3
    fi
    
    # Mostrar el contenido de la query
    echo -e "${BLUE}Contenido de la query:${NC}"
    cat "/home/utnso/queries/$query_file"
    echo ""
    
    # Ejecutar la query
    echo -e "${YELLOW}Ejecutando query...${NC}"
    timeout 30 ./query_control ../query_ctrl.config "$query_file" 5
    
    exit_code=$?
    
    if [ $exit_code -eq 0 ]; then
        echo -e "${GREEN}✓ Query $query_count completada exitosamente${NC}"
        ((success_count++))
    elif [ $exit_code -eq 124 ]; then
        echo -e "${RED}✗ Query $query_count excedió el tiempo límite (30s)${NC}"
        ((fail_count++))
    else
        echo -e "${RED}✗ Query $query_count falló con código: $exit_code${NC}"
        ((fail_count++))
    fi
    
    echo ""
done

# Resumen final
echo -e "${CYAN}========================================${NC}"
echo -e "${CYAN}  RESUMEN DE EJECUCIÓN${NC}"
echo -e "${CYAN}========================================${NC}"
echo -e "Total de queries ejecutadas: ${query_count}"
echo -e "${GREEN}Exitosas: ${success_count}${NC}"
echo -e "${RED}Fallidas: ${fail_count}${NC}"
echo ""

if [ $fail_count -eq 0 ]; then
    echo -e "${GREEN}╔════════════════════════════════════╗${NC}"
    echo -e "${GREEN}║  ¡TODAS LAS QUERIES EXITOSAS!     ║${NC}"
    echo -e "${GREEN}║  Sistema funcionando correctamente ║${NC}"
    echo -e "${GREEN}╚════════════════════════════════════╝${NC}"
else
    echo -e "${RED}╔════════════════════════════════════╗${NC}"
    echo -e "${RED}║  Algunas queries fallaron          ║${NC}"
    echo -e "${RED}║  Revisa los logs para más detalles║${NC}"
    echo -e "${RED}╚════════════════════════════════════╝${NC}"
fi

echo ""
echo -e "${YELLOW}Presiona Ctrl+C para detener el sistema...${NC}"
echo "O espera que se detenga automáticamente"
echo ""

# Esperar un poco antes de detener
sleep 5

# Detener el sistema
echo -e "${YELLOW}Deteniendo sistema...${NC}"
pkill -f "bin/storage"
pkill -f "bin/master"
pkill -f "bin/worker"

echo -e "${BLUE}Sistema detenido.${NC}"

if [ $fail_count -eq 0 ]; then
    exit 0
else
    exit 1
fi
