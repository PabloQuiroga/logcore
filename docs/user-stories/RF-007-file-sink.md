# RF-007 — FileSink

## Metadatos

- **Requisito:** RF-007, RF-005, RF-008, RF-009 (integración parcial)
- **Fuente:** `docs/specification.md` §4 (RF-007), §5.7 (API FileSink), §5.3.4, §10.3
- **Estado:** Implementada (contrato base; pendientes OOM y fallo de escritura/flush)
- **Rama:** `rf/RF-007-file-sink`
- **Diseño:** `docs/design/sinks.md` §5, §8 decisiones fijadas
- **ADR:** `docs/adr/0006-filesink-path-reservation.md`
- **Tests:** `tests/unit/test_file_sink.c`

## Historia de usuario

Como consumidor de LogCore,
quiero que los registros se escriban en un archivo mediante FileSink,
para que el logging persista de forma determinista y con las reglas de apertura definidas.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** `logcore_file_sink_create()` exige `out_sink` no nulo; ante `NULL` devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- [x] **CA-2:** `path` obligatorio y no vacío; nulo/vacío → `LOG_STATUS_INVALID_ARGUMENT`; `*out_sink=NULL` en validación fallida.
- [x] **CA-3:** ante fallo de reserva de memoria → `LOG_STATUS_OUT_OF_MEMORY` y `*out_sink=NULL`. (ruta implementada; sin inyección de OOM en tests, limitación aceptada)
- [x] **CA-4:** fallo de apertura de archivo → `LOG_STATUS_PLATFORM_FAILURE`, `*out_sink=NULL` y reserva liberada.
- [x] **CA-5:** `append=false` trunca el archivo al crear; `append=true` conserva; archivo abierto en creación (binario: `"wb"`/`"ab"`).
- [x] **CA-6:** ruta ya reservada por otro `FileSink` → `LOG_STATUS_NOT_APPLICABLE`; no abre ni modifica el archivo.
- [x] **CA-7:** registro global de rutas reservadas: exclusividad incluso entre loggers (evidencia por reserva normalizada/conflicto; cobertura directa limitada).
- [x] **CA-8:** destrucción cierra el archivo y libera la reserva de ruta (evidenciado por destroy en tests y por liberación de reserva tras destroy).
- [ ] **CA-9:** cada registro se escribe como unidad completa (`record_size` bytes) + `fflush`; fallo → no flush/retry; error de sink. (camino feliz cubierto; fallo de escritura/flush sin inyección).

## Análisis detallado de cambios incluidos

- **API pública (`include/logcore/sink.h`):** declarar `logcore_file_sink_create()` y `logcore_file_sink_destroy()`.
- **Internal (`src/core/logcore_sink.c`):** implementación con registro global de rutas normalizadas (ADR-0006), apertura inmediata, write/flush y destroy.

## Fuente de alcance

- Este PR cubre el contrato de creación y escritura básico del `FileSink` con integración al pipeline existente de distribución (`RF-005`, `RF-008`, `RF-009`).
- Los detalles de `fsync`, reapertura automática y destrucción reintentable completo quedan fuera de alcance.

## Pendiente / fuera de alcance

- No hay seam de inyección de OOM/IO para forzar fallos de alloc/escritura/flush de forma determinista.
- `fsync`, reapertura automática y destrucción reintentable completa quedan fuera del alcance de esta US (ver spec).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Creación inicializa estado público | unit | RF-007 | Pasando | type FILE/id!=0/active/level TRACE. |
| Creación rechaza `out_sink` nulo | unit | RF-007 | Pasando | `INVALID_ARGUMENT`. |
| Creación rechaza `path` nulo/vacío | unit | RF-007 | Pasando | `INVALID_ARGUMENT`. |
| Creación ante fallo apertura | unit | RF-007 | Pasando | `PLATFORM_FAILURE`, `*out_sink=NULL`. |
| Apertura `append=false` trunca / `append=true` conserva | unit | RF-007 | Pasando | archivo real. |
| Reserva global de rutas: conflicto | unit | RF-007 | Pasando | `NOT_APPLICABLE`; segundo create no abre. |
| Escritura vía dispatch a archivo | unit | RF-007, RF-009 | Pasando | `logcore_logger_log` escribe registro en archivo. |
| OOM durante creación | unit | RF-007 | Aceptada (limitación) | Sin inyección de alloc; ruta implementada. |
| Fallo de escritura/flush | unit | RF-007 | Aceptada (limitación) | Sin inyección de I/O; contrato cubierto por RF-013 en sinks custom. |
