# RF-005 — Distribución / incorporación de sinks

## Metadatos

- **Requisito:** RF-005
- **Fuente:** `docs/specification.md` §4 (RF-005), §5.3.2 (`get_sink/get_sink_count`), §5.3.3, §5.3.4 (distribución), §10.3
- **Estado:** Implementada (CI verde, pendiente de merge a develop)
- **Rama:** `rf/RF-005-distribucion`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/sinks.md`
- **ADR:** `docs/adr/0001-sink-ownership.md`, `docs/adr/0002-logger-synchronization-model.md`
- **Tests:** `tests/unit/test_logger_sinks.c` (CTest: `logger_sinks`, labels `unit;RF-005`)

## Historia de usuario

Como desarrollador de una aplicación en C que usa LogCore,
quiero incorporar sinks a un logger y consultarlos en orden,
para que los registros se distribuyan de forma secuencial y con ownership claramente transferido.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** `logcore_logger_add_sink()` valida `logger/sink` y `*sink!=NULL`; en validación fallida no modifica estado ni `*sink`.
- [x] **CA-2:** en éxito transfiere ownership al logger, agrega al final (orden de inserción), pone `*sink=NULL` y la operación es atómica respecto de concurrencia del logger.
- [x] **CA-3:** si `*sink` ya tuvo ownership transferido/no es incorporable, devuelve `LOG_STATUS_NOT_APPLICABLE` sin modificar estado ni `*sink`.
- [x] **CA-4:** ante OOM al reservar incorporación, devuelve `LOG_STATUS_OUT_OF_MEMORY` y no modifica logger ni ownership del sink.
- [~] **CA-5 (parcial):** `add_sink` respeta §10.3: `DESTROYING/DESTROYED => NOT_APPLICABLE`, `FAULTED` o fallo de platform en admisión/mutex => `PLATFORM_FAILURE` sin transferir ownership; si falla unlock tras incorporar, devuelve `PLATFORM_FAILURE` pero ownership queda transferido y `*sink==NULL`.
- [x] **CA-6:** `get_sink_count`/`get_sink` validan args, sincronizan acceso, y `get_sink` usa índice base 0 en orden de incorporación; fuera de rango => `INVALID_ARGUMENT` sin modificar salida.
- [x] **CA-7:** `get_sink` devuelve referencia no propietaria; no transfiere ownership.
- [x] **CA-8 (base):** destrucción del logger destruye sinks en orden LIFO (ya contemplado por RF-001; se mantiene compatible con contenedor real).

## Análisis detallado de cambios incluidos

- **API pública (`logger.h`):** declarar `logcore_logger_add_sink()` y `logcore_logger_get_sink()`.
- **Internal (`logcore_internal.h`):** agregar contenedor ordenado de sinks (`Sink **`, count/capacity) al logger.
- **Core (`logcore_core.c`):** implementar add/get/get_count real con mutex/admisión; crecimiento de capacidad con realloc seguro (OOM preserva estado); marcar sink como ownership transferido solo al completar incorporación.
- **Sink (`logcore_sink_internal.h/.c`):** exponer helper interno para marcar/consultar ownership transferido y validar estado ACTIVE para incorporación.
- **Destroy (`logcore_core.c`):** liberar/destruir sinks reales en LIFO cuando estén incorporados (mínimo para no filtrar en tests); mantener semántica de retry pendiente para RF-015 cuando haya errores.
- **Testing:** `tests/unit/test_logger_sinks.c` con add/get/count/orden/ownership/OOM/validaciones.

## Fuera de alcance / pendiente

- Distribución real de `log()` a sinks (write/flush, filtro por nivel de sink, `SINK_FAILURE`, diagnóstico) — requiere completar pipeline RF-003/RF-013/RF-014.
- `destroy(user_data)` de CustomSink al destruir logger incorporado y regla “a lo sumo una vez” en reintentos (RF-008 CA-7/CA-9, RF-015).
- Comportamiento ante sink no-ACTIVE detectado durante distribución (RF-003 CA-6 / §5.3.4).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| add_sink transfiere ownership y deja `*sink==NULL` | unit | RF-005 | Pasando | CA-2. |
| add_sink agrega al final y preserva orden | unit | RF-005 | Pasando | get_sink/count + identidad de punteros. |
| add_sink rechaza args NULL / `*sink==NULL` | unit | RF-005 | Pasando | CA-1. |
| add_sink rechaza sink ya transferido | unit | RF-005 | Pasando | `NOT_APPLICABLE`, no modifica puntero. |
| get_sink rechaza índice fuera de rango/args inválidos | unit | RF-005 | Pasando | No modifica out_sink en validación. |
| OOM en add_sink no transfiere ni modifica logger | unit | RF-005 | Pasando | hook allocator §10.4. |
| destroy logger libera sinks incorporados | unit | RF-005/RF-001 | Pasando | Sin leaks (balance alloc/free). LIFO/errores de destroy se completan con RF-015. |
