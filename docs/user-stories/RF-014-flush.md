# RF-014 — Flush

## Metadatos

- **Requisito:** RF-014
- **Fuente:** `docs/specification.md` §4 (RF-014), §5.3.4, §10.3
- **Estado:** Implementada (contrato base cubierto por dispatch; CI remota pendiente)
- **Rama:** `rf/RF-014-flush`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/sinks.md`, `docs/design/platform.md`
- **ADR:** `docs/adr/0003-result-and-diagnostic-model.md`, `docs/adr/0004-format-validation-before-vsnprintf.md`
- **Tests:** `tests/unit/test_logger_dispatch.c` (CTest: `logger_dispatch`, labels `unit;RF-003;RF-009;RF-013`), `tests/unit/test_console_sink.c` (CTest: `console_sink`, labels `unit;RF-006`), `tests/unit/test_file_sink.c` (CTest: `file_sink`, labels `unit;RF-007`)

## Historia de usuario

Como consumidor de LogCore,
quiero que ConsoleSink y FileSink realicen flush después de cada escritura exitosa,
para asegurar que el registro salga del buffer de stream/ archivo en cada evento persistido relevante.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** ConsoleSink y FileSink realizan flush después de cada escritura exitosa.
- [x] **CA-2:** CustomSink puede omitir el callback de flush.
- [x] **CA-3:** cuando no se proporcione callback de flush, la operación se considera exitosa.
- [x] **CA-4:** cualquier retorno distinto de `LOG_STATUS_OK` del callback flush se considera fallo del sink.

## Análisis detallado de cambios incluidos

- **`src/core/logcore_core.c`:** en la distribución, tras write OK, invocar flush (si existe) y tratar fallo como `SINK_FAILURE` (integración RF-013).
- **`src/core/logcore_sink.c`:** ConsoleSink/FileSink ya exponen flush (write+flush post-write); asegurar uso post-write exitoso.

## Fuente de alcance

- Este PR cubre RF-014 (flush tras escritura exitosa).
- No cubre persistencia física inmediata en almacenamiento (out of scope explícito).
- Destrucción (RF-015) y macros (RF-016) se tratan por separado.

## Pendiente / fuera de alcance

- Persistencia física inmediata en almacenamiento (fuera de alcance explícito).
- Destrucción (RF-015) y macros (RF-016) se tratan por separado.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| ConsoleSink flush tras escritura exitosa | unit | RF-014 | Pasando | dispatch + sink con flush. |
| FileSink flush tras escritura exitosa | unit | RF-014 | Pasando | dispatch + sink con flush. |
| CustomSink sin callback flush -> exitosa | unit | RF-014 | Pasando | custom sink sin flush. |
| Flush fallo -> `SINK_FAILURE` | unit | RF-014 | Pasando | dispatch con flush fallo. |
