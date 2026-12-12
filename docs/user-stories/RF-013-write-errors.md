# RF-013 — Errores de escritura

## Metadatos

- **Requisito:** RF-013
- **Fuente:** `docs/specification.md` §4 (RF-013), §10.3, §11.3
- **Estado:** Implementada (contrato base cubierto por dispatch; pendiente CI remota)
- **Rama:** `rf/RF-013-write-errors`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/sinks.md`
- **ADR:** `docs/adr/0003-result-and-diagnostic-model.md`, `docs/adr/0006-filesink-path-reservation.md` (sinks), `docs/adr/0008-*` (pendiente)
- **Tests:** `tests/unit/test_logger_dispatch.c` (CTest: `logger_dispatch`, labels `unit;RF-003;RF-009;RF-013`), `tests/unit/test_custom_sink.c`, `tests/unit/test_file_sink.c` (integración)

## Historia de usuario

Como consumidor de LogCore,
quiero que la distribución reporte fallos de escritura/flush de sinks sin interrumpir la continuidad,
para poder diagnosticar errores de persistencia sin perder registros posteriores.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** cada sink recibe el registro completo como unidad lógica de escritura.
- [x] **CA-2:** escritura incompleta → fallida (sin reintentos automáticos).
- [x] **CA-3:** si un sink falla, no se ejecuta su flush.
- [x] **CA-4:** fallo de sink no impide distribución hacia los siguientes sinks aplicables.
- [x] **CA-5:** fallos devueltos por callbacks de sink (incl. `LOG_STATUS_PLATFORM_FAILURE`) se consideran fallos de sink y no interrumpen la distribución.
- [x] **CA-6:** errores internos de plataforma de LogCore que impidan continuar distribución → interrupción inmediata; no se invocan callbacks de sinks restantes.

## Análisis detallado de cambios incluidos

- **`src/core/logcore_core.c`:** validar/asegurar que un sink con write/flush fallido reporta error en diagnóstico y continúa con los siguientes sinks; no ejecutar flush tras fallo de write.
- **Sinks con callback:** asegurar que write no reporta OK con fallo parcial y que flush se omite tras write fallido.
- **CustomSink:** error de callback (incl. platform failure) no interrumpe distribución.

## Fuente de alcance

- Este PR cubre RF-013 (errores de escritura) para el contrato de distribución.
- Sinks con write/flush ya existentes (Console/File/Custom) quedan como superficie para probar el comportamiento.
- RF-015 (destrucción) se trata por separado.

## Pendiente / fuera de alcance

- Cobertura de fallo de write/flush por inyección en todos los sinks (parcialmente cubierto en RF-009/RF-007/Custom).
- Destrucción reintentable y ownership transferido al logger (RF-015).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Fallo de sink no impide siguiente sink | unit | RF-013 | Pasando | `test_dispatch_write_failure_reports_sink_failure_and_continues`. |
| Fallo de write no ejecuta flush | unit | RF-013 | Pasando | `cap1.flush_calls == 0` tras write fail. |
| Fallo de flush reporta y continúa | unit | RF-013 | Pasando | `test_dispatch_flush_failure_reports_sink_failure`. |
| Error platform de callback continúa distribución | unit | RF-013 | Pasando | callback status platform failure -> sink failure. |
| Escritura completa como unidad lógica | unit | RF-013 | Pasando | asserts de `last_record`/tamaño. |
