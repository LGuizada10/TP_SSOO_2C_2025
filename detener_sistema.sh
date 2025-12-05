#!/bin/bash

# Script para detener todos los módulos del sistema

# Colores
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

echo -e "${YELLOW}======================================"
echo "  DETENIENDO SISTEMA"
echo "======================================${NC}"

BASE_DIR="/home/tobiasrf22/tp-2025-2c-BaaaaaastA-"

# Intentar leer PIDs del archivo
if [ -f "$BASE_DIR/.system_pids" ]; then
    read STORAGE_PID MASTER_PID WORKER_PID_1 WORKER_PID_2 WORKER_PID_3 < $BASE_DIR/.system_pids
    echo "PIDs encontrados en archivo: $STORAGE_PID $MASTER_PID $WORKER_PID_1 $WORKER_PID_2 $WORKER_PID_3"
    kill $STORAGE_PID $MASTER_PID $WORKER_PID_1 $WORKER_PID_2 $WORKER_PID_3 2>/dev/null
    rm -f $BASE_DIR/.system_pids
    sleep 1
fi

# Detener todos los procesos por nombre (por si acaso)
echo "Deteniendo procesos por nombre..."

pkill -f "storage.*storage_stable.config" && echo -e "${GREEN}✓ Storage detenido${NC}" || echo "  Storage ya no estaba corriendo"
pkill -f "master.*master_stable.config" && echo -e "${GREEN}✓ Master detenido${NC}" || echo "  Master ya no estaba corriendo"
pkill -f "worker.*worker.*_stable.config" && echo -e "${GREEN}✓ Workers detenidos${NC}" || echo "  Workers ya no estaban corriendo"

sleep 1

# Verificar que no queden procesos
if pgrep -f "storage.*storage_stable.config" > /dev/null || \
   pgrep -f "master.*master_stable.config" > /dev/null || \
   pgrep -f "worker.*worker.*_stable.config" > /dev/null; then
    echo -e "${RED}Algunos procesos no se detuvieron. Forzando...${NC}"
    pkill -9 -f "storage.*storage_stable.config"
    pkill -9 -f "master.*master_stable.config"
    pkill -9 -f "worker.*worker.*_stable.config"
    sleep 1
fi

echo ""
echo -e "${GREEN}======================================"
echo "  SISTEMA DETENIDO"
echo "======================================${NC}"
