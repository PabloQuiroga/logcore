# RF-008 — CustomSink

## Metadatos

- **Requisito:** RF-008
- **Fuente:** `docs/specification.md` §4 (RF-008), §5.4, §5.5, §5.5.1, §6.2, §10.3
- **Estado:** Implementada (CI verde, pendiente de merge a develop)
- **Rama:** `rf/RF-008-customsink`
- **Diseño:** `docs/design/`
- **ADR:** —
- **Tests:** `tests/unit/test_custom_sink.c` (CTest: `custom_sink`, labels `unit;RF-008`)

## Historia de usuario

Como desarrollador de una aplicación en C que usa LogCore,
quiero crear un sink personalizado con callbacks de escritura/flush/destrucción,
para integrar LogCore con destinos de logging propios manteniendo ownership y errores bien definidos.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** `logcore_custom_sink_create()` exige `write` y `out_sink`; establece `*out_sink = NULL` antes de validar.
- [x] **CA-2:** creación rechaza `write==NULL` u `out_sink==NULL` con `LOG_STATUS_INVALID_ARGUMENT` y deja `*out_sink` en `NULL`.
- [x] **CA-3:** `flush`, `destroy` y `user_data` son opcionales; `user_data` puede ser `NULL`.
- [x] **CA-4:** creación exitosa devuelve `LOG_STATUS_OK`, publica un `Sink` completamente inicializado (`ACTIVE`, tipo `CUSTOM`, id único, nivel por defecto `TRACE`) y no transfiere ownership de `user_data`.
- [x] **CA-5:** ante fallo de creación (OOM/plataforma/error interno), devuelve el estado correspondiente, deja `*out_sink` en `NULL`, conserva ownership de `user_data` en el consumidor y no ejecuta `destroy`.
- [ ] **CA-6 (parcial):** `logcore_custom_sink_destroy()` valida puntero externo/tipo/ownership; si `*sink==NULL` devuelve `OK`; si tipo no coincide devuelve `INVALID_ARGUMENT` sin modificar puntero; si ownership fue transferido devuelve `NOT_APPLICABLE` sin modificar puntero.
- [ ] **CA-7 (parcial):** destrucción completada libera el objeto y pone `*sink` en `NULL` (`OK` o `PLATFORM_FAILURE` según el caso); `destroy` de `user_data` se ejecuta solo si fue proporcionado y el ownership de `user_data` fue transferido al logger (no en destrucción previa a incorporación).
- [x] **CA-8 (base):** consultas base de sink (`get_type/get_id/is_active/get_level`) y `set_level` cumplen el contrato mínimo necesario para CustomSink (nivel por defecto TRACE, `set_level` solo con ownership y estado ACTIVE).
- [ ] **CA-9 (bloqueada):** `destroy` de `user_data` se ejecuta como máximo una vez cuando corresponde; reintentos ante `INTERNAL_ERROR` no reejecutan `destroy` ya completado.

## Análisis detallado de cambios incluidos

- **API pública:** declarar tipos/callbacks y `logcore_custom_sink_create()` en `include/logcore/custom_sink.h`; declarar API base de sink y destructores de tipo en `include/logcore/sink.h`/headers de sinks según la spec.
- **Core/Sink:** implementar estructura interna de `Sink` (tipo, id, estado, nivel, ownership transferido, callbacks/user_data, flags destroy) y creación/destrucción de CustomSink.
- **Internal/Platform:** reutilizar allocator/atomics/mutex interno; id único por proceso con contador atómico.
- **Testing:** `tests/unit/test_custom_sink.c` con casos de creación/validación/ownership/destroy básico y consultas de nivel/tipo/id/active.
- **Fuera de alcance:** incorporación real a logger y distribución (RF-005/RF-003 pipeline completo), ejecución de write/flush durante logging (RF-003/RF-005), ConsoleSink/FileSink.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| create exitosa inicializa sink CUSTOM activo con nivel TRACE e id | unit | RF-008 | Pasando | Verifica estado público. |
| create rechaza `out_sink==NULL` / `write==NULL` | unit | RF-008 | Pasando | `INVALID_ARGUMENT`, `out_sink` queda NULL. |
| create acepta `flush/destroy/user_data` NULL | unit | RF-008 | Pasando | Opcionales. |
| create OOM deja `out_sink` NULL y no llama destroy | unit | RF-008 | Pasando | Inyección allocator §10.4. |
| destroy(NULL) y `*sink==NULL` devuelven OK | unit | RF-008 | Pasando | Idempotencia de puntero externo. |
| destroy de tipo no coincidente no modifica puntero | unit | RF-008 | Parcial | Stub por tipo existe; falta caso cruzado con otro sink real (RF-006/RF-007). |
| destroy CustomSink libera y pone `*sink` NULL | unit | RF-008 | Pasando | No llama destroy(user_data) si ownership no transferido. |
| get_type/get_id/is_active/get_level validan args y devuelven valores | unit | RF-008 | Pasando | Contrato base §5.4. |
| set_level valida rango/estado/ownership | unit | RF-008 | Pasando | Solo con ownership y estado ACTIVE. |
| ids únicos por proceso | unit | RF-008 | Pasando | Contador atómico monotónico. |

## Consideraciones futuras

- **RF-005:** transferirá ownership y habilitará que `destroy(user_data)` se ejecute al destruir logger/sink incorporado.
- **RF-003/RF-005:** ejecución de `write/flush` y mapeo de fallos de callbacks a `LOG_RESULT_SINK_FAILURE`.
- **CA de destroy idempotente por inconsistencia interna:** requiere inyección de fallo interno; puede quedar bloqueado hasta contar con hook.
