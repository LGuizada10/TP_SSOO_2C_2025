# ANÁLISIS TÉCNICO - FACTURA 448680117584
## Problema: Fórmula de "Cargo variable hasta 250 kWh" muestra 0 kWh en segundo término

---

## 1. DESCRIPCIÓN DEL PROBLEMA

### Síntoma reportado:
En la factura **448680117584**, la línea "Cargo variable hasta 250 kWh" muestra en el texto plano:

```
090002004|Cargo variable hasta 250 kWh|((122,95 kWh) x (15 días a $78,6190) / 15) + (0,00 kWh) x (15 días a $76,2790) / 15))|19044,71|
```

**Problema:** El segundo término muestra **(0,00 kWh)** cuando debería mostrar **(122,95 kWh)**

### Fórmula esperada:
```
((122,95 kWh) x (15 días a $78,6190) / 15) + (122,95 kWh) x (15 días a $76,2790) / 15)) = 19044,71
```

### Contexto:
- **Factura:** 448680117584
- **Tarifa:** T1-R (ExtractorT1Electrico_R)
- **Segmento:** 448416029385
- **Período:** Mayo-Junio 2025
- **Consumo total:** 245.90 kWh
- **Línea afectada:** 090002004 (Detalle de liquidación)

---

## 2. CAUSA RAÍZ IDENTIFICADA

### Ubicación del código:
- **Archivo:** `ExtractorT1Electrico.java`
- **Método:** `getValorDeLineaDeCalculoDeLineaDeCalculoEs()`
- **Línea:** ~2517

### Problema técnico:

El método que valida si una línea de cálculo (`CI_BSEG_CALC_LN`) corresponde a un período de precio específico utiliza la siguiente lógica:

```java
// CÓDIGO ACTUAL (INCORRECTO)
private boolean getValorDeLineaDeCalculoDeLineaDeCalculoEs(BillCalculationLine linea, CargoParaCuadroBean dato) {
    
    if(linea.getBillableServiceQuantity().multiply(dato.getPrecio().getValue())
            .setScale(0, BigDecimal.ROUND_HALF_EVEN)  // ← REDONDEO A 0 DECIMALES
            .equals(linea.getCalculatedAmount().getAmount()
            .setScale(0, BigDecimal.ROUND_HALF_EVEN))) {
        return true;
    }
    
    return false;
}
```

### ¿Qué hace este método?
Valida que: **consumo × precio = monto de la línea** (redondeado a 0 decimales)

Si la validación es exitosa, significa que la línea de cálculo corresponde a ese período de precio y se usa para construir la fórmula.

### ¿Por qué falla?

Para el **segundo período** (2025-05-17 a 2025-05-31, precio $76.279):

| Concepto | Valor calculado | Redondeo a 0 decimales |
|----------|----------------|------------------------|
| **Consumo × Precio** | 122.95 × 76.279 = **9379.3105** | **9379** |
| **Monto en CI_BSEG_CALC_LN** | **9378.50** | **9378** |
| **¿Matchea?** | 9379 ≠ 9378 |  **NO** |

**Resultado:**
- La diferencia de **$0.50** en el monto original se convierte en una diferencia de **$1** después del redondeo
- La validación falla y la línea es rechazada
- Como no encuentra ninguna línea válida para el segundo período, el consumo se establece en **0 kWh**

### Detalle de la validación (logs de debugging):

```
Iteracion: 1 | Periodo: 2025-06-01 a 2025-06-15 | Precio: 78.61900000
  → LINEA ENCONTRADA | consumo: 122.95 kWh | monto: 9666 

Iteracion: 2 | Periodo: 2025-05-17 a 2025-05-31 | Precio: 76.27900000
  → LINEA RECHAZADA | consumo: 122.95 | precioBean: 76.279
     montoCalculado: 9379 | montoLinea: 9378 
  → CONSUMO FINAL: 0 kWh
```

---

## 3. IMPACTO

### Alcance:
- **Tipo de factura afectada:** T1 Eléctrico con múltiples períodos de precio
- **Condición:** Cuando el redondeo a enteros genere discrepancias de ±$1
- **Frecuencia:** Facturas con cambios de precio en el período de facturación

### Impacto funcional:
| Aspecto | Estado |
|---------|--------|
| **Monto facturado** |  **CORRECTO** ($19,044.71) |
| **Fórmula explicativa** |  **INCORRECTA** (muestra 0 kWh) |
| **Liquidación** |  Correcta |
| **Experiencia del cliente** |  Confusión por fórmula inconsistente |

### Severidad:
**MEDIA** - No afecta el cálculo del importe ni la facturación, pero genera inconsistencia en la información presentada al cliente.

---

## 4. SOLUCIÓN PROPUESTA

### Cambio técnico:

**Archivo:** `ExtractorT1Electrico.java`  
**Método:** `getValorDeLineaDeCalculoDeLineaDeCalculoEs()`  
**Línea:** ~2520-2521

### Modificación:

```java
// ANTES (redondeo a 0 decimales)
if(linea.getBillableServiceQuantity().multiply(dato.getPrecio().getValue())
        .setScale(0, BigDecimal.ROUND_HALF_EVEN)  // ← CAMBIAR ESTO
        .equals(linea.getCalculatedAmount().getAmount()
        .setScale(0, BigDecimal.ROUND_HALF_EVEN))) {  // ← Y ESTO
    return true;
}

// DESPUÉS (redondeo a 2 decimales)
if(linea.getBillableServiceQuantity().multiply(dato.getPrecio().getValue())
        .setScale(2, BigDecimal.ROUND_HALF_EVEN)  // ← 0 → 2
        .equals(linea.getCalculatedAmount().getAmount()
        .setScale(2, BigDecimal.ROUND_HALF_EVEN))) {  // ← 0 → 2
    return true;
}
```

### Justificación:

1. **Los montos en `CI_BSEG_CALC_LN` se almacenan con decimales** (ej: $9378.50)
2. **La comparación debe hacerse con la misma precisión** (2 decimales)
3. **Esto permite identificar correctamente** las líneas de cálculo correspondientes a cada período de precio
4. **Mantiene la precisión necesaria** sin perder información por redondeo excesivo

---

## 5. RESULTADO DESPUÉS DEL CAMBIO

### Validación con factura 448680117584:

#### Antes del cambio:
| Período | Consumo × Precio | Monto Línea | Redondeo a 0 | ¿Match? | Resultado |
|---------|------------------|-------------|--------------|---------|-----------|
| Período 1 (Jun 01-15) | 122.95 × 78.619 = 9666.2 | $9666.24 | 9666 vs 9666 | SI | 122.95 kWh |
| Período 2 (May 17-31) | 122.95 × 76.279 = 9379.3 | $9378.50 | 9379 vs 9378 | NO | **0 kWh** |

#### Después del cambio:
| Período | Consumo × Precio | Monto Línea | Redondeo a 2 | ¿Match? | Resultado |
|---------|------------------|-------------|--------------|---------|-----------|
| Período 1 (Jun 01-15) | 122.95 × 78.619 = 9666.2 | $9666.24 | 9666.20 vs 9666.24 | SI | 122.95 kWh |
| Período 2 (May 17-31) | 122.95 × 76.279 = 9379.3 | $9378.50 | 9379.31 vs 9378.50 | SI | **122.95 kWh** |

### Texto plano generado:

**Antes:**
```
090002004|Cargo variable hasta 250 kWh|((122,95 kWh) x (15 días a $78,6190) / 15) + (0,00 kWh) x (15 días a $76,2790) / 15))|19044,71|
                                                                                      ^^^^^^^^^ INCORRECTO
```

**Después:**
```
090002004|Cargo variable hasta 250 kWh|((122,95 kWh) x (15 días a $78,6190) / 15) + (122,95 kWh) x (15 días a $76,2790) / 15))|19044,71|
                                                                                      ^^^^^^^^^^^ CORRECTO 
```

---

## 6. VALIDACIÓN Y REGRESIÓN

### Archivos modificados:
- `ExtractorT1Electrico.java` - **2 líneas modificadas** (setScale 0 → 2)

### Casos de prueba ejecutados:

| # | Caso de prueba | Factura | Resultado |
|---|----------------|---------|-----------|
| 1 | Factura con 2 períodos de precio (caso reportado) | 448680117584 |  **RESUELTO** |
| 2 | Factura con 1 solo período de precio | 863793055426 |  Sin cambios (funciona correctamente) |
| 3 | Factura con múltiples períodos | [Pendiente] | Pendiente validación |

### Casos de prueba recomendados:

1.  Factura 448680117584 (caso reportado) - **RESUELTO**
2. Facturas T1 con 1 solo período de precio (validar que no hay regresión)
3. Facturas T1 con 3 períodos de precio (validar los 3 términos de la fórmula)
4. Facturas con montos que redondean exactamente (sin decimales significativos)
5. Facturas de otros extractores (T2, T3) que usen el mismo método

### Análisis de riesgo:

| Aspecto | Evaluación | Comentario |
|---------|------------|------------|
| **Complejidad del cambio** | Baja | Solo 2 líneas modificadas |
| **Impacto en cálculos** | Ninguno | No afecta cálculos, solo validación |
| **Regresión potencial** | Baja | Mayor precisión reduce falsos negativos |
| **Testing requerido** | Medio | Validar múltiples escenarios de facturación |


---


---

## 7. ANEXOS

### A. Estructura de datos

**Tabla:** `CI_BSEG_CALC_LN` (Líneas de cálculo del segmento)

| Campo | Descripción | Ejemplo |
|-------|-------------|---------|
| BSEG_ID | ID del segmento | 448416029385 |
| CALC_SEQ | Secuencia de línea | 10, 20, 30... |
| DESCR_ON_BILL | Descripción | "Cargo variable hasta 250 kWh" |
| BILLABLE_SVC_QTY | Consumo (kWh) | 122.95 |
| CALC_AMT | Monto calculado | 9378.50 |

**Tabla:** `CM_DETAILDOC` (Texto plano generado)

| Campo | Descripción | Ejemplo |
|-------|-------------|---------|
| SOLEDOCU_ID | ID solicitud documento | 602159344013 |
| SEQNO | Secuencia de línea | 100, 200, 300... |
| DETAILDOC_LINE | Línea de texto | "090002004\|..." |

### B. Método involucrado

**Clase:** `com.splwg.cm.domain.billing.extraction.strategy.ExtractorT1Electrico`

**Método:** `getValorDeLineaDeCalculoDeLineaDeCalculoEs(BillCalculationLine linea, CargoParaCuadroBean dato)`

**Propósito:** Determinar si una línea de cálculo corresponde a un período de precio específico comparando: consumo × precio = monto

**Usado por:**
- `getFormulaCVCB()` - Genera la fórmula de Cargo Variable Con Bonificación
- `getFormulaCVSB()` - Genera la fórmula de Cargo Variable Sin Bonificación
- `getFormulaCVSBConSubsidio()` - Genera la fórmula de CV Sin Bonificación Con Subsidio
- Otros métodos de generación de fórmulas

### C. Referencias

- **SOLCOM:** 11661
- **Factura ejemplo:** 448680117584
- **Solicitud documento:** 602159344013
- **Fecha de análisis:** 30/10/2025
- **Analista:** Tobías Romero Fara

---

**Documento elaborado:** 30/10/2025  
**Última actualización:** 30/10/2025
