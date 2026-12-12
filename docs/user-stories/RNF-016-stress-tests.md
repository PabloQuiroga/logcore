# RNF-016 — Stress testing

## Metadatos

- **Requisito:** RNF-016
- **Fuente:** `docs/specification.md` §13 (RNF-016)
- **Estado:** Implementada (CI verde, mergeada en develop, PR #51)
- **Rama:** `rnf/RNF-016-stress-tests`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/sinks.md`
- **ADR:** [ADR-0002](../adr/0002-logger-synchronization-model.md), [ADR-0006](../adr/0006-filesink-path-reservation.md)
- **Tests:** `tests/unit/test_stress.c` (CTest: `stress_logger_log`, labels `unit;stress;RNF-016`)

## Historia de usuario

Como mantenedor de LogCore,
quiero pruebas de stress con carga concurrente sostenida,
para detectar corrupción, pérdidas inesperadas o fallos bajo contención realista.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] N hilos (4) × M mensajes (500) concurrentes sobre un mismo logger/sink no producen pérdidas inesperadas (`count == N*M`).
- [x] El sink recibe registros no nulos/no vacíos (verificación mínima de integridad).
- [x] No hay errores de resultado/diagnóstico en las llamadas de log.
- [x] La prueba es determinista y acotada (apta para CI).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| 4 hilos × 500 mensajes INFO, mismo logger, custom sink contador | stress/concurrency | RNF-016 | Pasando | `test_stress_concurrent_log_calls_no_loss`; verifica count, sin fallos, sin corrupción obvia. |

## Consideraciones

- La prueba usa un custom sink in-memory para mantener determinismo y evitar I/O.
- Escenarios de stress específicos de FileSink/I/O pueden añadirse como seguimiento.
