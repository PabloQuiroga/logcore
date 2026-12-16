# RF-003 — Filtrado

## Metadatos

- **Requisito:** RF-003
- **Fuente:** `docs/specification.md` §4 (RF-003), §5.1, §5.2, §5.3.4, §5.3.5, §7, §8, §10.3
- **Estado:** En progreso
- **Rama:** `rf/RF-003-filtrado`
- **Diseño:** `docs/design/core-logger.md`
- **ADR:** `docs/adr/0002-logger-synchronization-model.md`, `docs/adr/0003-result-and-diagnostic-model.md`, `docs/adr/0004-format-validation-before-vsnprintf.md`
- **Tests:** `tests/unit/test_logger_log_filter.c`

## Historia de usuario

Como desarrollador de una aplicación en C que usa LogCore,
quiero que el procesamiento de mensajes aplique el filtrado por nivel y respete el orden de validación definido,
para evitar trabajo innecesario y obtener resultados coherentes (`NO_SINKS` / `FILTERED` / errores de validación) sin efectos secundarios indebidos.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** `out_result == NULL` devuelve `LOG_STATUS_INVALID_ARGUMENT` (sin inicialización posible).
- [x] **CA-2:** si `out_result != NULL`, se inicializa en `LOG_RESULT_NOT_EXECUTED` antes de las demás validaciones.
- [x] **CA-3:** si `out_diagnostic` es coherente, se inicializan `sink_errors_count=0`, `sink_errors_total=0`, `sink_errors_truncated=false` antes de validar los demás argumentos; si es incoherente, devuelve `LOG_STATUS_INVALID_ARGUMENT` sin modificar su contenido.
- [x] **CA-4:** argumentos inválidos (`logger==NULL`, `format==NULL`, nivel fuera de rango) devuelven `LOG_STATUS_INVALID_ARGUMENT` y conservan `out_result == LOG_RESULT_NOT_EXECUTED`.
- [~] **CA-5:** la admisión/mutex sigue §10.3; fallo de plataforma en admisión/mutex devuelve `LOG_STATUS_PLATFORM_FAILURE` y establece `LOG_RESULT_PLATFORM_FAILURE` sin procesar ni invocar callbacks. (mapeo implementado; falta prueba con inyección de fallo de plataforma).
- [~] **CA-6:** si el `Logger` no está en `ACTIVE`, devuelve `LOG_STATUS_OK` + `LOG_RESULT_INVALID_STATE` (o `PLATFORM_FAILURE` si `FAULTED`) y no valida formato ni obtiene timestamp ni invoca callbacks. (mapeo implementado; falta escenario determinista de estado no-ACTIVE).
- [x] **CA-7:** la validación sintáctica del formato ocurre antes de comprobar existencia de sinks y antes de filtrar; un formato inválido produce `LOG_STATUS_OK` + `LOG_RESULT_INVALID_FORMAT` incluso sin sinks o con mensaje filtrado.
- [x] **CA-8:** si no hay sinks incorporados, devuelve `LOG_STATUS_OK` + `LOG_RESULT_NO_SINKS`.
- [~] **CA-9:** si el nivel del `Logger` filtra el mensaje (`message_level < configured_level`), devuelve `LOG_STATUS_OK` + `LOG_RESULT_FILTERED`. (código implementado; sin sinks no es observable porque el paso 9 devuelve `NO_SINKS` antes del paso 10 — verificado por test de precedencia).
- [ ] **CA-10:** si el `Logger` acepta pero ningún sink resulta aplicable por su nivel individual, devuelve `LOG_STATUS_OK` + `LOG_RESULT_FILTERED`. (bloqueado por RF-005/RF-008).
- [~] **CA-11:** `LOG_RESULT_NO_SINKS` y `LOG_RESULT_FILTERED` no obtienen timestamp, no ejecutan `vsnprintf()` ni invocan callbacks. (no existen rutas de timestamp/vsnprintf/callbacks en el pipeline actual; reforzar con hooks cuando existan).
- [x] **CA-12:** `logcore_logger_log_simple()` aplica las mismas reglas y devuelve el mismo `LogStatus` que `logcore_logger_log()` equivalente (sin diagnóstico/result expuestos).

## Análisis detallado de cambios incluidos

- **API pública (`include/logcore/logger.h`):** agregados tipos/enums de §5.1/§5.2 (`LogResult`, `LogSinkType`, `LogSinkErrorType`, `LogSinkError`, `LogDiagnostic`) y declaraciones de `logcore_logger_log()` / `logcore_logger_log_simple()`.
- **Core (`src/core/logcore_core.c`):** rutina interna común `logcore_internal_log_v()` (va_list) con pipeline temprano: validación `out_result`/diagnóstico/args, admisión+estado ACTIVE (reutilizando lock/admisión existente), validación sintáctica mínima de formato, comprobación de sinks, filtrado por nivel del logger y resultados tempranos. `logcore_logger_log_simple()` delega sin exponer result/diagnóstico.
- **Parser interno (mínimo):** validación sintáctica printf (rechaza `%n`, `*`, posicional `$`, especificador incompleto/inválido; reconoce `%%` y flags/ancho/precisión/longitud básicos). Sin asignaciones ni evaluación de argumentos.
- **Testing:** `tests/unit/test_logger_log_filter.c` (CTest `logger_log_filter`, label `unit;RF-003`).
- **Fuera de alcance:** formateo real con `vsnprintf()`, timestamp, construcción/escape de registro, distribución a sinks, flush, errores de escritura, tamaño de mensajes (RF-005, RF-009..RF-014). CA-10 bloqueado por ausencia de sinks.
- **Dependencias:** RF-001/RF-002 (estado/nivel), RF-011 (parser sintáctico, mínimo), RF-005/RF-006..RF-008 (sinks para CA-10/distribución), ADR-0002/0003/0004.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| `log` rechaza `out_result == NULL` | unit | RF-003 | Green | `LOG_STATUS_INVALID_ARGUMENT`. |
| `log` inicializa `out_result` en `NOT_EXECUTED` antes de validar args | unit | RF-003 | Green | `logger==NULL`, `out_result` centinela. |
| diagnóstico coherente se inicializa; incoherente no se modifica y falla | unit | RF-003 | Green | Combinaciones `sink_errors`/`capacity`; buffer no escrito. |
| args inválidos (`logger`/`format` NULL, nivel fuera de rango) conservan `NOT_EXECUTED` | unit | RF-003 | Green | Tabla de casos. |
| logger sin sinks devuelve `NO_SINKS` | unit | RF-003 | Green | Estado válido, nivel aceptado, formato válido. |
| no-sinks tiene precedencia sobre filtro de nivel del logger | unit | RF-003 | Green | Confirma orden §8: paso 9 antes que paso 10. |
| formato inválido gana sobre no-sinks/filtro | unit | RF-003 | Green | CA-7 (orden). |
| `log_simple` propaga `LogStatus` equivalente (args inválidos / filtrado por ruta temprana) | unit | RF-003 | Green | Casos representativos. |
| sin timestamp/vsnprintf/callbacks en `NO_SINKS`/`FILTERED` | unit | RF-003 | Aceptada (indirecto) | La ruta temprana retorna antes de formateo/timestamp; no hay hook de instrumentación dedicado. |
| logger no ACTIVE devuelve `INVALID_STATE` | unit | RF-003 | Aceptada (limitación) | No hay API pública para forzar estado no ACTIVE sin destruir; ruta defendida en código. |
| logger acepta pero ningún sink aplicable devuelve `FILTERED` | unit | RF-003 | Pasando | Cubierto en `tests/unit/test_logger_dispatch.c` (casos FILTERED). |

## Consideraciones futuras

- **Parser RF-011:** ampliar el validador a la gramática completa ISO C17 exigida por §4 RF-011/ADR-0004 (casos de longitud/conversión inválidos, combinaciones, cobertura sistemática).
- **CA-6 (no ACTIVE):** definir estrategia de prueba determinista (hook interno o escenario de destrucción controlada) sin exponer estado.
- **CA-9/CA-10:** verificables cuando existan sinks y configuración de nivel por sink (RF-005/RF-008).
- **Diagnóstico:** pruebas de truncamiento/FIFO quedan para RF-013 con sinks reales.
- **No efectos secundarios:** al existir timestamp/vsnprintf, agregar hooks para probar que `NO_SINKS`/`FILTERED` no los ejecutan.
- **CI local:** `ci-local.sh` (macOS 4/4) pasó; la matriz Linux/Docker no se ejecutó en esta corrida porque el daemon Docker no estaba activo.
