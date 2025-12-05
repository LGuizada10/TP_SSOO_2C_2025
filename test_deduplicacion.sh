#!/bin/bash

# Test de deduplicación en Storage
# Este test crea un archivo con bloques duplicados y verifica que la deduplicación funcione

echo "=========================================="
echo "TEST DE DEDUPLICACIÓN EN STORAGE"
echo "=========================================="

# Query que escribe el mismo contenido en 3 bloques diferentes
# Esto debería generar deduplicación al hacer COMMIT

cat > /home/tobiasrf22/tp-2025-2c-BaaaaaastA-/queries/query_dedup.txt << 'EOF'
CREATE test_dedup TAG1
TRUNCATE test_dedup TAG1 3
WRITE test_dedup TAG1 0 "CONTENIDO_REPETIDO_A"
WRITE test_dedup TAG1 1 "CONTENIDO_REPETIDO_A"
WRITE test_dedup TAG1 2 "CONTENIDO_REPETIDO_A"
READ test_dedup TAG1 0
READ test_dedup TAG1 1
READ test_dedup TAG1 2
COMMIT test_dedup TAG1
EOF

echo "Enviando query con bloques duplicados (prioridad 5)..."
cd query_control/bin
./query_control ../query_ctrl.config query_dedup.txt 5

echo ""
echo "=========================================="
echo "TEST COMPLETADO"
echo "=========================================="
echo ""
echo "Revisa los logs de Storage para ver los mensajes de deduplicación:"
echo "  - 'DEDUPLICACIÓN: Bloque lógico X duplica al bloque lógico Y'"
echo "  - 'Hard link creado'"
echo "  - 'Deduplicación completada'"
echo ""
echo "Logs de Storage:"
tail -50 ../storage/bin/storage.log | grep -E "(DEDUPLICACIÓN|Hard link|completada)"
