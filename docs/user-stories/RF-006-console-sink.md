# RF-006 — ConsoleSink

## Metadatos

- **Requisito:** RF-006, RF-005, RF-008, RF-009 (integración parcial)
- **Fuente:** `docs/specification.md` §5.6, §5.5, §9.2; `docs/design/sinks.md` §4
- **Estado:** Implementada (CI verde, pendiente de merge a develop)
- **Rama:** `rf/RF-006-console-sink`
- **Diseño:** `docs/design/sinks.md`
- **ADR:** —
- **Tests:** `tests/unit/test_console_sink.c` (CTest: `console_sink`, labels `unit;RF-006`)

## Historia de usuario

Como consumidor de LogCore,
quiero que los registros TRACE, DEBUG e INFO se escriban en `stdout` y los registros WARN, ERROR y FATAL se escriban en `stderr`,
para que la salida del logger sea determinista y compatible con la consola.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** `logcore_console_sink_create()` exige `out_sink` no nulo; ante `NULL` devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- [ ] **CA-2:** ante fallo de asignación de memoria devuelve `LOG_STATUS_OUT_OF_MEMORY` y deja `*out_sink` en `NULL`.
- [ ] **CA-3:** el `ConsoleSink` se publica solo cuando está completamente inicializado.
- [ ] **CA-4:** TRACE, DEBUG e INFO se escriben en `stdout`; WARN, ERROR y FATAL en `stderr`.
- [ ] **CA-5:** cada registro se escribe como unidad completa con longitud explícita; si la escritura es exitosa, se ejecuta `fflush()`.
- [ ] **CA-6:** si la escritura falla o queda incompleta, no se ejecuta `fflush()`, no hay reintentos ni escritura parcial.
- [ ] **CA-7:** errores ordinarios de escritura/vaciado se reportan como fallo del Sink (`LOG_RESULT_SINK_FAILURE`); fallos de sincronización se reportan como plataforma (`LOG_STATUS_PLATFORM_FAILURE`).
- [ ] **CA-8:** todas las instancias de ConsoleSink comparten mecanismo interno de sincronización para serializar escritura y vaciado.

## Análisis detallado de cambios incluidos

- **Internal (`src/core/logcore_sink.c`):** implementar `logcore_console_sink_create()` y destrucción del `ConsoleSink`, con mecanismo compartido de sincronización y callbacks de escritura/vaciado.
- **Testing:** `tests/unit/test_console_sink.c` con casos de creación, estado público, nivel, escritura a streams, fallos y destrucción.
- **Sin cambios de API pública adicionales** más allá de `logcore_console_sink_create()`.

## Fuente de alcance

- Este PR cubre el contrato de creación y escritura básico del `ConsoleSink` con integración al pipeline existente de distribución (`RF-005`, `RF-008`, `RF-009`).
- Los sinks reales de consola/archivo se integran mediante el dispatch existente; los detalles de cierre de `stdout`/`stderr` quedan fuera de alcance.

## Pendiente / fuera de alcance

- CA-2/CA-3/CA-4..CA-8: no hay seam de inyección de OOM/IO ni captura portable de stdout/stderr en tests unitarios; el comportamiento queda respaldado por implementación y revisión de código.
- La sincronización compartida se apoya en el mutex global de consola (RNF-002) pero no tiene prueba dedicada de contención específica de ConsoleSink.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Creación inicializa estado público | unit | RF-006 | Pasando | type/id/active/level. |
| Creación rechaza `out_sink` nulo | unit | RF-006 | Pasando | `INVALID_ARGUMENT`. |
| Creación ante OOM | unit | RF-006 | Aceptada (limitación) | Sin inyección de malloc; ruta de error implementada. |
| Escritura stdout/stderr por nivel | unit | RF-006, RF-009 | Aceptada (limitación) | Sin captura portable de stdio en unit tests; ruta implementada. |
| Escritura falla / flush falla | unit | RF-006, RF-013 | Aceptada (limitación) | Sin inyección de fallos de IO/flush. |
| Sincronización compartida | unit | RF-006, RNF-002 | Aceptada (limitación) | Mutex global implementado; sin test de contención dedicado. |
| Destrucción y ownership | unit | RF-005, RF-006 | Pasando (indirecto) | Ciclo de vida/ownership cubierto por tests de logger/sink (RF-005/RF-008). |
