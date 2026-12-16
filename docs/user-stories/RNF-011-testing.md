# RNF-011 — Testing

## Metadatos

- **Requisito:** RNF-011
- **Fuente:** `docs/specification.md` §12 (RNF-011)
- **Estado:** Implementada (criterio informativo en CI; PR #73 mergeado en develop)
- **Rama:** `rnf/RNF-011-testing`
- **Diseño:** `docs/design/core-logger.md`
- **ADR:** —
- **Tests:** `tests/scripts/test_public_api_coverage.py`, suite CTest (unit/smoke/stress/concurrency) + sanitizers + cobertura (RNF-012/RNF-018)

## Historia de usuario

Como mantenedor de LogCore,
quiero un criterio verificable para los objetivos de testing,
para saber qué partes de la API y qué escenarios críticos están cubiertos sin confundir cobertura de código con contratos de comportamiento.

## Criterio de verificación (informativo)

La especificación (RNF-011) exige objetivos de cobertura y validación, y RNF-018 define las herramientas de medición. Este documento registra **cómo se verifica** sin introducir un gate de porcentaje:

1. **Funciones públicas ejecutadas (objetivo 100 %):** `scripts/public_api_coverage.py` lee `build/coverage/coverage.filtered.info` y compara los registros de aciertos de función con las declaraciones `LOGCORE_API` de `include/logcore/`. Soporta `FNA:<índice>,<hits>,<nombre>` (lcov 2.x, usado en CI) y `FNDA:<hits>,<nombre>` (lcov 1.x). El job `coverage (linux-gcc)` imprime `Public API coverage: X/Y ...` y `STATUS: COMPLETE` o `INCOMPLETE`. Por defecto es informativo (`--strict` existe para uso local, pero no se habilita en CI). El flag `--require-function-data` hace fallar explícitamente un reporte sin registros `FNA`/`FNDA`, evitando un falso `0/N`.
2. **Escenarios críticos:** verificados por tests con nombre y evidencia CTest (tabla siguiente), no por un porcentaje de cobertura.
3. **Ramas, condiciones y contratos:** la cobertura de funciones no los sustituye (spec RNF-011); se cubren con los tests listados y se vigilan con sanitizers (RNF-012), ABI (RNF-020) y formato/trazabilidad (RNF-010, §12.4).

## Seguimiento de objetivos (spec RNF-011)

| Objetivo (spec RNF-011) | Evidencia | Estado |
|---|---|---|
| 100 % de funciones públicas ejecutadas por tests | `scripts/public_api_coverage.py` sobre reporte lcov (CI job `coverage (linux-gcc)`) | Medible (informativo) |
| Cobertura de ramas críticas | `tests/unit/` (format, logger_sinks, logger_dispatch, macros) + reporte lcov/gcov | Cubierto por tests; sin gate de % |
| Casos de concurrencia | `tests/unit/test_concurrency.c`, `tests/unit/test_stress.c` (RNF-015/RNF-016) | Cubierto |
| Fallos controlados de memoria e I/O | `tests/unit/test_logger_create.c`, `test_file_sink.c`, `test_custom_sink.c`; hooks de error en `test_internal_test_hooks.c` | Cubierto (parcial OOM/I/O inyectado; ver notas RF-007) |
| Casos límite del parser | `tests/unit/test_format_printf.c`, `test_escape.c`, `test_message_size.c` (RNF-014) | Cubierto |
| Destrucción parcial de Logger y reintentos | `tests/unit/test_logger_sinks.c`, `test_concurrency.c` (ventana DESTROYING) | Cubierto |
| Conservación del estado de Sink con destrucción pendiente | `tests/unit/test_logger_dispatch.c`, `test_concurrency.c` | Cubierto |
| Ausencia de doble destrucción de Sink liberados | `tests/unit/test_custom_sink.c`, `test_logger_sinks.c` | Cubierto |
| Conservación de errores de cierre de archivos entre intentos | `tests/unit/test_file_sink.c` | Cubierto (según notas RF-007) |

## Criterios de aceptación

- [x] Definir un criterio medible que no modifique la spec ni duplique sus contratos.
- [x] Medir funciones públicas ejecutadas desde el reporte de cobertura existente (RNF-018).
- [x] Publicar el resultado en CI sin bloquear el job por un umbral global.
- [x] Mantener trazabilidad por objetivo en `docs/traceability.md`.

## Consideraciones

- El check es informativo por decisión de proceso: la spec no exige un gate de porcentaje y RNF-018 tampoco lo implementa. `--require-function-data` sí es bloqueante, pero solo ante un reporte mal generado (sin datos de funciones), no por un porcentaje bajo.
- El check debe entender ambos formatos de tracefile de lcov: `FNA` (2.x) y `FNDA` (1.x). Un reporte con solo líneas `DA` no es evidencia de cobertura de funciones.
- `--strict` permite convertir el aviso en fallo local si se decide endurecer el criterio en el futuro; no se usa en CI en este corte.
- Este US es seguimiento, no fuente normativa: los contratos siguen en `docs/specification.md` §12 (RNF-011).
