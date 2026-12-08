# RF-009 — Formato de salida

## Metadatos

- **Requisito:** RF-009
- **Fuente:** `docs/specification.md` §4 (RF-009, RF-010), §8 (pasos 15-17)
- **Estado:** Implementada (CI local verde, pendiente de push/CI GitHub y merge)
- **Rama:** `rf/RF-009-record-format`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/platform.md`
- **ADR:** ADR-0005
- **Tests:** `tests/unit/test_record_format.c` (CTest: `record_format`, labels `unit;RF-009`)

## Historia de usuario

Como mantenedor de LogCore,
quiero construir el registro final con formato fijo y escape aplicado,
para que todos los sinks reciban la misma línea física inequívoca.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** estructura exacta `TIMESTAMP [LEVEL] [LOGGER_NAME] MESSAGE\n` (nombre opcional).
- [x] **CA-2:** cuando no hay nombre de logger, se omite completamente el campo `[LOGGER_NAME]` (sin espacio extra residual indebido).
- [x] **CA-3:** timestamp ya formateado UTC ISO 8601 con 3 dígitos de ms; nivel en mayúsculas ASCII.
- [x] **CA-4:** se aplica escape RF-010 al nombre y al mensaje (longitud explícita, preserva bytes `0x80-0xFF`).
- [x] **CA-5:** el registro termina con un único `\n` y no contiene bytes de control estructurales sin escapar.
- [x] **CA-6:** buffer insuficiente reporta error/tamaño requerido sin truncamiento silencioso ni escritura parcial.
- [x] **CA-7:** no usa asignación dinámica; es determinista para entradas dadas.

## Análisis detallado de cambios incluidos

- **Internal (`logcore_record.h/.c`):** formateador interno de registro completo.
- **Testing:** `tests/unit/test_record_format.c`.
- **Sin integración aún en `logcore_logger_log()`** (se integra en PR siguiente de distribución real).

## Fuera de alcance

- Obtención del timestamp dentro de `log()` (ya existe soporte; integración pendiente).
- `vsnprintf`/validación de formato/tamaño de mensaje (RF-011/RF-012/RF-003 pendiente).
- Distribución a sinks/write/flush (RF-005/RF-013/RF-014).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Formato con nombre | unit | RF-009 | Pasando | estructura completa. |
| Formato sin nombre | unit | RF-009 | Pasando | omite campo nombre. |
| Escapa nombre y mensaje | unit | RF-009/RF-010 | Pasando | control chars/NUL/backslash. |
| Preserva bytes altos | unit | RF-009/RF-010 | Pasando | 0x80-0xFF. |
| Buffer insuficiente | unit | RF-009 | Pasando | sin truncamiento parcial. |
| Args inválidos | unit | RF-009 | Pasando | contrato defensivo interno. |

## Consideraciones futuras

- Integrar en pipeline de `log()` después de validar formato/mensaje y antes de distribuir.
- El timestamp debe obtenerse una sola vez por registro (§8/RF-009).
