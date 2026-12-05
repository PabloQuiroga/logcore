# RF-001 — Creación del logger

## Metadatos

- **Requisito:** RF-001
- **Fuente:** `docs/specification.md` §4 (RF-001), §5.1, §5.3.1, §6.1, §9.1, §10.3, §10.4
- **Estado:** Verificada (CA-10 parcial/condicional: `INTERNAL_ERROR` sin ruta real en `create`)
- **Rama:** `rf/RF-001-creacion-del-logger`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/platform.md`
- **ADR:** `docs/adr/0002-logger-synchronization-model.md`
- **Tests:** `tests/unit/test_logger_create.c`

## Historia de usuario

Como desarrollador de una aplicación en C que usa LogCore,
quiero crear instancias independientes de `Logger` con un estado inicial predecible,
para organizar el logging de mi aplicación sin inicialización global y sin compartir estado entre loggers.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** se pueden crear múltiples instancias independientes.
- [x] **CA-2:** un logger recién creado tiene nivel `LOG_LEVEL_INFO`.
- [x] **CA-3:** un logger recién creado no tiene nombre (`NULL`).
- [x] **CA-4:** un logger recién creado no tiene sinks asociados.
- [x] **CA-5:** la creación no requiere inicialización global.
- [x] **CA-6:** si la creación falla, se liberan los recursos parciales y no se publica una instancia parcialmente inicializada.
- [x] **CA-7:** `out_logger` es obligatorio; si es `NULL`, la operación devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- [x] **CA-8:** cuando `out_logger` no es `NULL`, `*out_logger` se establece en `NULL` antes de las demás validaciones.
- [x] **CA-9:** el logger se publica únicamente después de completar todas las inicializaciones; el lifecycle queda en `ACTIVE` y el admission gate habilitado.
- [~] **CA-10:** los errores de creación se informan como `LOG_STATUS_OUT_OF_MEMORY`, `LOG_STATUS_PLATFORM_FAILURE` o `LOG_STATUS_INTERNAL_ERROR` según el contrato de §5.3.1. (cubierto `OUT_OF_MEMORY` y `PLATFORM_FAILURE`; `INTERNAL_ERROR` reservado para inconsistencia interna no alcanzada por la implementación mínima actual).

## Análisis detallado de cambios incluidos

- **API pública:**
  - Declaraciones mínimas necesarias en `include/logcore/logger.h` (tipo opaco `Logger`, `LogStatus`, `LogLevel`, `logcore_logger_create`).
  - Consultas mínimas para verificar los criterios: `logcore_logger_get_level`, `logcore_logger_get_name`, `logcore_logger_get_sink_count`, `logcore_logger_is_active`.
  - `logcore_logger_destroy` mínimo, únicamente como soporte de limpieza de tests. No se declara completado RF-015.
- **Exportación de símbolos:** macros portables de visibilidad/exportación (RNF-006), necesarias para bibliotecas compartidas y especialmente para MSVC.
- **Platform:** abstracción mínima para estado de lifecycle, admission gate y mutex. Core no accede directamente a pthreads/Win32/APIs de Apple.
- **Core:** estructura opaca `Logger`, inicialización de estado, validación de argumentos, publicación atómica y liberación de recursos parciales.
- **Testing:** primer test RED en `tests/unit/test_logger_create.c` y registro en CMake/CTest.
- **Fuera de alcance:** logging, formato, filtrado, distribución, sinks, destrucción completa con reintentos y `FAULTED` avanzado. Las consultas y `destroy` incluidos son soporte mínimo de verificación, no cumplimiento completo de sus requisitos.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| `create` rechaza `out_logger == NULL` | unit | RF-001 | Green | Espera `LOG_STATUS_INVALID_ARGUMENT`. |
| `create` no expone puntero basura en éxito | unit | RF-001 | Green | Prefija `*out_logger` con valor centinela y verifica publicación válida/limpia en éxito; CA-8 cubierto en éxito y en rutas de fallo inyectadas (OOM/mutex init). |
| `create` inicializa nivel `INFO` | unit | RF-001 | Green | Verificado vía `logcore_logger_get_level`. |
| `create` inicializa nombre `NULL` | unit | RF-001 | Green | Verificado vía `logcore_logger_get_name`. |
| `create` inicializa cero sinks | unit | RF-001 | Green | Verificado vía `logcore_logger_get_sink_count`. |
| `create` deja el logger `ACTIVE` | unit | RF-001 | Green | Verificado vía `logcore_logger_is_active`. |
| `create` produce instancias independientes | unit | RF-001 | Green | Dos punteros distintos y ambos activos. |
| fallo OOM en creación no publica instancia parcial | unit | RF-001 | Green | Inyección de allocator; verifica `OUT_OF_MEMORY`, `out_logger == NULL` y sin frees. |
| fallo de `mutex_init` libera recursos y no publica instancia | unit | RF-001 | Green | Inyección de mutex/allocator; verifica `PLATFORM_FAILURE`, `out_logger == NULL` y balance alloc/free. |
| fallo de creación por inconsistencia interna (`INTERNAL_ERROR`) | unit | RF-001 | Pendiente condicional | No hay ruta interna actual que produzca esta condición en `create`; no se cubre con inconsistencia artificial. Se verificará si aparece una ruta real en la implementación. |

## Consideraciones futuras

- **Inyección de fallos:** extender la infraestructura interna de inyección (§10.4, allocator/mutex init) para otros escenarios/dependencias cuando se necesiten; mantenerla privada y no exportada.
- **Exportación:** consolidar una única estrategia de macros de exportación compatible con estática, compartida, Windows, Linux y macOS.
- **Lifecycle:** `ACTIVE`/admission gate son base para RF-005 y RF-015; la implementación mínima de este incremento deberá poder extenderse sin reescribirse.
- **Consultas y destroy:** las versiones mínimas deben respetar los contratos de §5.3.2 y §5.3.1 en lo que aplique, aunque sus requisitos no se consideren completados todavía.
- **Trazabilidad:** actualizar `docs/traceability.md` solo cuando exista evidencia real de tests verdes y CI.
