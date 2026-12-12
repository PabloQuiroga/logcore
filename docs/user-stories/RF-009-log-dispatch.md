# RF-009/RF-003/RF-013 — Integración de formato y distribución en log()

## Metadatos

- **Requisito:** RF-009, RF-003, RF-013 (integración parcial; también soporta RF-005/RF-014 en runtime)
- **Fuente:** `docs/specification.md` §5.3.4, §8, §4 (RF-009, RF-011, RF-012, RF-013, RF-014)
- **Estado:** Implementada (CI verde, pendiente de merge a develop)
- **Rama:** `rf/RF-009-log-dispatch`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/sinks.md`, `docs/design/platform.md`
- **ADR:** ADR-0003, ADR-0005
- **Tests:** `tests/unit/test_logger_dispatch.c` (CTest: `logger_dispatch`, labels `unit;RF-003;RF-009;RF-013`)

## Historia de usuario

Como consumidor de LogCore,
quiero que `logcore_logger_log()` formatee y distribuya registros a sinks aplicables,
para que el pipeline definido en la especificación se ejecute con diagnóstico consistente.

## Criterios de aceptación

- [x] **CA-1:** cuando hay sinks y el mensaje pasa filtros, se formatea con `vsnprintf()` y se construye el registro RF-009 (timestamp UTC obtenido una sola vez).
- [x] **CA-2:** se seleccionan sinks aplicables por nivel de sink; si ninguno aplica, `LOG_RESULT_FILTERED` sin timestamp/vsnprintf/callbacks.
- [x] **CA-3:** distribución FIFO: `write`; si write OK y hay `flush`, invocar `flush`; si write falla no invocar flush.
- [x] **CA-4:** fallos de write/flush de sink se registran en diagnóstico (cuando hay) y producen `LOG_RESULT_SINK_FAILURE`/`LOG_STATUS_OK`; continúan con siguientes sinks.
- [x] **CA-5:** error de plataforma al obtener timestamp produce `LOG_STATUS_PLATFORM_FAILURE`/`LOG_RESULT_PLATFORM_FAILURE` sin distribuir.
- [x] **CA-6:** `vsnprintf` negativo produce `LOG_STATUS_INTERNAL_ERROR`/`LOG_RESULT_INTERNAL_ERROR`; overflow/tamaño no representable produce `MESSAGE_TOO_LARGE`.
- [x] **CA-7:** OOM al preparar buffer produce `OUT_OF_MEMORY` sin distribución.

## Fuera de alcance / pendiente

- Validación sintáctica completa RF-011 (parser actual es mínimo) y casos de tamaño máximo real/overflow fino.
- Inconsistencia interna de sink no-ACTIVE durante distribución (requiere hook/camino forzado).
- Fallos de plataforma internos de sinks integrados (Console/File) y prioridades completas con mutex unlock failure en todos los caminos.
- Destroy/logger faulted transitions completas RF-015.

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Dispatch a custom sink con formato y nivel | unit | RF-009/RF-003/RF-005 | Pasando | |
| Sin sink aplicable por nivel de sink => FILTERED | unit | RF-003 | Pasando | |
| Write falla => SINK_FAILURE y continúa | unit | RF-013 | Pasando | |
| Flush falla => SINK_FAILURE y no bloquea siguiente | unit | RF-014/RF-013 | Pasando | |
| Timestamp failure => PLATFORM_FAILURE | unit | RF-003/RF-009 | Pasando | hook plataforma |
| vsnprintf format inválido runtime? (no) / size overflow | unit | RF-012 | Pendiente | caso básico |
