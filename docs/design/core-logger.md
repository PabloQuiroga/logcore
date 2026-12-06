# Diseño del núcleo (Core)

## Metadatos

- **Estado:** diseño conceptual previsto. **No implementado.**
- **Fuente de verdad:** `docs/specification.md` v1.0 (baseline aprobada).
- **Alcance:** capa Core descrita en `docs/specification.md` §10.1–§10.4.
- **Evidencia de estado:** el repositorio no contiene `include/logcore/`, `src/`, `tests/`, `CMakeLists.txt` ni workflows de CI. Este documento describe el diseño derivado de la especificación, no código existente.
- **Convención:** `docs/design/README.md`.

Este artefacto no reemplaza la especificación ni introduce decisiones nuevas. Organiza el contenido normativo de la spec en una estructura implementable y deja explícitos los puntos que la spec todavía no fija.

## 1. Propósito y límites

Core define los contratos y las reglas de funcionamiento de la biblioteca (§10.1, §10.2). Quedan dentro de su responsabilidad:

- El objeto `Logger` y su estado de ciclo de vida.
- La validación de argumentos y de `LogDiagnostic`.
- El filtrado por nivel del Logger y por nivel de cada Sink.
- El parser de formatos y la preparación del registro.
- La distribución secuencial de registros a los Sinks.
- La consolidación de `LogResult` y del diagnóstico.
- La gestión de ownership y del ciclo de vida de los Sinks.

Quedan fuera del núcleo:

- Las implementaciones concretas de `ConsoleSink`, `FileSink` y `CustomSink` (capa Sinks).
- Las operaciones específicas de sistema operativo (capa Platform).
- Las utilidades privadas de memoria, parser y coordinación (capa Internal).

Referencias: §10.1, §10.2, §6, §8, §9.

## 2. Componentes conceptuales

| Componente | Responsabilidad | Referencia |
|---|---|---|
| `Logger` (tipo opaco) | Mantiene estado de ciclo de vida, nombre, nivel, colección ordenada de Sinks, mutex y admission gate. | §5.1, §5.3, §6.1 |
| Gestión de ciclo de vida | Transiciones atómicas `ACTIVE → DESTROYING → DESTROYED`; `FAULTED` terminal. | §5.3.1, §10.3 |
| Admisión y sincronización | Adquisición y liberación del mutex mediante admission gate, con reverificación de estado antes de acceder a estructuras protegidas. | §10.3, §9.1 |
| Validador de argumentos y diagnóstico | Valida `out_result`, coherencia de `LogDiagnostic`, argumentos obligatorios y nivel; inicializa salidas seguras. | §5.2, §8 (pasos 1–4) |
| Parser de formato (Internal) | Valida sintaxis y detecta construcciones prohibidas; no asigna memoria ni ejecuta conversiones. | §8 (paso 7), §10.1 (Internal) |
| Filtrado | Aplica el nivel del Logger y determina los Sinks aplicables según su nivel individual. | RF-003, §8 (pasos 9–12) |
| Preparación del registro | Ejecuta `vsnprintf()`, verifica tamaño/overflow, reserva memoria, obtiene un único timestamp UTC y construye el registro. | §8 (pasos 13–17), RF-009, RF-011, RF-012 |
| Distribuidor | Envía el registro secuencialmente a los Sinks aplicables en orden de incorporación; ejecuta `write` y, si corresponde, `flush`. | RF-005, RF-013, RF-014, §8 (paso 18) |
| Consolidador | Determina `LogResult` con la precedencia definida y registra diagnósticos en orden FIFO con truncamiento. | §7, §5.2 |
| Gestor de ownership | Transfiere el ownership del Sink al Logger en la incorporación exitosa; destruye Sinks en orden LIFO; conserva recursos para reintentos. | §6, §5.3.1 |
| Contrato de Sink | Core consume la interfaz común de Sink y el contrato de `CustomSink`; no implementa los Sinks concretos. | §5.4, §5.5, §10.1 |

## 3. Relación Logger–Sink–niveles

- Un `Sink` recién creado pertenece al consumidor. La incorporación exitosa mediante `logcore_logger_add_sink()` transfiere su ownership al `Logger`; si falla, el consumidor conserva el ownership sin transferencia parcial (§6.2).
- Un `Sink` no puede pertenecer a más de un `Logger`; un Sink duplicado se rechaza (§6.2).
- Una vez transferido el ownership, el consumidor no puede destruir ni modificar el Sink; su nivel queda inmutable (§5.4, §6.2).
- El nivel predeterminado de un Sink es `LOG_LEVEL_TRACE` (§5.4).
- El filtrado combina el nivel del Logger y el nivel individual de cada Sink. Si el Logger filtra, o si todos los Sinks aplicables filtran, el resultado es `LOG_RESULT_FILTERED` (§8 pasos 10–12).
- Los Sinks se distribuyen en el orden de incorporación (§8 paso 18, §5.3.3).
- Los callbacks `write` y `flush` se ejecutan bajo el mutex del Logger; los callbacks `destroy` no (§9.1).

## 4. Flujo de un mensaje de logging

El orden normativo está en §8. Agrupado por fases:

| Fase | Contenido | Resultados posibles |
|---|---|---|
| A. Validación inicial | Validar `out_result`, inicializarlo en `LOG_RESULT_NOT_EXECUTED`, validar coherencia de `LogDiagnostic` y argumentos obligatorios. | `LOG_STATUS_INVALID_ARGUMENT` |
| B. Admisión y estado | Adquirir el mutex mediante admission gate y reverificar el estado del Logger. | `LOG_RESULT_INVALID_STATE`, `LOG_RESULT_PLATFORM_FAILURE` |
| C. Formato y elegibilidad | Parsear y validar el formato, verificar existencia de Sinks, aplicar filtrado del Logger y de Sinks. | `LOG_RESULT_INVALID_FORMAT`, `LOG_RESULT_NO_SINKS`, `LOG_RESULT_FILTERED` |
| D. Preparación | `vsnprintf()`, verificación de tamaño/overflow, reserva de memoria, timestamp UTC único y construcción del registro. | `LOG_RESULT_MESSAGE_TOO_LARGE`, `LOG_RESULT_OUT_OF_MEMORY`, `LOG_RESULT_PLATFORM_FAILURE` |
| E. Distribución | Enviar el registro a los Sinks aplicables en orden; `write` y luego `flush`. | `LOG_RESULT_SINK_FAILURE`, `LOG_RESULT_PLATFORM_FAILURE` |
| F. Consolidación | Determinar el `LogResult` final y consolidar diagnósticos. | — |
| G. Liberación | Liberar el mutex; un fallo de liberación prevalece y marca el Logger como `FAULTED`. | `LOG_RESULT_PLATFORM_FAILURE` |

Reglas de corte temprano (§8):

- `LOG_RESULT_NO_SINKS` y `LOG_RESULT_FILTERED` finalizan sin obtener timestamp, sin `vsnprintf()` y sin invocar callbacks.
- Los fallos ordinarios de un Sink no interrumpen la distribución a los Sinks siguientes.
- Un error de infraestructura durante la distribución la interrumpe y tiene prioridad sobre los fallos ordinarios.
- La construcción del registro finaliza antes de iniciar la distribución.
- La liberación del mutex se intenta siempre que la operación lo haya adquirido.

La relación entre `LogStatus` y `LogResult` se define en §7.3: un `LOG_STATUS_OK` no garantiza que el mensaje haya sido escrito.

## 5. Gestión de recursos y ciclo de vida

- El `Logger` administra su estructura, la copia de su nombre, los Sinks incorporados y sus recursos de sincronización (§6.1).
- El ownership del Sink sigue la transición `CONSUMER_OWNED → LOGGER_OWNED`, sin transición inversa en el MVP (§6.4).
- `user_data` de un `CustomSink`: si se proporciona `destroy`, su ownership pasa a LogCore al incorporar el Sink exitosamente; si no, permanece en el consumidor (§6.3, §5.5).
- La destrucción del Logger intenta destruir los Sinks en orden LIFO. Ante `LOG_STATUS_INTERNAL_ERROR`, interrumpe y conserva los pendientes para reintento (§5.3.1).
- Los errores de cierre de archivos que no impiden completar la destrucción se registran en `had_file_close_failure` y afectan el resultado final (§5.3.1).
- `FAULTED` es terminal y no recuperable en el MVP: el Logger y sus recursos permanecen retenidos hasta el fin del proceso (§10.3).
- Los callbacks `destroy` se ejecutan como máximo una vez, incluso si la destrucción requiere reintentos (§5.5).

## 6. Dependencias internas

Reglas de §10.2:

- Core define los contratos y las reglas.
- Los Sinks implementan los contratos de distribución definidos por Core.
- Platform provee servicios de bajo nivel.
- Core y los Sinks dependen solo de contratos abstractos de Platform, nunca de APIs de sistema operativo.
- Platform no implementa reglas de negocio.
- Internal provee utilidades privadas sin asumir responsabilidades de otras capas.
- No se permiten dependencias circulares.

La inyección de dependencias internas (Clock, FileSystem, mutex instrumentado, Allocator) es privada, se configura antes de crear instancias y no se expone como símbolo público (§10.4).

## 7. Decisiones ya fijadas por la especificación

Estas decisiones no se reabren en este artefacto:

- Ejecución síncrona y modelo de concurrencia por mutex por Logger (§9.1).
- `Logger` y `Sink` son tipos opacos (§5.1).
- El estado de ciclo de vida es independiente del mutex y usa operaciones atómicas (§10.3).
- El parser de formatos no asigna memoria ni ejecuta conversiones (§8).
- Un único timestamp UTC por registro (§8 paso 16).
- Distribución secuencial en orden de incorporación (§8 paso 18).
- Ownership de Sinks bajo las reglas de §6.
- Sin `fsync` ni persistencia física garantizada (§10.3).

## 8. Aspectos no definidos (resolver antes de implementar)

La especificación no fija estos puntos. No se asumen en este diseño:

1. **Estructura interna de la colección de Sinks:** la spec exige orden de incorporación, acceso por índice y cantidad, pero no impone array dinámico, lista ni otra representación.
2. **Mecanismo de propagación de errores internos:** no se define si las funciones internas usan códigos de retorno, un contexto de operación u otro mecanismo.
3. **Descomposición en unidades de traducción y nombres de archivos internos:** no definida.
4. **Estrategia de espera controlada del admission gate:** la spec exige espera interrumpible, pero no fija algoritmo ni parámetros.
5. **Generación de `sink_id`:** la spec exige unicidad y no reutilización durante el proceso, pero no fija el mecanismo.
6. **Allocator por defecto:** la spec permite sustitución, pero no fija la implementación base.
7. **Estrategia de capacidad inicial y crecimiento para buffers de nombre y diagnóstico:** no definida.
8. **Primitivas concretas de Platform por sistema operativo:** corresponden a la capa Platform y no están detalladas en la spec.

Estos puntos deben resolverse en el diseño de implementación o en un ADR antes de escribir código, sin contradecir la especificación.

## 9. Trazabilidad

| Área de diseño | Requisitos | Estado |
|---|---|---|
| Creación, nivel y nombre del Logger | RF-001, RF-002, RF-004 | Parcial (RF-001/RF-002/RF-004 implementados; validación CI de RF-004 pendiente) |
| Filtrado | RF-003 | Pendiente |
| Distribución y orden | RF-005 | Pendiente |
| Contrato de Sink y CustomSink | RF-008 | Pendiente |
| Formato, escape y printf | RF-009, RF-010, RF-011 | Pendiente |
| Tamaño de mensajes | RF-012 | Pendiente |
| Errores de escritura y flush | RF-013, RF-014 | Pendiente |
| Destrucción y lifecycle | RF-015 | Pendiente |
| Macros de conveniencia | RF-016 | Pendiente |
| Portabilidad y estándar | RNF-001, RNF-002, RNF-003 | Pendiente |
| Headers y símbolos | RNF-004, RNF-005, RNF-006 | Pendiente |
| Calidad, dependencias y concurrencia | RNF-009, RNF-013, RNF-015 | Pendiente |
| Compatibilidad ABI | RNF-020 | Pendiente |

La matriz completa y su estado verificable viven en `docs/traceability.md`. Este documento no marca ningún requisito como implementado.

## 10. Estado de implementación

- No hay código de Core ni headers públicos.
- No hay pruebas que verifiquen este diseño.
- No hay evidencia de CI.
- Este artefacto es una guía de implementación derivada de la especificación, no una prueba de funcionamiento.

Cuando exista implementación, este documento deberá actualizarse para distinguir lo realmente implementado de lo previsto, y la columna `Diseño` de `docs/traceability.md` deberá enlazarlo.
