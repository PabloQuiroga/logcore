# ADR-0002: Modelo de sincronización del Logger con admission gate y estado FAULTED

- **Estado:** Accepted
- **Fecha:** 2026-12-02
- **Requisitos afectados:** RF-005, RF-015, RNF-015

> Este ADR no introduce una decisión nueva: registra como decisión de arquitectura el modelo de sincronización ya normado en `docs/specification.md` §9.1, §9.5, §10.3 y §5.3.1. El rationale se deriva de esas secciones; no proviene de una evaluación externa.

## Contexto

LogCore ejecuta logging de forma síncrona y soporta múltiples loggers independientes. Cada operación de logging debe observar una configuración consistente, distribuir el registro sin intercalación con otras operaciones del mismo Logger y coordinar la destrucción con intentos de adquisición en curso.

La especificación define que las estructuras protegidas del Logger se sincronizan mediante un mutex, pero también exige que el estado de ciclo de vida sea consultable y actualizable de forma atómica e independiente del mutex. Esto evita depender del mutex para decidir si una operación puede comenzar o si la destrucción puede progresar.

Las fuerzas relevantes son: evitar intercalación de registros, evitar accesos a estructuras protegidas durante la destrucción, detectar fallos de infraestructura de sincronización, no asumir `threads.h` y no introducir dependencias externas en runtime (RNF-013).

## Decisión

1. Cada instancia de `Logger` tiene sincronización independiente mediante su propio mutex (§9.1, §9.2).
2. El mutex del Logger protege configuración, nivel, nombre, incorporación de Sinks, procesamiento/distribución de mensajes y estructuras internas protegidas (§9.1).
3. El bloqueo se mantiene durante el procesamiento completo del mensaje, incluidos los callbacks `write` y `flush`; los callbacks `destroy` no se ejecutan bajo el mutex del Logger (§9.1).
4. El estado de ciclo de vida del Logger (`ACTIVE`, `DESTROYING`, `DESTROYED`, `FAULTED`) es atómico, independiente del mutex, monotónico y no restaura estados anteriores (§10.3).
5. La adquisición del mutex se realiza mediante admission gate exclusivo: comprobar `ACTIVE`, intentar adquisición no bloqueante, liberar el gate, y si está ocupado realizar espera controlada e interrumpible; tras adquirir el mutex se reverifica el estado antes de acceder a estructuras protegidas (§10.3).
6. La liberación normal obtiene el admission gate, libera el mutex y libera el gate. El gate permanece disponible en `DESTROYING` para permitir liberaciones en curso, pero `DESTROYING` impide nuevas adquisiciones (§10.3).
7. Un fallo de liberación del mutex establece atómicamente `FAULTED` manteniendo el acceso exclusivo al gate; el gate no vuelve a habilitarse tras `FAULTED` (§10.3).
8. Si no se puede obtener el gate durante una liberación, se conserva el mutex y se establece `FAULTED` mediante el mecanismo atómico independiente; la operación no abandona el procedimiento ni libera recursos dependientes (§10.3).
9. `FAULTED` es terminal y no recuperable en el MVP. El Logger y sus recursos permanecen retenidos hasta el fin del proceso para evitar accesos concurrentes o liberaciones inseguras (§10.3).
10. `logcore_logger_destroy()` no adquiere ni libera el mutex del Logger; consulta y actualiza el estado atómicamente, y exige que el consumidor garantice ausencia de operaciones concurrentes o adquisiciones pendientes (§5.3.1, §9.5).
11. Los errores de inicialización, adquisición o espera se informan como `LOG_STATUS_PLATFORM_FAILURE`; los fallos de liberación prevalecen sobre resultados previos y conservan diagnósticos ya registrados (§10.3).

## Alternativas consideradas

- **Usar solo el mutex del Logger para coordinar ciclo de vida y destrucción.** Descartada: la spec exige que el estado sea atómico e independiente del mutex (§10.3), porque la destrucción no adquiere el mutex y las admisiones deben poder interrumpirse cuando el estado deja de ser `ACTIVE`.
- **Permitir recuperación automática desde `FAULTED`.** Descartada: la spec declara `FAULTED` terminal y no recuperable en el MVP (§10.3), para evitar accesos concurrentes o liberaciones en condiciones no seguras.
- **Ejecutar callbacks `write`/`flush` fuera del mutex del Logger.** Descartada: la spec exige que el bloqueo se mantenga durante el procesamiento completo, incluidos esos callbacks (§9.1), lo que garantiza serialización del registro por Logger.
- **Usar un bloqueo global para todos los loggers.** Descartada: la spec exige sincronización independiente por Logger (§9.2) y limita mecanismos compartidos a casos concretos (ConsoleSink y registro de rutas de FileSink).

Estas alternativas se enumeran por incompatibilidad con la especificación; no se registra una evaluación empírica que no haya ocurrido.

## Consecuencias

- **Positivas:**
  - Serialización clara de operaciones por Logger y consistencia de configuración observada.
  - Separación entre estado de ciclo de vida y protección de estructuras internas.
  - Posibilidad de interrumpir esperas de adquisición cuando el Logger deja de ser `ACTIVE`.
  - El estado `FAULTED` evita liberar recursos en condiciones inseguras tras fallos de sincronización.
- **Negativas / costos:**
  - Mayor complejidad de implementación que un mutex simple.
  - Los callbacks `write`/`flush` se ejecutan con el mutex del Logger adquirido, lo que exige restricciones estrictas de reentrancia (§9.4).
  - `FAULTED` retiene recursos hasta el fin del proceso; no hay recuperación en el MVP.
  - La destrucción depende de que el consumidor cumpla el contrato de ausencia de operaciones concurrentes (§5.3.1, §9.5).
- **Seguimiento:**
  - Implementar el admission gate, las transiciones atómicas y la reverificación de estado según §10.3.
  - Probar concurrencia, interrupción de espera, fallos de liberación y transición a `FAULTED`.
  - Probar que `destroy` se ejecuta fuera del mutex del Logger y que `write`/`flush` se ejecutan bajo él.
  - Enlazar este ADR en la columna `ADR` de `docs/traceability.md` para `RF-005`, `RF-015` y `RNF-015`.
