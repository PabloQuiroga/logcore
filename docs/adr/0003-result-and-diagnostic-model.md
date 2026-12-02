# ADR-0003: Modelo de resultados y diagnóstico de logging

- **Estado:** Accepted
- **Fecha:** 2026-12-02
- **Requisitos afectados:** RF-011, RF-012, RF-013, RF-014

> Este ADR no introduce una decisión nueva: registra como decisión de arquitectura el modelo de resultados ya normado en `docs/specification.md` §5.2, §7 y §8. El rationale se deriva de esas secciones; no proviene de una evaluación externa.

## Contexto

Las operaciones de logging de LogCore pueden fallar en niveles distintos: validación de la llamada de API, preparación del mensaje, filtrado, escritura/flush de Sinks y fallos de infraestructura de plataforma o sincronización. Un único código de retorno no basta para expresar simultáneamente si la API se ejecutó correctamente y qué ocurrió con el procesamiento del mensaje.

Además, una operación puede producir fallos en varios Sinks. El consumidor necesita un mecanismo opcional para inspeccionar esos errores sin que LogCore reserve memoria por su cuenta ni imponga un buffer interno de tamaño fijo no controlado.

Las fuerzas relevantes son: contratos claros en C17, ausencia de excepciones, control de memoria por el consumidor, diagnóstico útil sin ocultar fallos de infraestructura y coherencia con el procesamiento secuencial de Sinks.

## Decisión

1. La API separa el estado de ejecución de la operación (`LogStatus`) del resultado del procesamiento del mensaje (`LogResult`) (§7).
2. `LOG_STATUS_OK` indica que la operación de la API se ejecutó conforme a su contrato; no garantiza que el mensaje haya sido escrito (§7.3).
3. `out_result` es obligatorio en `logcore_logger_log()`, se inicializa en `LOG_RESULT_NOT_EXECUTED` y se actualiza según las condiciones de §7.2 y §8.
4. Los errores de procesamiento que no impiden ejecutar la operación de la API pueden devolver `LOG_STATUS_OK` e informar el resultado mediante `LogResult` (p. ej. filtrado, formato inválido, mensaje demasiado grande, fallo ordinario de Sink) (§7.3).
5. Los fallos de infraestructura de plataforma o sincronización se informan mediante `LOG_STATUS_PLATFORM_FAILURE`; cuando corresponda, `out_result` refleja `LOG_RESULT_PLATFORM_FAILURE` (§7.3).
6. La precedencia de resultados es la definida por la spec: los errores de infraestructura que impiden continuar de forma segura interrumpen la distribución; `LOG_RESULT_PLATFORM_FAILURE` tiene prioridad sobre fallos ordinarios de Sinks; un fallo de liberación del mutex establece `LOG_RESULT_PLATFORM_FAILURE` con prioridad sobre el resultado anterior, conservando diagnósticos ya registrados (§7.2, §8).
7. `LogDiagnostic` es opcional. El consumidor proporciona el buffer `sink_errors`; LogCore no reserva ni libera memoria para él (§5.2.3).
8. LogCore valida la coherencia de `LogDiagnostic` antes de validar los demás argumentos; si es coherente, inicializa `sink_errors_count`, `sink_errors_total` y `sink_errors_truncated` en `0`, `0` y `false` (§5.2.3, §8).
9. Los errores de Sink se registran en orden FIFO, con como máximo un error por Sink por operación. Si falla `write`, no se intenta `flush` (§5.2.3).
10. Si el buffer de diagnóstico se agota, LogCore continúa procesando Sinks, incrementa `sink_errors_total`, marca `sink_errors_truncated = true` y no modifica por sí mismo el resultado del procesamiento (§5.2.4).
11. `LogSinkError.callback_status` conserva el estado devuelto por callbacks de `CustomSink`; LogCore no lo reinterpreta como error de plataforma propio (§5.5).

## Alternativas consideradas

- **Un único código de retorno para API y procesamiento.** Descartada: no puede expresar casos como `LOG_STATUS_OK` con `LOG_RESULT_FILTERED`, `LOG_RESULT_NO_SINKS` o `LOG_RESULT_SINK_FAILURE`, que la spec exige distinguir (§7.3).
- **Reservar memoria interna para diagnóstico.** Descartada: contradice el contrato de §5.2.3, donde el consumidor administra el buffer y LogCore no reserva ni libera memoria para él.
- **Abortar el logging al primer fallo de Sink.** Descartada: la spec exige que los fallos ordinarios de escritura/flush no impidan procesar los siguientes Sinks aplicables (§RF-005, §8).
- **Reinterpretar el `LogStatus` devuelto por un callback de `CustomSink` como error de plataforma de LogCore.** Descartada: la spec exige conservarlo en `callback_status` y tratarlo como fallo del Sink (§5.5).

Estas alternativas se enumeran por incompatibilidad con la especificación; no se registra una evaluación empírica que no haya ocurrido.

## Consecuencias

- **Positivas:**
  - Separa claramente “la llamada se pudo ejecutar” de “el mensaje se procesó como se esperaba”.
  - Permite diagnóstico por Sink sin asignaciones internas.
  - El truncamiento de diagnóstico no oculta que hubo más errores (`sink_errors_total`, `sink_errors_truncated`).
  - La precedencia de fallos de infraestructura evita continuar en estados inseguros.
- **Negativas / costos:**
  - La API de logging es más compleja: el consumidor debe interpretar `LogStatus`, `LogResult` y opcionalmente `LogDiagnostic`.
  - El consumidor debe gestionar la vida útil y capacidad del buffer de diagnóstico.
  - Los contratos de inicialización y precedencia requieren pruebas exhaustivas.
- **Seguimiento:**
  - Implementar la inicialización de `out_result` y `LogDiagnostic` exactamente según §5.2 y §8.
  - Probar precedencia de `LOG_RESULT_PLATFORM_FAILURE`, truncamiento FIFO y conservación de `callback_status`.
  - Enlazar este ADR en la columna `ADR` de `docs/traceability.md` para `RF-011`, `RF-012`, `RF-013` y `RF-014`.
