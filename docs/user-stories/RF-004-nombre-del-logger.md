# RF-004 — Nombre del logger

## Metadatos

- **Requisito:** RF-004
- **Fuente:** `docs/specification.md` §4 (RF-004), §5.3.2, §6.1, §10.3
- **Estado:** Implementada (pendiente de validación CI)
- **Rama:** `rf/RF-004-nombre-del-logger`
- **Diseño:** `docs/design/core-logger.md`
- **ADR:** `docs/adr/0002-logger-synchronization-model.md`
- **Tests:** `tests/unit/test_logger_name.c` (CTest: `logger_name`, labels `unit;concurrency;RF-004`)

## Historia de usuario

Como desarrollador de una aplicación en C que usa LogCore,
quiero asignar, consultar y copiar el nombre opcional de un `Logger`,
para identificar el origen de los registros sin acoplarme a la representación interna ni compartir punteros inseguros.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** `logcore_logger_set_name(logger, NULL)` elimina el nombre asociado.
- [x] **CA-2:** `name` vacío (`""`) devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- [x] **CA-3:** `logcore_logger_set_name()` copia internamente el nombre; no conserva el puntero recibido.
- [x] **CA-4:** si falla la asignación al copiar, devuelve `LOG_STATUS_OUT_OF_MEMORY` y conserva el nombre anterior; eliminar con `NULL` no requiere asignación.
- [x] **CA-5:** `logcore_logger_get_name()` devuelve referencia constante al nombre interno o `NULL` si no hay nombre; `logger/out_name` obligatorios.
- [x] **CA-6:** `logcore_logger_copy_name()` copia incluyendo NUL, informa `out_required_size`, devuelve `LOG_STATUS_BUFFER_TOO_SMALL` sin modificar buffer si es insuficiente; sin nombre devuelve `OK`, `out_required_size=0` y no modifica buffer.
- [x] **CA-7:** parámetros de salida no se modifican ante validación fallida o falta de acceso a estructuras protegidas (regla general §5.3.2).
- [x] **CA-8:** operaciones de nombre se sincronizan internamente con operaciones concurrentes del logger (§5.3.2/§10.3).
- [x] **CA-9:** no hay límite artificial de longitud (solo recursos/representación) y no se valida UTF-8.

## Análisis detallado de cambios incluidos

- **API pública (`include/logcore/logger.h`):** declarar `logcore_logger_set_name()` y `logcore_logger_copy_name()`; `get_name()` ya existe como soporte mínimo.
- **Core (`src/core/logcore_core.c`):** implementar `set_name` (validación, copia con allocator interno, swap atómico bajo lock, liberar nombre anterior), completar `get_name` según contrato, implementar `copy_name` con lectura/copia sincronizada y validación de buffer/tamaño.
- **Internal/Platform:** reutilizar allocator interno (`logcore_internal_alloc/free`) y mutex/admisión existentes; sin nuevas primitivas de plataforma.
- **Testing:** `tests/unit/test_logger_name.c` cubriendo set/get/copy, NULL/vacío, copia independiente, OOM conservando nombre anterior, buffer insuficiente, y caso concurrente básico.
- **Fuera de alcance:** escape de caracteres de control/barras invertidas al construir el registro (se aplica en formateo RF-009/RF-010, no en el almacenamiento del nombre).
- **Dependencias:** RF-001 (creación/destrucción), ADR-0002 (sincronización), §10.4 (inyectar OOM si se prueba).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| `set_name` establece nombre y `get_name` lo expone | unit | RF-004 | Pasando | Verifica copia usable. |
| `set_name(NULL)` elimina el nombre | unit | RF-004 | Pasando | `get_name` devuelve NULL. |
| `set_name("")` rechaza cadena vacía | unit | RF-004 | Pasando | `INVALID_ARGUMENT`, nombre anterior intacto. |
| nombre se copia (modificar buffer original no afecta) | unit | RF-004 | Pasando | Independencia de puntero. |
| `get_name` rechaza args NULL y no modifica salida | unit | RF-004 | Pasando | Regla general §5.3.2. |
| `copy_name` copia con NUL y required_size | unit | RF-004 | Pasando | Caso feliz. |
| `copy_name` sin nombre devuelve OK/size 0 | unit | RF-004 | Pasando | No modifica buffer. |
| `copy_name` buffer insuficiente devuelve `BUFFER_TOO_SMALL` | unit | RF-004 | Pasando | Informa tamaño, no modifica buffer. |
| `copy_name` valida args (`logger/out_required_size`, buffer NULL con size>0) | unit | RF-004 | Pasando | Consulta `buffer==NULL,size==0` reporta tamaño y `BUFFER_TOO_SMALL`. |
| OOM en `set_name` conserva nombre anterior | unit | RF-004 | Pasando | Inyección allocator §10.4. |
| set/get/copy concurrentes son seguros | concurrency | RF-004 | Pasando | Sin data races (TSan esperado en CI); `get_name` no se desreferencia durante mutación concurrente. |

## Consideraciones futuras

- **Escape en registro:** el escape de nombre para salida se verifica con RF-009/RF-010.
- **OOM determinista:** requiere hooks allocator ya existentes (§10.4); configurar antes de crear instancias.
- **Validez de referencia de `get_name`:** documentada por contrato; stress/concurrencia adicional puede ampliarse con RF-015.
