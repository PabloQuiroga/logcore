# RF-007 — FileSink

## Metadatos

- **Requisito:** RF-007, RF-005, RF-008, RF-009 (integración parcial)
- **Fuente:** `docs/specification.md` §4 (RF-007), §5.7 (API FileSink), §5.3.4, §10.3
- **Estado:** En análisis
- **Rama:** `rf/RF-007-file-sink`
- **Diseño:** `docs/design/sinks.md` §5, §8 decisiones fijadas
- **ADR:** `docs/adr/0006-filesink-path-reservation.md`
- **Tests:** `tests/unit/test_file_sink.c` (previsto)

## Historia de usuario

Como consumidor de LogCore,
quiero que los registros se escriban en un archivo mediante FileSink,
para que el logging persista de forma determinista y con las reglas de apertura definidas.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [ ] **CA-1:** `logcore_file_sink_create()` exige `out_sink` no nulo; ante `NULL` devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- [ ] **CA-2:** `path` obligatorio y no vacío; nulo/vacío → `LOG_STATUS_INVALID_ARGUMENT`; `*out_sink=NULL` en validación fallida.
- [ ] **CA-3:** ante fallo de reserva de memoria → `LOG_STATUS_OUT_OF_MEMORY` y `*out_sink=NULL`.
- [ ] **CA-4:** fallo de apertura de archivo → `LOG_STATUS_PLATFORM_FAILURE`, `*out_sink=NULL` y reserva liberada.
- [ ] **CA-5:** `append=false` trunca el archivo al crear; `append=true` conserva; archivo abierto en creación (binario: `"wb"`/`"ab"`).
- [ ] **CA-6:** ruta ya reservada por otro `FileSink` → `LOG_STATUS_NOT_APPLICABLE`; no abre ni modifica el archivo.
- [ ] **CA-7:** registro global de rutas reservadas: exclusividad incluso entre loggers.
- [ ] **CA-8:** destrucción cierra el archivo y libera la reserva de ruta.
- [ ] **CA-9:** cada registro se escribe como unidad completa (`record_size` bytes) + `fflush`; fallo → no flush/retry; error de sink.

## Análisis detallado de cambios incluidos

- **API pública (`include/logcore/sink.h`):** declarar `logcore_file_sink_create()` y `logcore_file_sink_destroy()`.
- **Internal (`src/core/logcore_sink.c`):** implementación con registro global de rutas normalizadas (ADR-0006), apertura inmediata, write/flush y destroy.

## Fuente de alcance

- Este PR cubre el contrato de creación y escritura básico del `FileSink` con integración al pipeline existente de distribución (`RF-005`, `RF-008`, `RF-009`).
- Los detalles de `fsync`, reapertura automática y destrucción reintentable completo quedan fuera de alcance.

## Pendiente / fuera de alcance

- CA-3 (OOM) sin cobertura de test.
- CA-9 (fallos de escritura/flush) sin cobertura de test.
- Destroy vía ownership transferido al `Logger` (RF-005) sin cobertura.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Creación inicializa estado público | unit | RF-007 | Pendiente | type/id/active/level. |
| Creación rechaza `out_sink` nulo | unit | RF-007 | Pendiente | `INVALID_ARGUMENT`. |
| Creación rechaza `path` nulo/vacío | unit | RF-007 | Pendiente | `INVALID_ARGUMENT`. |
| Creación ante fallo apertura | unit | RF-007 | Pendiente | `PLATFORM_FAILURE`, `*out_sink=NULL`. |
| Apertura `append=false` trunca / `append=true` conserva | unit | RF-007 | Pendiente | archivo real. |
| Reserva global de rutas: conflicto | unit | RF-007 | Pendiente | `NOT_APPLICABLE`, sin abrir. |
| Escritura vía dispatch a archivo | unit | RF-007/RF-009 | Pendiente | registro en archivo. |
| Destrucción y liberación de reserva | unit | RF-005, RF-007 | Pendiente | tras transferencia `NOT_APPLICABLE`. |
