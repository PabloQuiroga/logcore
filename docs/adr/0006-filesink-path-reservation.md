# ADR-0006: Reserva global de rutas normalizadas para FileSink

- **Estado:** Accepted
- **Fecha:** 2026-12-02
- **Requisitos afectados:** RF-007, RNF-015

> Este ADR no introduce una decisión nueva: registra como decisión de arquitectura el modelo de reserva de rutas ya normado en `docs/specification.md` RF-007, §5.7.1, §9.2 y §10.3. El rationale se deriva de esas secciones; no proviene de una evaluación externa.

## Contexto

`FileSink` escribe registros en archivos del sistema de archivos. En un proceso con múltiples loggers y Sinks, dos `FileSink` que escriben sobre la misma ruta pueden producir intercalación, truncamiento inesperado o conflictos de ownership del recurso. El MVP no garantiza sincronización entre procesos, no resuelve enlaces simbólicos/duros y no modifica permisos.

La especificación necesita una regla determinista para decidir cuándo dos rutas se consideran en conflicto dentro del runtime de LogCore, y un orden de operaciones seguro para el modo `append = false`, donde abrir el archivo puede truncarlo.

Las fuerzas relevantes son: evitar truncamiento antes de confirmar la reserva, evitar coexistencia ambigua dentro del proceso, mantener la regla portable y simple, y no introducir dependencias externas en runtime.

## Decisión

1. LogCore mantiene un registro global de rutas reservadas dentro del runtime (RF-007).
2. Dos instancias de `FileSink` con la misma ruta normalizada no pueden coexistir, incluso si pertenecen a distintos `Logger` (RF-007, §5.7.1).
3. La ruta se copia internamente, se resuelve respecto del directorio de trabajo actual en el momento de la creación y se normaliza léxicamente a una ruta absoluta (§5.7.1).
4. La normalización resuelve `.` y `..`, unifica separadores según la plataforma y no asciende por encima de la raíz; en UNC, la raíz es servidor + recurso compartido (RF-007, §5.7.1).
5. La comparación de rutas normalizadas es sensible a mayúsculas y minúsculas y no aplica normalización Unicode, incluso en Windows (§5.7.1).
6. La normalización no resuelve enlaces simbólicos ni duros; la exclusividad solo se garantiza para rutas que producen la misma cadena normalizada (§5.7.1).
7. La reserva de la ruta se realiza de forma sincronizada y atómica respecto de todas las creaciones y destrucciones de `FileSink`: la comprobación de disponibilidad y la incorporación al registro global constituyen una única operación sincronizada (§5.7.1).
8. La reserva se realiza **antes** de abrir el archivo. En particular, con `append = false` nunca se trunca un archivo antes de comprobar que la ruta pudo reservarse (§5.7.1).
9. Si la ruta ya está reservada, la creación devuelve `LOG_STATUS_NOT_APPLICABLE` y no abre ni modifica el archivo (§5.7.1).
10. Si cualquier operación posterior a la reserva falla, se libera la reserva y los recursos adquiridos; `*out_sink` permanece en `NULL` (§5.7.1).
11. La reserva permanece vigente durante toda la vida del `FileSink` y se libera cuando su destrucción se considera completada, incluso si el cierre del archivo falla (§5.7.1, §5.7.3).
12. El registro global de rutas reservadas está sincronizado como recurso global de LogCore (§10.3, §9.2).

## Alternativas consideradas

- **Abrir/truncar el archivo antes de reservar la ruta.** Descartada: con `append = false` podría truncar un archivo aunque la ruta no pudiera reservarse, lo que la spec prohíbe explícitamente (§5.7.1).
- **Permitir coexistencia de `FileSink` sobre la misma ruta normalizada.** Descartada: contradice RF-007 y §5.7.1.
- **Resolver enlaces simbólicos/duros para garantizar exclusividad física.** Descartada: la spec establece que no se resuelven y que la exclusividad es solo por cadena normalizada (RF-007, §5.7.1).
- **Comparación case-insensitive en Windows.** Descartada: la spec exige comparación sensible a mayúsculas/minúsculas, incluso en Windows, aceptando la limitación documentada (§5.7.1).
- **Sincronización entre procesos o bloqueo físico del archivo.** Descartada: fuera del MVP; la spec no garantiza sincronización entre procesos ni exclusividad física (RF-007).

Estas alternativas se enumeran por incompatibilidad con la especificación; no se registra una evaluación empírica que no haya ocurrido.

## Consecuencias

- **Positivas:**
  - Evita truncar archivos por creaciones que luego fallan en la reserva.
  - Regla de conflicto simple y determinista dentro del proceso.
  - La reserva atómica evita carreras entre creación y destrucción de `FileSink`.
  - La liberación al completar la destrucción permite reintentos sin perder la semántica de reserva.
- **Negativas / costos:**
  - No detecta conflictos por enlaces simbólicos, duros o diferencias de mayúsculas en Windows que apunten al mismo archivo físico.
  - Requiere un recurso global sincronizado durante toda la vida del proceso.
  - La comparación sensible a mayúsculas en Windows puede permitir reservas distintas para el mismo archivo físico, con la limitación ya documentada por la spec.
- **Seguimiento:**
  - Implementar normalización y reserva atómica conforme a §5.7.1.
  - Probar rechazo `LOG_STATUS_NOT_APPLICABLE`, ausencia de truncamiento antes de reserva, liberación en destrucción completada y concurrencia de creación/destrucción.
  - Enlazar este ADR en la columna `ADR` de `docs/traceability.md` para `RF-007` y `RNF-015`.
