# RNF-015 — Pruebas de concurrencia

## Metadatos

- **Requisito:** RNF-015
- **Fuente:** `docs/specification.md` §13.2 (RNF-015)
- **Estado:** En progreso (cobertura parcial, multi-branch)
- **Rama:** múltiples (una rama/PR por caso o grupo pequeño)
- **Diseño:** `docs/design/core-logger.md`, `docs/design/platform.md`, `docs/design/sinks.md`
- **ADR:** `docs/adr/0002-logger-synchronization-model.md`, `docs/adr/0006-filesink-path-reservation.md`

## Historia de usuario

Como mantenedor de LogCore,
quiero pruebas de concurrencia que cubran los escenarios definidos para el MVP,
para verificar que la sincronización, el ciclo de vida y la distribución de registros se comportan de forma segura bajo contención.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [ ] Cubrir los escenarios de concurrencia definidos en `docs/specification.md` §13.2 (RNF-015).
- [ ] Mantener trazabilidad por caso (test/CTest, labels, evidencia CI) en `docs/traceability.md`.
- [ ] No agregar pruebas de destrucción concurrente de Logger o Sink (prohibidas por contrato).

## Seguimiento por escenario

| Escenario (§13.2) | Estado | Evidencia / rama-PR |
|---|---|---|
| Múltiples hilos sobre un mismo Logger | Cubierto | PR #39 (`93ea97a`) |
| Cambios concurrentes de niveles | Cubierto | PR #40 (`684d113`) |
| Incorporación concurrente de Sinks | Cubierto | PR #42 (`aa34bcd`) |
| Loggers independientes | Cubierto (pendiente de PR) | rama `test/rnf-015-independent-loggers` (test local en verde; PR pendiente) |
| Sincronización global de ConsoleSink | Cubierto (pendiente de PR) | rama `test/rnf-015-console-sink-sync` (test local en verde; PR pendiente) |
| Reservas concurrentes de rutas FileSink | Cubierto | PR #41 (`203f931`) |
| Ausencia de intercalación entre registros de instancias de ConsoleSink que usen la sincronización interna de LogCore | Cubierto (pendiente de PR) | rama `test/rnf-015-console-sink-sync` (test local en verde; PR pendiente) |
| Protocolos de adquisición/espera/liberación del mutex y transiciones de ciclo de vida/admission gate | Cubierto (pendiente de PR) | rama `test/rnf-015-destroy-window` (test local en verde; PR pendiente; la espera interrumpible del mutex sigue pendiente, requiere inyección de mutex instrumentado) |

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Logging concurrente sobre el mismo logger (4 hilos x 200 mensajes) | concurrency/unit | RNF-015 | Pasando | `tests/unit/test_concurrency.c` (CTest: `concurrency_logger_log`, labels `unit;concurrency;RNF-015`). |
| `set_level`/`get_level` concurrentes durante logging | concurrency/unit | RNF-015 | Pasando | Mismo binario CTest; resultados `OK/FILTERED` coherentes. |
| Reserva concurrente de misma ruta FileSink | concurrency/unit | RNF-015 | Pasando | Mismo binario CTest; 1 OK, resto `NOT_APPLICABLE`, reserva liberada. |
| `add_sink` concurrente de sinks distintos sobre el mismo logger | concurrency/unit | RNF-015 | Pasando | Mismo binario CTest; ownership transferido, count correcto, dispatch a todos (PR #42). |
| Loggers independientes en paralelo (2 loggers, 2 hilos por logger, 200 mensajes por hilo) | concurrency/unit | RNF-015 | Pasando (local) | Mismo binario CTest; aislamiento verificado por contadores por logger. |
| Sincronización global de ConsoleSink (2 loggers x 2 hilos x 200 mensajes, salida capturada) | concurrency/unit | RNF-015 | Pasando (local) | Mismo binario CTest; salida validada: 800 records, una etiqueta `[INFO]` por línea, sin intercalación. |
| Ciclo de vida/destroy y operaciones con `Logger` NULL (2 casos) | concurrency/unit | RNF-015 | Pasando (local) | Mismo binario CTest; `is_active`, puntero NULL tras destroy, operaciones con NULL devuelven `INVALID_ARGUMENT`. |
| Operaciones mixtas concurrentes sobre el mismo logger (log + cambios de nivel, 2 hilos x 200 mensajes) | concurrency/unit | RNF-015 | Pasando (local) | Mismo binario CTest; conteos coherentes (400 registros, sink recibe los OK). |
| Ventana DESTROYING durante destroy bloqueado por callback de sink | concurrency/unit | RNF-015 | Pasando (local) | Mismo binario CTest; set_level/get_level/add_sink NOT_APPLICABLE, log LOG_RESULT_INVALID_STATE. |

## Consideraciones

- Esta US es un documento de seguimiento para un RNF cubierto en múltiples branches/PRs; no sustituye la especificación ni la matriz de trazabilidad.
- La evidencia definitiva por caso queda en `docs/traceability.md` y en la CI del PR correspondiente.
- La exclusión de destrucción concurrente de Logger/Sink se mantiene según contrato (§13.2).
