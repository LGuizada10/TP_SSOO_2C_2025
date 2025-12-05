#!/bin/bash

# Test de escrituras y lecturas multi-página en Worker
# Prueba que WRITE y READ manejen correctamente datos que cruzan límites de página

echo "=========================================="
echo "TEST DE ESCRITURA/LECTURA MULTI-PÁGINA"
echo "=========================================="
echo ""
echo "Configuración:"
echo "  - BLOCK_SIZE: 4096 bytes"
echo "  - Páginas por archivo: 3 (0, 1, 2)"
echo ""
echo "Casos de prueba:"
echo "  1. WRITE en 4090 (36 bytes) → cruza página 0 (6 bytes) y página 1 (30 bytes)"
echo "  2. WRITE en 8188 (26 bytes) → cruza página 1 (4 bytes) y página 2 (22 bytes)"
echo "  3. WRITE en 4080 (28 bytes) → cruza página 0 (16 bytes) y página 1 (12 bytes)"
echo ""
echo "Ejecutando query..."

cd query_control/bin
./query_control ../query_ctrl.config query_test_multipagina.txt 5

echo ""
echo "=========================================="
echo "ANÁLISIS DE RESULTADOS"
echo "=========================================="
echo ""

# Buscar en los logs evidencia de escrituras/lecturas multi-página
echo "Buscando accesos a múltiples páginas en el log del worker..."
echo ""

# Encontrar el worker que procesó la query
for worker_log in ../../worker/bin/worker.log; do
    if [ -f "$worker_log" ]; then
        echo "--- Análisis de $worker_log ---"
        echo ""
        
        # Buscar escrituras en diferentes páginas
        echo "1. Escrituras detectadas:"
        grep "ESCRIBIR.*test_multipag" "$worker_log" | tail -20
        echo ""
        
        # Buscar lecturas en diferentes páginas
        echo "2. Lecturas detectadas:"
        grep "LEER.*test_multipag" "$worker_log" | tail -20
        echo ""
        
        # Buscar mensajes de completado multi-página
        echo "3. Operaciones completadas:"
        grep -E "(WRITE completado|READ completado)" "$worker_log" | tail -10
        echo ""
        
        # Buscar páginas únicas accedidas
        echo "4. Páginas accedidas:"
        grep "test_multipag" "$worker_log" | grep -oP "página \K\d+" | sort -u
        echo ""
    fi
done

echo "=========================================="
echo "VERIFICACIÓN"
echo "=========================================="
echo ""
echo "✓ Si ves accesos a páginas 0, 1 y 2, la implementación funciona correctamente"
echo "✓ Cada WRITE/READ debería mostrar múltiples accesos físicos si cruza páginas"
echo "✓ Los mensajes 'completado: X bytes' deberían coincidir con los tamaños escritos/leídos"
echo ""
echo "Para ver el log completo del worker:"
echo "  tail -100 ../worker/bin/worker.log | grep test_multipag"
echo ""
