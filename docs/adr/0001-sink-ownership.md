# ADR-0001: Ownership de Sinks transferido al Logger

- **Estado:** Accepted
- **Fecha:** 2026-12-02
- **Requisitos afectados:** RF-005, RF-008, RF-015

> Este ADR no introduce una decisión nueva: registra como decisión de arquitectura una regla ya normada en `docs/specification.md` §6.2, §6.3, §6.4 y §5.3.3. El rationale se deriva de esas secciones y de las restricciones del MVP; no proviene de una evaluación externa.

## Contexto

LogCore administra el ciclo de vida de los Sinks incorporados a un `Logger`. El MVP no incluye eliminación individual de Sinks (RF-005) y exige que el Logger gestione los Sinks que posee, incluyendo su destrucción en orden LIFO (§6.1, §5.3.1).

En C17, sin recolección de basura ni ownership compartido automático, es necesario definir con precisión:

- Quién es responsable de destruir cada `Sink`.
- En qué momento se transfiere esa responsabilidad.
- Qué ocurre si la incorporación falla.
- Qué ocurre con el `user_data` de un `CustomSink`.

Las fuerzas relevantes son: evitar referencias colgantes, evitar doble liberación, mantener un modelo de ownership simple y determinista, y no introducir dependencias externas en runtime (RNF-013).

## Decisión

1. Un `Sink` recién creado pertenece al consumidor (`CONSUMER_OWNED`).
2. La incorporación exitosa mediante `logcore_logger_add_sink()` transfiere el ownership del `Sink` al `Logger` (`LOGGER_OWNED`) (§6.2).
3. Si la incorporación falla, el consumidor conserva el ownership y la responsabilidad de destruir el `Sink`; no existe transferencia parcial (§6.2).
4. La transferencia es atómica respecto del resultado de la operación (§6.2).
5. Un `Sink` no puede pertenecer a más de un `Logger`; un `Sink` duplicado se rechaza (§6.2).
6. Una vez transferido el ownership, el consumidor no puede destruir ni modificar el `Sink`; su nivel queda inmutable (§6.2, §5.4).
7. No existe transición inversa de ownership en el MVP (`LOGGER_OWNED → CONSUMER_OWNED`) (§6.4, RF-005).
8. La destrucción del `Logger` destruye sus Sinks en orden LIFO, inverso al de incorporación (§5.3.1).
9. Para `CustomSink`, si se proporciona el callback `destroy`, la incorporación exitosa transfiere también el ownership de `user_data` a LogCore; si no se proporciona, el consumidor conserva su ownership durante toda la vida del Sink (§6.3, §5.5).

## Alternativas consideradas

- **El Logger referencia Sinks sin poseerlos; el consumidor los destruye.** Descartada: no permite que el Logger administre el ciclo de vida de sus Sinks ni garantice su destrucción según §6.1 y §5.3.1, y expone el riesgo de referencias colgantes durante la distribución.
- **Ownership compartido o por conteo de referencias.** Descartada: incompatible con §6.2, que prohíbe que un Sink pertenezca a más de un Logger y establece una transferencia única; además agrega complejidad y estado compartido innecesarios para el MVP.
- **Permitir que un Sink se incorpore a varios Loggers.** Descartada explícitamente por §6.2 (Sink duplicado rechazado).
- **Permitir eliminación individual o devolución del ownership.** Descartada por RF-005 (sin eliminación individual en el MVP) y por §6.4 (sin transición inversa).

Estas alternativas se enumeran por sus incompatibilidades con la especificación; no se registra una evaluación empírica que no haya ocurrido.

## Consecuencias

- **Positivas:**
  - Ciclo de vida determinista y sin ownership compartido.
  - Una única transición de ownership, fácil de modelar y verificar.
  - El Logger puede destruir sus Sinks de forma ordenada (LIFO) y reintentar destrucciones incompletas (§5.3.1).
  - Se evita el uso de un Sink después de transferido, porque el consumidor pierde la capacidad de destruirlo o modificarlo.
- **Negativas / costos:**
  - El consumidor no puede reconfigurar el nivel del Sink después de incorporarlo (§5.4).
  - No hay eliminación individual de Sinks en el MVP (RF-005).
  - La destrucción puede quedar incompleta por `LOG_STATUS_INTERNAL_ERROR` y requerir reintentos (§5.3.1).
  - El Logger debe conservar estado adicional para reintentos y para `had_file_close_failure` (§5.3.1).
- **Seguimiento:**
  - Implementar la transición `CONSUMER_OWNED → LOGGER_OWNED` y la atomicidad de la incorporación.
  - Probar incorporación fallida sin transferencia, rechazo de duplicados y destrucción LIFO.
  - Probar la ejecución única del callback `destroy` de `CustomSink` ante reintentos (§5.5).
  - Enlazar este ADR en la columna `ADR` de `docs/traceability.md` para `RF-005`, `RF-008` y `RF-015`.
