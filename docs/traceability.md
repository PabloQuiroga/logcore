# Matriz de trazabilidad

Matriz de trazabilidad bidireccional requerida por `docs/specification.md` §12.1 y §12.4.

Estado: **poblado inicial de requisitos.** La columna `Diseño` enlaza los artefactos de diseño (`design/core-logger.md`, `design/sinks.md`, `design/platform.md`), la columna `ADR` enlaza las decisiones registradas, y las columnas y requisitos restantes se completarán a medida que avance el proyecto.

| Req ID | Descripción breve | Diseño | ADR | Componentes | Tests | Estado | Evidencia CI | Notas |
|---|---|---|---|---|---|---|---|---|
| RF-001 | Creación del logger | [core-logger.md](design/core-logger.md) | [ADR-0002](adr/0002-logger-synchronization-model.md) | `include/logcore/logger.h`, `include/logcore/export.h`, `src/core/logcore_core.c`, `src/platform/logcore_platform.h`, `src/platform/logcore_platform.c`, `src/internal/logcore_internal.h`, `src/internal/logcore_test_hooks.h/.c` | `tests/unit/test_logger_create.c` (CTest: `logger_create`, labels `unit;RF-001`) | Verificada | CI GitHub Actions en verde (PR a `develop`, validado por el usuario) | Verificado localmente y en CI. CA-6 cubierto con inyección interna (OOM y fallo de mutex init) y balance alloc/free; CA-8 cubierto en éxito y rutas de fallo inyectadas. CA-10 cubierto parcialmente: `INVALID_ARGUMENT`, `OUT_OF_MEMORY`, `PLATFORM_FAILURE`; `INTERNAL_ERROR` pendiente condicional (sin ruta real en `create`). `destroy`/getters son soporte mínimo. |
| RF-002 | Niveles de logging | [core-logger.md](design/core-logger.md) | [ADR-0002](adr/0002-logger-synchronization-model.md) | `include/logcore/logger.h`, `src/core/logcore_core.c`, `src/platform/logcore_platform.h/.c` | `tests/unit/test_logger_level.c` (CTest: `logger_level`, labels `unit;concurrency;RF-002`) | Verificada | CI GitHub Actions en verde (PR a `develop`, validado por el usuario) | Set/get de nivel con validación de rango y sincronización por mutex/admisión. CA-9/CA-10 condicionales a la ruta de logging (RF-003/RF-011). |
| RF-003 | Filtrado | [core-logger.md](design/core-logger.md) | [ADR-0002](adr/0002-logger-synchronization-model.md), [ADR-0003](adr/0003-result-and-diagnostic-model.md), [ADR-0004](adr/0004-format-validation-before-vsnprintf.md) | `include/logcore/logger.h`, `src/core/logcore_core.c` | `tests/unit/test_logger_log_filter.c` (CTest: `logger_log_filter`, label `unit;RF-003`) | En progreso | CI GitHub Actions en verde (PR a `develop`, validado por el usuario) | Pipeline temprano de logging: validación out_result/diagnóstico/args, admisión/estado, parser sintáctico mínimo, `NO_SINKS` y filtro por nivel de logger. CA-5/6/9/10/11 parciales o bloqueadas por sinks/rutas futuras. |
| RF-004 | Nombre del logger | [core-logger.md](design/core-logger.md) | [ADR-0002](adr/0002-logger-synchronization-model.md) | `include/logcore/logger.h`, `src/core/logcore_core.c`, `src/internal/logcore_internal.h` | `tests/unit/test_logger_name.c` (CTest: `logger_name`, labels `unit;concurrency;RF-004`) | Verificada | CI GitHub Actions en verde (PR a `develop`, validado por el usuario) | Set/get/copy con copia interna, `NULL` limpia, cadena vacía rechazada, OOM conserva nombre anterior; `copy_name` copia bajo lock y reporta tamaño/`BUFFER_TOO_SMALL` sin modificar salidas en error. Escape del nombre en registro queda para RF-009/RF-010. |
| RF-005 | Distribución | [core-logger.md](design/core-logger.md), [sinks.md](design/sinks.md), [platform.md](design/platform.md) | [ADR-0001](adr/0001-sink-ownership.md), [ADR-0002](adr/0002-logger-synchronization-model.md) | `include/logcore/logger.h`, `src/core/logcore_core.c`, `src/internal/logcore_internal.h`, `src/internal/logcore_sink_internal.h` | `tests/unit/test_logger_sinks.c` (CTest: `logger_sinks`, labels `unit;RF-005`) | Implementada (CI verde, pendiente de merge) | CI GitHub Actions en verde (PR a `develop`, validado por el usuario) | add_sink/get_sink/get_sink_count con transferencia atómica de ownership, orden de inserción y OOM sin efectos. Destroy de logger destruye sinks en LIFO (base). Pendiente: distribución real en log() (filtro por sink, write/flush, SINK_FAILURE/diagnóstico), casos de estado/fallo plataforma de add_sink y semántica completa de retries RF-015. |
| RF-006 | ConsoleSink | [sinks.md](design/sinks.md) | | | | Pendiente | | |
| RF-007 | FileSink | [sinks.md](design/sinks.md) | [ADR-0006](adr/0006-filesink-path-reservation.md) | | | Pendiente | | |
| RF-008 | CustomSink | [core-logger.md](design/core-logger.md), [sinks.md](design/sinks.md) | [ADR-0001](adr/0001-sink-ownership.md) | `include/logcore/sink.h`, `include/logcore/custom_sink.h`, `src/core/logcore_sink.c`, `src/internal/logcore_sink_internal.h` | `tests/unit/test_custom_sink.c` (CTest: `custom_sink`, labels `unit;RF-008`) | Implementada (CI verde, pendiente de merge) | CI GitHub Actions en verde (PR a `develop`, validado por el usuario) | Create/destroy base de CustomSink + getters/set_level mínimos; no ejecuta destroy(user_data) sin transferencia de ownership. Pendiente: integración RF-005 (transferencia ownership, destroy user_data a lo sumo una vez en reintentos) y ejecución write/flush en distribución. |
| RF-009 | Formato de salida | [core-logger.md](design/core-logger.md) | [ADR-0005](adr/0005-fixed-record-format-and-escaping.md) | | | Pendiente | | |
| RF-010 | Escape de contenido | [formatting.md](design/formatting.md) | [ADR-0005](adr/0005-fixed-record-format-and-escaping.md) | `src/internal/logcore_escape.h`, `src/internal/logcore_escape.c` | `tests/unit/test_escape.c` (CTest: `escape`, labels `unit;RF-010`) | Implementada (CI verde, pendiente de merge) | CI GitHub Actions en verde (PR a `develop`, validado por el usuario) | Utilidad interna de escape por longitud explícita (sin `strlen`), con `\xNN;` ante ambigüedad hex y `BUFFER_TOO_SMALL` sin escritura parcial. Integración en formateo de registro queda para RF-009. |
| RF-011 | Formato printf | [core-logger.md](design/core-logger.md) | [ADR-0003](adr/0003-result-and-diagnostic-model.md), [ADR-0004](adr/0004-format-validation-before-vsnprintf.md) | | | Pendiente | | |
| RF-012 | Tamaño de mensajes | [core-logger.md](design/core-logger.md) | [ADR-0003](adr/0003-result-and-diagnostic-model.md), [ADR-0004](adr/0004-format-validation-before-vsnprintf.md) | | | Pendiente | | |
| RF-013 | Errores de escritura | [core-logger.md](design/core-logger.md) | [ADR-0003](adr/0003-result-and-diagnostic-model.md) | | | Pendiente | | |
| RF-014 | Flush | [core-logger.md](design/core-logger.md) | [ADR-0003](adr/0003-result-and-diagnostic-model.md) | | | Pendiente | | |
| RF-015 | Destrucción | [core-logger.md](design/core-logger.md), [platform.md](design/platform.md) | [ADR-0001](adr/0001-sink-ownership.md), [ADR-0002](adr/0002-logger-synchronization-model.md) | | | Pendiente | | |
| RF-016 | Macros de conveniencia | [core-logger.md](design/core-logger.md) | | | | Pendiente | | |
| RNF-001 | Portabilidad | [core-logger.md](design/core-logger.md), [platform.md](design/platform.md) | | | | Pendiente | | |
| RNF-002 | Estándar | [core-logger.md](design/core-logger.md), [platform.md](design/platform.md) | | | | Pendiente | | |
| RNF-003 | Compatibilidad C++ | [core-logger.md](design/core-logger.md), [platform.md](design/platform.md) | | | | Pendiente | | |
| RNF-004 | Headers públicos | [core-logger.md](design/core-logger.md) | | | | Pendiente | | |
| RNF-005 | Headers privados | [core-logger.md](design/core-logger.md) | | | | Pendiente | | |
| RNF-006 | Símbolos | [core-logger.md](design/core-logger.md), [platform.md](design/platform.md) | | | | Pendiente | | |
| RNF-007 | CMake | | | | | Pendiente | | |
| RNF-008 | Testing independiente | | | | | Pendiente | | |
| RNF-009 | Calidad de código | [core-logger.md](design/core-logger.md) | | | | Pendiente | | |
| RNF-010 | Formato de código | | | | | Pendiente | | |
| RNF-011 | Testing | | | | | Pendiente | | |
| RNF-012 | Sanitizadores | | | | | Pendiente | | |
| RNF-013 | Dependencias | [core-logger.md](design/core-logger.md), [platform.md](design/platform.md) | | | | Pendiente | | |
| RNF-014 | Pruebas del parser | | [ADR-0004](adr/0004-format-validation-before-vsnprintf.md) | | | Pendiente | | |
| RNF-015 | Pruebas de concurrencia | [core-logger.md](design/core-logger.md), [platform.md](design/platform.md) | [ADR-0002](adr/0002-logger-synchronization-model.md), [ADR-0006](adr/0006-filesink-path-reservation.md) | | | Pendiente | | |
| RNF-016 | Stress testing | | | | | Pendiente | | |
| RNF-017 | Pruebas independientes | | | | | Pendiente | | |
| RNF-018 | Cobertura | | | | | Pendiente | | |
| RNF-019 | Benchmarks | | | | | Pendiente | | |
| RNF-020 | Compatibilidad ABI | [core-logger.md](design/core-logger.md), [platform.md](design/platform.md) | | | | Pendiente | | |
