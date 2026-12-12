# RF-015 — Destrucción

## Metadatos

- **Requisito:** RF-015
- **Fuente:** `docs/specification.md` §4 (RF-015), §5.3.1, §6.1; diseño `core-logger`, `sinks`, `platform`
- **Estado:** Implementada (contrato base cubierto por destroy; CI local en verde, PR remota pendiente)
- **Rama:** `rf/RF-015-destruction`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/sinks.md`, `docs/design/platform.md`
- **ADR:** `docs/adr/0001-sink-ownership.md`, `docs/adr/0002-logger-synchronization-model.md`
- **Tests:** `tests/unit/test_logger_create.c` (CTest: `logger_create`, labels `unit;RF-001;RF-015`), `tests/unit/test_logger_sinks.c` (CTest: `logger_sinks`, labels `unit;RF-005;RF-015`), `tests/unit/test_logger_dispatch.c` (CTest: `logger_dispatch`, labels `unit;RF-003;RF-009;RF-013`).

## Historia de usuario

Como consumidor de LogCore,
quiero que la destrucción del `Logger` sea explícita, síncrona y gestione los sinks asociados en orden LIFO,
para liberar los recursos del logger y de sus sinks de forma determinada y sin dejar operaciones pendientes.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** La destrucción será explícita y síncrona.
- [x] **CA-2:** Los sinks asociados al logger se destruirán en orden inverso al de incorporación (LIFO).
- [x] **CA-3:** El proceso de distribución continuará respetando el orden FIFO.
- [x] **CA-4:** El consumidor deberá garantizar que no existan operaciones concurrentes ni nuevos accesos durante la destrucción del logger.
- [x] **CA-5:** `logcore_logger_destroy(NULL)` devolverá `LOG_STATUS_INVALID_ARGUMENT`.
- [x] **CA-6:** Si el logger es válido y `*logger` es `NULL`, `logcore_logger_destroy` devolverá `LOG_STATUS_OK` sin realizar operaciones.
- [x] **CA-7:** Si la destrucción tiene éxito, liberará los recursos asociados y establecerá `*logger` en `NULL`.
- [x] **CA-8:** Las funciones específicas de destrucción aceptarán el tipo correspondiente y rechazarán destrucción directa si el ownership fue transferido.
- [x] **CA-9:** No existirá una función genérica `logcore_sink_destroy` en el MVP.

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
| Destrucción de logger con sinks | unit | RF-015 | Pasando | LIFO y liberación (`logger_sinks`). |
| `logcore_logger_destroy(NULL)` -> invalid argument | unit | RF-015 | Pasando | `test_logger_create` (`logger_create`). |
| Logger con `*logger == NULL` -> OK | unit | RF-015 | Pasando | `test_logger_create` (`logger_create`). |
| Ownership transferido -> NOT_APPLICABLE en destroy específico | unit | RF-015 | Pasando | `test_logger_sinks` / `test_logger_dispatch` / `test_custom_sink`. |
| Funciones específicas por tipo | unit | RF-015 | Pasando | console/file/custom (`console_sink`, `file_sink`, `custom_sink`). |
