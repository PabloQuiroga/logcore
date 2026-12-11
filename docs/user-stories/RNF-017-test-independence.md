# RNF-017 — Pruebas independientes

## Metadatos

- **Requisito:** RNF-017
- **Fuente:** `docs/specification.md` §13 (RNF-017)
- **Estado:** Implementada (CI verde, mergeada en develop, PR #53)
- **Rama:** `rnf/RNF-017-test-independence`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/sinks.md`, `docs/design/platform.md`
- **ADR:** —
- **Tests:** ajustes en `tests/unit/test_file_sink.c`, `tests/unit/test_logger_name.c`, `tests/unit/test_logger_level.c`

## Historia de usuario

Como mantenedor de LogCore,
quiero que los tests sean independientes y deterministas en su coordinación,
para poder ejecutarlos en cualquier orden/aislados sin falsos positivos ni residuos.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] `test_file_sink.c` usa ruta temporal única por ejecución y limpia el archivo en setup/teardown (sin ruta compartida fija).
- [x] `test_logger_name.c` y `test_logger_level.c` usan número fijo de iteraciones (sin sleeps arbitrarios para duración).
- [x] `test_concurrency.c` mantiene espera acotada por condición/flag (`wait_for_flag`) con yield/sleep acotado (decisión explícita; no establece orden por tiempo).
- [x] Los tests modificados pasan individualmente y en suite completa.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| FileSink usa path temporal y cleanup | unit/higiene | RNF-017 | Pasando | `test_file_sink.c`. |
| Concurrencia name/level con iteraciones fijas | unit/concurrency | RNF-017 | Pasando | `test_logger_name.c`, `test_logger_level.c`. |

## Consideraciones

- El helper `wait_for_flag` en `test_concurrency.c` conserva sleep/yield acotado por diseño (coordinación por condición), no como mecanismo de ordenamiento.
- La auditoría no encontró otras rutas compartidas fijas en tests.
