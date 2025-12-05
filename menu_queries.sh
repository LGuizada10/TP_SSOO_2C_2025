#!/bin/bash

# Menú interactivo para ejecutar queries

# Colores
BLUE='\033[0;34m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
RED='\033[0;31m'
NC='\033[0m'

clear

while true; do
    echo -e "${BLUE}╔════════════════════════════════════════╗${NC}"
    echo -e "${BLUE}║   MENÚ DE EJECUCIÓN DE QUERIES        ║${NC}"
    echo -e "${BLUE}╚════════════════════════════════════════╝${NC}"
    echo ""
    echo "1) Ejecutar TODAS las queries"
    echo "2) Ejecutar queries de STORAGE"
    echo "3) Ejecutar queries de MEMORIA WORKER"
    echo "4) Ejecutar queries de FIFO"
    echo "5) Ejecutar queries de AGING"
    echo "6) Ejecutar una query individual"
    echo "7) Listar todas las queries disponibles"
    echo "8) Ver contenido de una query"
    echo "0) Salir"
    echo ""
    echo -n "Selecciona una opción: "
    read opcion
    
    case $opcion in
        1)
            echo ""
            ./ejecutar_todas_queries.sh
            ;;
        2)
            echo ""
            echo -e "${BLUE}Ejecutando queries de STORAGE...${NC}"
            for query in queries/STORAGE_*; do
                if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
                    ./ejecutar_query_individual.sh "$(basename $query)"
                    sleep 2
                fi
            done
            ;;
        3)
            echo ""
            echo -e "${BLUE}Ejecutando queries de MEMORIA WORKER...${NC}"
            for query in queries/MEMORIA_WORKER*; do
                if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
                    ./ejecutar_query_individual.sh "$(basename $query)"
                    sleep 2
                fi
            done
            ;;
        4)
            echo ""
            echo -e "${BLUE}Ejecutando queries de FIFO...${NC}"
            for query in queries/FIFO_*; do
                if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
                    ./ejecutar_query_individual.sh "$(basename $query)"
                    sleep 2
                fi
            done
            ;;
        5)
            echo ""
            echo -e "${BLUE}Ejecutando queries de AGING...${NC}"
            for query in queries/AGING_*; do
                if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
                    ./ejecutar_query_individual.sh "$(basename $query)"
                    sleep 2
                fi
            done
            ;;
        6)
            echo ""
            echo -e "${YELLOW}Queries disponibles:${NC}"
            ls -1 queries/ | grep -v ":Zone.Identifier" | nl
            echo ""
            echo -n "Ingresa el nombre de la query (sin 'queries/'): "
            read query_name
            echo -n "Ingresa la prioridad (default 5): "
            read prioridad
            prioridad=${prioridad:-5}
            echo ""
            ./ejecutar_query_individual.sh "$query_name" "$prioridad"
            ;;
        7)
            echo ""
            echo -e "${YELLOW}═══ QUERIES DISPONIBLES ═══${NC}"
            echo ""
            echo -e "${GREEN}STORAGE:${NC}"
            ls -1 queries/STORAGE_* 2>/dev/null | grep -v ":Zone.Identifier" | sed 's|queries/||' | nl
            echo ""
            echo -e "${GREEN}MEMORIA WORKER:${NC}"
            ls -1 queries/MEMORIA_WORKER* 2>/dev/null | grep -v ":Zone.Identifier" | sed 's|queries/||' | nl
            echo ""
            echo -e "${GREEN}FIFO:${NC}"
            ls -1 queries/FIFO_* 2>/dev/null | grep -v ":Zone.Identifier" | sed 's|queries/||' | nl
            echo ""
            echo -e "${GREEN}AGING:${NC}"
            ls -1 queries/AGING_* 2>/dev/null | grep -v ":Zone.Identifier" | sed 's|queries/||' | nl
            echo ""
            echo -e "${GREEN}OTROS:${NC}"
            for query in queries/*; do
                if [ -f "$query" ] && [[ ! "$query" =~ :Zone.Identifier$ ]]; then
                    nombre=$(basename "$query")
                    if [[ ! "$nombre" =~ ^STORAGE_ ]] && \
                       [[ ! "$nombre" =~ ^MEMORIA_WORKER ]] && \
                       [[ ! "$nombre" =~ ^FIFO_ ]] && \
                       [[ ! "$nombre" =~ ^AGING_ ]]; then
                        echo "$nombre"
                    fi
                fi
            done | nl
            echo ""
            ;;
        8)
            echo ""
            echo -e "${YELLOW}Queries disponibles:${NC}"
            ls -1 queries/ | grep -v ":Zone.Identifier" | nl
            echo ""
            echo -n "Ingresa el nombre de la query: "
            read query_name
            if [ -f "queries/$query_name" ]; then
                echo ""
                echo -e "${BLUE}═══ Contenido de $query_name ═══${NC}"
                cat "queries/$query_name"
                echo ""
            else
                echo -e "${RED}Query no encontrada${NC}"
            fi
            ;;
        0)
            echo ""
            echo -e "${GREEN}¡Hasta luego!${NC}"
            exit 0
            ;;
        *)
            echo ""
            echo -e "${RED}Opción inválida${NC}"
            ;;
    esac
    
    echo ""
    echo -n "Presiona ENTER para continuar..."
    read
    clear
done
