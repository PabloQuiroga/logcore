# RF-015 — Destrucción

## Metadatos

- **Requisito:** RF-015
- **Fuente:** `docs/specification.md` §4 (RF-015), §5.3.1, §6.1; diseño `core-logger`, `sinks`, `platform`
- **Estado:** En análisis
- **Rama:** `rf/RF-015-destruction`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/sinks.md`, `docs/design/platform.md`
- **ADR:** `docs/adr/0001-sink-ownership.md`, `docs/adr/0002-logger-synchronization-model.md`
- **Tests:** `tests/unit/test_logger_create.c`, `tests/unit/test_logger_sinks.c`, `tests/unit/test_logger_dispatch.c`

## Historia de usuario

Como consumidor de LogCore,
quiero que la destrucción del `Logger` sea explícita, síncrona y gestione los sinks asociados en orden LIFO,
para liberar los recursos del logger y de sus sinks de forma determinada y sin dejar operaciones pendientes.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [ ] **CA-1:** La destrucción será explícita y síncrona.
- [ ] **CA-2:** Los sinks asociados al logger se destruirán en orden inverso al de incorporación (LIFO).
- [ ] **CA-3:** El proceso de distribución continuará respetando el orden FIFO.
- [ ] **CA-4:** El consumidor deberá garantizar que no existan operaciones concurrentes ni nuevos accesos durante la destrucción del logger.
- [ ] **CA-5:** `logcore_logger_destroy(NULL)` devolverá `LOG_STATUS_INVALID_ARGUMENT`.
- [ ] **CA-6:** Si el logger es válido y `*logger` es `NULL`, `logcore_logger_destroy` devolverá `LOG_STATUS_OK` sin realizar operaciones.
- [ ] **CA-7:** Si la destrucción tiene éxito, liberará los recursos asociados y establecerá `*logger` en `NULL`.
- [ ] **CA-8:** Las funciones específicas de destrucción aceptarán el tipo correspondiente y rechazarán destrucción directa si el ownership fue transferido.
- [ ] **CA-9:** No existirá una función genérica `logcore_sink_destroy` en el MVP.

## Análisis detallado de cambios incluidos

- **`src/core/logcore_core.c`:** destrucción del logger y de sinks en orden LIFO con manejo de errores/reintentos.
- **`src/core/logcore_sink.c`:** destrucción específica por tipo de sink (`Console`, `File`, `Custom`) y ownership transferido.
- **`src/platform/logcore_platform.h/.c`:** sincronización y estados de ciclo de vida relevantes.

## Fuente de alcance

- Este PR cubre RF-015 (destrucción explícita y síncrona del logger/sinks).
- La persistencia física inmediata y el flush se tratan en RF-014.
- Macros de conveniencia se tratan en RF-016.

## Pendiente / fuera de alcance

- Cobertura de concurrencia durante destrucción (operaciones concurrentes no admitidas).
- Reintentos de destrucción incompletas (según diseño).
- Destrucción reintentable completa del `FileSink` (cierre fallido con liberación de reserva).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Destrucción de logger con sinks | unit | RF-015 | Pendiente | LIFO y liberación. |
| `logcore_logger_destroy(NULL)` -> invalid argument | unit | RF-015 | Pendiente | `test_logger_create`. |
| Logger con `*logger == NULL` -> OK | unit | RF-015 | Pendiente | `test_logger_create`. |
| Ownership transferido -> NOT_APPLICABLE en destroy específico | unit | RF-015 | Pendiente | `test_logger_sinks` / `test_logger_dispatch`. |
| Funciones específicas por tipo | unit | RF-015 | Pendiente | console/file/custom. |
