# RF-016 — Macros de conveniencia

## Metadatos

- **Requisito:** RF-016
- **Fuente:** `docs/specification.md` §4 (RF-016), §5.1
- **Estado:** En análisis
- **Rama:** `rf/RF-016-macros`
- **Diseño:** `docs/design/core-logger.md`
- **ADR:** —
- **Tests:** `tests/unit/test_macros.c` (CTest: `macros`, labels `unit;RF-016`) (pendiente)

## Historia de usuario

Como consumidor de LogCore,
quiero macros de conveniencia por nivel (`LOGCORE_TRACE`..`LOGCORE_FATAL`),
para registrar mensajes con menos boilerplate manteniendo `LogStatus` y la posibilidad de deshabilitar niveles en compilación.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [ ] **CA-1:** Se ofrecen macros para los seis niveles: `LOGCORE_TRACE`, `LOGCORE_DEBUG`, `LOGCORE_INFO`, `LOGCORE_WARN`, `LOGCORE_ERROR`, `LOGCORE_FATAL`.
- [ ] **CA-2:** Las macros reciben `logger`, `format` y argumentos variádicos.
- [ ] **CA-3:** Las macros devuelven `LogStatus`.
- [ ] **CA-4:** Cuando están habilitadas, evalúan cada argumento una sola vez.
- [ ] **CA-5:** Pueden deshabilitarse individualmente mediante `LOGCORE_DISABLE_TRACE/DEBUG/INFO/WARN/ERROR/FATAL`.
- [ ] **CA-6:** Cuando una macro de nivel está deshabilitada, no evalúa ninguno de sus argumentos y devuelve `LOG_STATUS_OK`.
- [ ] **CA-7:** Las macros no son símbolos exportados de la biblioteca.
- [ ] **CA-8:** La API principal continúa siendo `logcore_logger_log()`.

## Análisis detallado de cambios incluidos

- **`include/logcore/logger.h` (o header público correspondiente):** definir macros de conveniencia y guardas `LOGCORE_DISABLE_*`.
- **`tests/unit/test_macros.c`:** cobertura de retorno, dispatch por nivel y no-evaluación de argumentos cuando está deshabilitada.
- **`tests/unit/CMakeLists.txt`:** registro del test `macros`.

## Fuente de alcance

- Este PR cubre RF-016 (macros de conveniencia por nivel).
- La semántica de `logcore_logger_log()` ya está cubierta por RFs previos.

## Pendiente / fuera de alcance

- Macros adicionales no definidas por la especificación.
- Cambios en la API principal `logcore_logger_log()`.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Macros habilitadas delegan a `logcore_logger_log` con el nivel correcto | unit | RF-016 | Pendiente | `macros`. |
| Macros devuelven `LogStatus` | unit | RF-016 | Pendiente | `macros`. |
| Argumentos evaluados una sola vez cuando están habilitadas | unit | RF-016 | Pendiente | contador de efectos secundarios. |
| Macro deshabilitada no evalúa argumentos y devuelve `LOG_STATUS_OK` | unit | RF-016 | Pendiente | compilar con `-DLOGCORE_DISABLE_*`. |
