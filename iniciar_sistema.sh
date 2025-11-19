#!/bin/bash
# Script para iniciar todos los módulos del sistema

echo "======================================"
echo "  INICIANDO SISTEMA DE PRUEBA"
echo "======================================"

# Colores para output
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Directorio base
BASE_DIR="/home/tobiasrf22/tp-2025-2c-BaaaaaastA-"

echo -e "${YELLOW}[1/4] Iniciando STORAGE...${NC}"
cd $BASE_DIR/storage/bin
./storage ../storage.config &
STORAGE_PID=$!
echo -e "${GREEN}✓ Storage iniciado (PID: $STORAGE_PID)${NC}"
sleep 2

echo -e "${YELLOW}[2/4] Iniciando MASTER...${NC}"
cd $BASE_DIR/master/bin
./master ../master.config &
MASTER_PID=$!
echo -e "${GREEN}✓ Master iniciado (PID: $MASTER_PID)${NC}"
sleep 2

echo -e "${YELLOW}[3/4] Iniciando WORKERS...${NC}"
cd $BASE_DIR/worker/bin
./worker ../worker.config 1 &
WORKER_PID_1=$!
echo -e "${GREEN}✓ Worker 1 iniciado (PID: $WORKER_PID_1)${NC}"
sleep 1

./worker ../worker.config 2 &
WORKER_PID_2=$!
echo -e "${GREEN}✓ Worker 2 iniciado (PID: $WORKER_PID_2)${NC}"
sleep 1

./worker ../worker.config 3 &
WORKER_PID_3=$!
echo -e "${GREEN}✓ Worker 3 iniciado (PID: $WORKER_PID_3)${NC}"
sleep 2

echo -e "${YELLOW}[4/4] Sistema listo para recibir queries${NC}"
echo ""
echo "======================================"
echo "  SISTEMA INICIADO"
echo "======================================"
echo "Storage PID: $STORAGE_PID"
echo "Master PID:  $MASTER_PID"
echo "Worker 1 PID: $WORKER_PID_1"
echo "Worker 2 PID: $WORKER_PID_2"
echo "Worker 3 PID: $WORKER_PID_3"
echo ""
echo "Para enviar queries, ejecutar:"
echo "  cd $BASE_DIR/query_control/bin"
echo "  ./query_control ../query_ctrl.config query_simple.txt"
echo ""
echo "Para detener todo, ejecutar:"
echo "  kill $STORAGE_PID $MASTER_PID $WORKER_PID_1 $WORKER_PID_2 $WORKER_PID_3"
echo ""
echo "Presiona Ctrl+C para detener todos los módulos..."
echo ""

# Función para limpiar al salir
cleanup() {
    echo ""
    echo "Deteniendo todos los módulos..."
    kill $STORAGE_PID $MASTER_PID $WORKER_PID_1 $WORKER_PID_2 $WORKER_PID_3 2>/dev/null
    echo "✓ Todos los módulos detenidos"
    exit 0
}

# Capturar Ctrl+C
trap cleanup SIGINT SIGTERM

# Mantener el script corriendo
wait
