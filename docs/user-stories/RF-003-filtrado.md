# RF-003 — Filtrado

## Metadatos

- **Requisito:** RF-003
- **Fuente:** `docs/specification.md` §4 (RF-003), §5.1, §5.2, §5.3.4, §5.3.5, §7, §8, §10.3
- **Estado:** En análisis
- **Rama:** `rf/RF-003-filtrado`
- **Diseño:** `docs/design/core-logger.md`
- **ADR:** `docs/adr/0002-logger-synchronization-model.md`, `docs/adr/0003-result-and-diagnostic-model.md`, `docs/adr/0004-format-validation-before-vsnprintf.md`
- **Tests:** `tests/unit/test_logger_log_filter.c` (previsto)

## Historia de usuario

Como desarrollador de una aplicación en C que usa LogCore,
quiero que el procesamiento de mensajes aplique el filtrado por nivel y respete el orden de validación definido,
para evitar trabajo innecesario y obtener resultados coherentes (`NO_SINKS` / `FILTERED` / errores de validación) sin efectos secundarios indebidos.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [ ] **CA-1:** `out_result == NULL` devuelve `LOG_STATUS_INVALID_ARGUMENT` (sin inicialización posible).
- [ ] **CA-2:** si `out_result != NULL`, se inicializa en `LOG_RESULT_NOT_EXECUTED` antes de las demás validaciones.
- [ ] **CA-3:** si `out_diagnostic` es coherente, se inicializan `sink_errors_count=0`, `sink_errors_total=0`, `sink_errors_truncated=false` antes de validar los demás argumentos; si es incoherente, devuelve `LOG_STATUS_INVALID_ARGUMENT` sin modificar su contenido.
- [ ] **CA-4:** argumentos inválidos (`logger==NULL`, `format==NULL`, nivel fuera de rango) devuelven `LOG_STATUS_INVALID_ARGUMENT` y conservan `out_result == LOG_RESULT_NOT_EXECUTED`.
- [ ] **CA-5:** la admisión/mutex sigue §10.3; fallo de plataforma en admisión/mutex devuelve `LOG_STATUS_PLATFORM_FAILURE` y establece `LOG_RESULT_PLATFORM_FAILURE` sin procesar ni invocar callbacks.
- [ ] **CA-6:** si el `Logger` no está en `ACTIVE`, devuelve `LOG_STATUS_OK` + `LOG_RESULT_INVALID_STATE` (o `PLATFORM_FAILURE` si `FAULTED`) y no valida formato ni obtiene timestamp ni invoca callbacks.
- [ ] **CA-7:** la validación sintáctica del formato ocurre antes de comprobar existencia de sinks y antes de filtrar; un formato inválido produce `LOG_STATUS_OK` + `LOG_RESULT_INVALID_FORMAT` incluso sin sinks o con mensaje filtrado.
- [ ] **CA-8:** si no hay sinks incorporados, devuelve `LOG_STATUS_OK` + `LOG_RESULT_NO_SINKS`.
- [ ] **CA-9:** si el nivel del `Logger` filtra el mensaje (`message_level < configured_level`), devuelve `LOG_STATUS_OK` + `LOG_RESULT_FILTERED`.
- [ ] **CA-10:** si el `Logger` acepta pero ningún sink resulta aplicable por su nivel individual, devuelve `LOG_STATUS_OK` + `LOG_RESULT_FILTERED`.
- [ ] **CA-11:** `LOG_RESULT_NO_SINKS` y `LOG_RESULT_FILTERED` no obtienen timestamp, no ejecutan `vsnprintf()` ni invocan callbacks.
- [ ] **CA-12:** `logcore_logger_log_simple()` aplica las mismas reglas y devuelve el mismo `LogStatus` que `logcore_logger_log()` equivalente (sin diagnóstico/result expuestos).

## Análisis detallado de cambios incluidos

- **API pública (`include/logcore/logger.h`):** agregar tipos/enums de §5.1/§5.2 necesarios para logging (`LogResult`, `LogSinkType`, `LogSinkErrorType`, `LogSinkError`, `LogDiagnostic`) y declarar `logcore_logger_log()` / `logcore_logger_log_simple()` (§5.3.4/§5.3.5).
- **Core (`src/core/logcore_core.c`):** implementar pipeline mínimo de logging hasta la etapa de filtrado/resultado temprano: validación de `out_result`/diagnóstico/args, admisión+estado ACTIVE (reutilizando modelo existente), validación sintáctica de formato, comprobación de sinks, filtrado por nivel del logger y resultado temprano. Reutilizar lock/unlock interno.
- **Parser interno (nuevo, mínimo):** validador sintáctico de formato printf ISO C17 (sin asignaciones, sin evaluar va_list) requerido por CA-7/RF-011; alcance limitado a la validación sintáctica definida en §4 RF-011 (detectar `%n`, posicionales, incompletos, inválidos, `%%`).
- **Platform/Internal:** sin cambios previstos, salvo exposición ya existente.
- **Tests:** unitarios para CA-1..CA-9/CA-11 observables en el estado actual (sin sinks). CA-10 y distribución quedan para cuando existan sinks (RF-005/RF-006..RF-008).
- **Fuera de alcance:** formateo real con `vsnprintf()`, timestamp, construcción/escape de registro, distribución a sinks, flush, errores de escritura, tamaño de mensajes (RF-005, RF-009..RF-014). El parser completo/compatibilidad de tipos no se verifica aquí.
- **Dependencias:** RF-001/RF-002 (estado/nivel), RF-011 (parser sintáctico, mínimo necesario aquí), RF-005/RF-006..RF-008 (sinks para CA-10/distribución), ADR-0002/0003/0004.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| `log` rechaza `out_result == NULL` | unit | RF-003 | Pendiente | `LOG_STATUS_INVALID_ARGUMENT`. |
| `log` inicializa `out_result` en `NOT_EXECUTED` antes de validar args | unit | RF-003 | Pendiente | `out_result` centinela. |
| diagnóstico coherente se inicializa; incoherente no se modifica y falla | unit | RF-003 | Pendiente | Combinaciones `sink_errors`/`capacity`. |
| args inválidos (`logger`/`format` NULL, nivel fuera de rango) conservan `NOT_EXECUTED` | unit | RF-003 | Pendiente | Tabla de casos. |
| logger sin sinks devuelve `NO_SINKS` | unit | RF-003 | Pendiente | Estado válido, nivel aceptado, formato válido. |
| logger filtra por nivel devuelve `FILTERED` | unit | RF-003 | Pendiente | `message_level < configured_level`. |
| formato inválido gana sobre no-sinks/filtro | unit | RF-003 | Pendiente | CA-7 (orden). |
| `log_simple` propaga `LogStatus` equivalente | unit | RF-003 | Pendiente | Casos representativos. |
| sin timestamp/vsnprintf/callbacks en `NO_SINKS`/`FILTERED` | unit | RF-003 | Pendiente | Evidencia indirecta (sin rutas); reforzar con hooks cuando existan. |
| logger no ACTIVE devuelve `INVALID_STATE` | unit | RF-003 | Pendiente | Requiere mecanismo de prueba (hook/estado interno) o se difiere. |
| logger acepta pero ningún sink aplicable devuelve `FILTERED` | unit | RF-003 | Pendiente | Bloqueado por RF-005/RF-008. |

## Consideraciones futuras

- **Parser RF-011:** implementar el validador completo conforme a §4 RF-011/ADR-0004 como módulo interno reutilizable; los tests de parser deben crecer con casos de gramática ISO C17.
- **CA-6 (no ACTIVE):** definir estrategia de prueba determinista (hook interno o escenario de destrucción controlada) sin exponer estado.
- **CA-10 (sink-level filter):** verificable cuando existan sinks y configuración de nivel por sink (RF-005/RF-008).
- **Diagnóstico:** pruebas de truncamiento/FIFO quedan para RF-013 con sinks reales.
- **No efectos secundarios:** al existir timestamp/vsnprintf, agregar hooks para probar que `NO_SINKS`/`FILTERED` no los ejecutan.
