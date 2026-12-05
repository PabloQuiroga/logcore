# RF-002 — Niveles de logging

## Metadatos

- **Requisito:** RF-002
- **Fuente:** `docs/specification.md` §4 (RF-002), §5.1, §5.3.2, §10.3
- **Estado:** Verificada (CA-9/CA-10 condicionales a la ruta de logging RF-003/RF-011)
- **Rama:** `rf/RF-002-niveles-de-logging`
- **Diseño:** `docs/design/core-logger.md`
- **ADR:** `docs/adr/0002-logger-synchronization-model.md`
- **Tests:** `tests/unit/test_logger_level.c`

## Historia de usuario

Como desarrollador de una aplicación en C que usa LogCore,
quiero configurar y consultar el nivel de logging de cada `Logger`,
para controlar la severidad mínima que procesará sin compartir estado entre loggers.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** existen exactamente seis niveles (`TRACE`=0 … `FATAL`=5), con los valores definidos en §4.
- [x] **CA-2:** un `Logger` recién creado tiene nivel `LOG_LEVEL_INFO` (ya verificado en RF-001; se mantiene como regresión).
- [x] **CA-3:** `logcore_logger_set_level()` actualiza el nivel configurado para niveles dentro del rango `TRACE`..`FATAL`.
- [x] **CA-4:** un nivel fuera del rango devuelve `LOG_STATUS_INVALID_ARGUMENT` y conserva el nivel anterior.
- [x] **CA-5:** `logger == NULL` devuelve `LOG_STATUS_INVALID_ARGUMENT` en `set_level` y `get_level`.
- [x] **CA-6:** `logcore_logger_get_level()` devuelve el nivel configurado actual; `out_level == NULL` devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- [x] **CA-7:** ante una validación fallida, los parámetros de salida no se modifican (§5.3.2, regla general).
- [x] **CA-8:** la actualización del nivel se sincroniza con las operaciones concurrentes del `Logger` (§5.3.2, §10.3); lecturas y escrituras concurrentes son consistentes.
- [~] **CA-9:** el cambio de nivel afecta únicamente a las operaciones que observen la nueva configuración después de la actualización; no altera registros ya en procesamiento. (garantizado por el modelo de lock/admisión; verificación end-to-end queda para RF-003/logging).
- [~] **CA-10:** `FATAL` representa solo severidad y nunca finaliza ni aborta el proceso. (valor aceptado por set/get; la no-terminación se verifica con la ruta de logging en RF-003/RF-011).

## Análisis detallado de cambios incluidos

- **API pública (`include/logcore/logger.h`):** declarar `logcore_logger_set_level()` con la firma de §5.3.2. `logcore_logger_get_level()` ya existe como soporte mínimo de RF-001; este incremento completa su contrato.
- **Core (`src/core/logcore_core.c`):** validar `logger`/`level`, actualizar el nivel bajo la sincronización existente del `Logger`, y leerlo de forma sincronizada. Sin cambios en la estructura de `Logger` (ya almacena `level`).
- **Platform:** se reutiliza la abstracción de mutex/atómicos existente; no se agregan primitivas nuevas.
- **Testing:** nuevos casos unitarios en `tests/unit/test_logger_level.c` (rango válido, límites, inválidos, punteros nulos, salida no modificada) y al menos un caso de consistencia concurrente `set`/`get`.
- **Trazabilidad:** actualizar `docs/traceability.md` (componentes, tests, estado y evidencia CI) cuando exista implementación verificada.
- **Fuera de alcance:** la regla de aceptación `message_level >= configured_level`, el filtrado de Sinks y el procesamiento de logging (RF-003, RF-005); el comportamiento no abortivo de `FATAL` se verifica junto con la ruta de logging.
- **Dependencias:** RF-001 (creación e inicialización en `INFO`) y RF-003 (aplicación efectiva del nivel al procesar mensajes).
- **Diseño/decisiones:** la sincronización de `set`/`get` sigue el modelo de ADR-0002.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| `set_level` acepta los seis niveles válidos (límites `TRACE`/`FATAL` incluidos) | unit | RF-002 | Green | Verificado con `get_level` para los 6 valores. |
| `set_level` rechaza niveles fuera de rango (`-1`, `6`) | unit | RF-002 | Green | `INVALID_ARGUMENT` y conserva nivel previo (`INFO`). |
| `set_level`/`get_level` rechazan `logger == NULL` | unit | RF-002 | Green | `INVALID_ARGUMENT` en ambos. |
| `get_level` rechaza `out_level == NULL` | unit | RF-002 | Green | `INVALID_ARGUMENT`. |
| validación fallida no modifica `out_level` | unit | RF-002 | Green | Centinela preservada en `get_level` con `logger == NULL`. |
| nivel inicial `INFO` se mantiene tras RF-002 | unit | RF-002 | Green | Regresión de RF-001. |
| `set`/`get` concurrentes son consistentes | concurrency | RF-002 | Green | 2 writers + 2 readers, 200 ms; solo niveles válidos y estados OK (sanitizer en CI). |

## Consideraciones futuras

- **Filtrado:** la regla `message_level >= configured_level` y los resultados `LOG_RESULT_FILTERED` se implementan en RF-003; aquí solo se configura el nivel.
- **Sinks:** el nivel individual de cada `Sink` es parte de RF-003/RF-005, no de este incremento.
- **Concurrencia:** la sincronización de `set`/`get` debe ser compatible con el modelo de admisión y mutex de RF-001/ADR-0002, sin introducir bloqueos anidados.
- **Validación futura:** el comportamiento no abortivo de `FATAL` requiere la ruta de logging; se verificará junto con RF-003/RF-011.
