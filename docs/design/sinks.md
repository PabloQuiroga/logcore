# Diseño de la capa Sinks

## Metadatos

- **Estado:** diseño conceptual previsto. **No implementado.**
- **Fuente de verdad:** `docs/specification.md` v1.0 (baseline aprobada).
- **Alcance:** capa Sinks descrita en `docs/specification.md` §10.1, con los contratos de §5.4–§5.7.
- **Evidencia de estado:** el repositorio no contiene `include/logcore/`, `src/`, `tests/`, `CMakeLists.txt` ni workflows de CI. Este documento describe el diseño derivado de la especificación, no código existente.
- **Convención:** `docs/design/README.md`.

Este artefacto no reemplaza la especificación ni introduce decisiones nuevas. Organiza el contenido normativo de los Sinks y deja explícitos los puntos que la especificación todavía no fija.

## 1. Propósito y límites

La capa Sinks implementa los contratos de distribución definidos por Core (§10.1, §10.2). Cada Sink concreto:

- Implementa el contrato común de `Sink`.
- Delega en Platform las operaciones de bajo nivel que necesita.
- No define reglas de negocio del Logger.
- No accede directamente a APIs de sistema operativo.

Quedan dentro de esta capa:

- `ConsoleSink`: escritura en `stdout`/`stderr` según nivel.
- `FileSink`: escritura en archivo, normalización y reserva de rutas.
- `CustomSink`: adaptación de callbacks provistos por el consumidor.
- La sincronización compartida de `ConsoleSink` y el registro global de rutas de `FileSink`.

Quedan fuera:

- El filtrado, la preparación del registro y la distribución (Core).
- Las primitivas de sistema operativo y el registro global de rutas como servicio (Platform).

## 2. Contrato común de Sink

Aplicable a los tres Sinks concretos (§5.4):

- `Sink` es un tipo opaco (§5.1).
- El tipo (`LogSinkType`) y el `sink_id` son inmutables durante el ciclo de vida; el identificador es único y no se reutiliza durante la ejecución del proceso.
- El nivel predeterminado es `LOG_LEVEL_TRACE`.
- El nivel puede consultarse y modificarse mientras el consumidor conserve el ownership.
- Una vez transferido el ownership al `Logger`, el nivel permanece inmutable y el consumidor no puede destruir ni modificar el Sink.
- `logcore_sink_is_active()` devuelve `false` en `DESTROYING` o `DESTROYED`.
- Cada función de destrucción acepta exclusivamente el tipo correspondiente; si el ownership fue transferido, devuelve `LOG_STATUS_NOT_APPLICABLE` sin modificar el puntero.
- Una destrucción completada libera el objeto y establece `*sink = NULL`, incluso si el resultado es `LOG_STATUS_PLATFORM_FAILURE`.
- Ante `LOG_STATUS_INTERNAL_ERROR`, el objeto permanece coherente para reintentar.

## 3. Componentes

| Componente | Responsabilidad | Referencia |
|---|---|---|
| `ConsoleSink` | Escribir cada registro como unidad completa en `stdout` o `stderr` según el nivel, con `fflush()` posterior. | RF-006, §5.6 |
| Sincronización compartida de `ConsoleSink` | Serializar escritura y vaciado entre instancias de `ConsoleSink` para evitar intercalaciones. | RF-006, §5.6, §9.2 |
| `FileSink` | Escribir registros en un archivo abierto en creación, con reserva de ruta normalizada y sincronización por instancia. | RF-007, §5.7 |
| Registro global de rutas reservadas | Impedir dos `FileSink` con la misma ruta normalizada, incluso en loggers distintos. | RF-007, §5.7.1, §9.2 |
| `CustomSink` | Adaptar callbacks `write`, `flush` y `destroy` provistos por el consumidor. | RF-008, §5.5 |
| Contrato de distribución | Recibir el registro completo ya formateado y escapado, sin campos individuales. | RF-008, §5.5 |

## 4. ConsoleSink

### 4.1 Creación

`logcore_console_sink_create(Sink **out_sink)` (§5.6):

- `out_sink` es obligatorio y se inicializa en `NULL` antes de las validaciones.
- Devuelve `LOG_STATUS_INVALID_ARGUMENT` si `out_sink` es `NULL`.
- Puede devolver `LOG_STATUS_OUT_OF_MEMORY`, `LOG_STATUS_PLATFORM_FAILURE` o `LOG_STATUS_INTERNAL_ERROR` según el fallo.
- Ante cualquier fallo, `*out_sink` permanece en `NULL`.
- El Sink se publica solo cuando está completamente inicializado.

### 4.2 Escritura

- `TRACE`, `DEBUG` e `INFO` se escriben en `stdout`; `WARN`, `ERROR` y `FATAL` en `stderr` (RF-006, §5.6).
- Cada registro se escribe como unidad completa usando su longitud explícita; no se incluye el terminador NUL.
- Si la escritura finaliza correctamente, se ejecuta `fflush()` sobre el flujo correspondiente antes de liberar la sincronización.
- Si la escritura falla o es incompleta, no se ejecuta `fflush()`, no hay reintentos y no se completa la escritura parcial.
- Los errores ordinarios de escritura o vaciado son fallos del Sink y contribuyen a `LOG_RESULT_SINK_FAILURE`; no interrumpen los Sinks siguientes.
- Los fallos de sincronización son errores de plataforma (`LOG_STATUS_PLATFORM_FAILURE`), no fallos ordinarios.
- LogCore no es propietario de `stdout` ni `stderr`, no los cierra y no modifica su configuración global.
- No se garantiza sincronización con escritores externos ni con otros procesos.

### 4.3 Concurrencia

- Todas las instancias de `ConsoleSink` comparten un mecanismo interno de sincronización de plataforma (§5.6, §9.2).
- Ese mecanismo serializa conjuntamente escritura y vaciado de cada registro.
- No se introducen bloqueos globales durante la ejecución de callbacks de otros Sinks (§9.2).

## 5. FileSink

### 5.1 Creación

`logcore_file_sink_create(const char *path, bool append, Sink **out_sink)` (§5.7.1):

- `path` es obligatorio y no puede estar vacío.
- `out_sink` es obligatorio y se inicializa en `NULL`.
- El orden lógico es: validar argumentos, resolver y normalizar la ruta, preparar estructuras y recursos, reservar atómicamente la ruta, abrir el archivo y publicar el Sink.
- La reserva de la ruta se realiza **antes** de abrir el archivo. Con `append = false`, nunca se trunca un archivo antes de comprobar que la ruta pudo reservarse.
- Si la ruta normalizada ya está reservada, devuelve `LOG_STATUS_NOT_APPLICABLE` sin abrir ni modificar el archivo.
- Si falla cualquier operación posterior a la reserva, se libera la reserva y los recursos adquiridos; `*out_sink` permanece en `NULL`.
- El archivo se abre en creación, en modo binario: `"ab"` si `append = true`, `"wb"` si `append = false`.

### 5.2 Rutas

- La ruta se copia internamente; modificaciones posteriores de la cadena del llamador no afectan al `FileSink`.
- Las rutas relativas se resuelven contra el directorio de trabajo actual en el momento de la creación.
- La ruta se normaliza léxicamente y se almacena como absoluta.
- La normalización resuelve `.` y `..`, unifica separadores según la plataforma y no asciende por encima de la raíz.
- POSIX: `/` es el único separador; `\` es un carácter ordinario.
- Windows: se admiten `/` y `\`, normalizados a `\`; se admiten rutas absolutas con unidad y UNC; se rechazan rutas relativas a una unidad (`C:logs\app.log`) y relativas a la raíz de la unidad actual (`\logs\app.log`).
- La comparación de rutas normalizadas es sensible a mayúsculas y minúsculas, incluso en Windows; no se aplica normalización Unicode.
- No se resuelven enlaces simbólicos ni duros.
- No se crean directorios ni se modifican permisos.
- No pueden coexistir dos `FileSink` con la misma ruta normalizada, incluso en loggers distintos.

### 5.3 Escritura

- Cada instancia de `FileSink` mantiene su propio mecanismo de sincronización para operaciones sobre el archivo (§5.7.2).
- El bloqueo abarca la escritura completa del registro y su `fflush()`.
- Se procesan exactamente `record_size` bytes; no se depende del terminador NUL ni se interpreta el registro como cadena.
- Una escritura exitosa se sigue de `fflush()`.
- No se realiza `fsync` ni se garantiza persistencia física.
- Si la escritura falla o es incompleta, no se ejecuta `fflush()`, no se reintenta, no se completa el fragmento restante y el archivo no se reabre automáticamente.
- El contenido parcial no se elimina ni se repara.
- Los errores ordinarios de escritura o `fflush` son fallos del Sink y no llevan al Logger a `FAULTED` por sí mismos.
- El mecanismo de sincronización se libera incluso ante fallo de escritura o `fflush`; si no puede liberarse de forma segura, se informa `LOG_STATUS_PLATFORM_FAILURE`.

### 5.4 Destrucción

- La destrucción cierra el archivo y libera los recursos, incluida la reserva de la ruta normalizada (§5.7.3).
- El cierre se intenta una sola vez. Si falla, el resultado se conserva mientras existan recursos pendientes; al liberar todo, la destrucción se considera completada y devuelve `LOG_STATUS_PLATFORM_FAILURE`.
- Si no puede liberarse la reserva de la ruta, la destrucción queda incompleta con `LOG_STATUS_INTERNAL_ERROR` y puede reintentarse sin repetir el cierre.
- La reserva se libera al completarse la destrucción, incluso si el cierre del archivo falló.

## 6. CustomSink

### 6.1 Creación

`logcore_custom_sink_create(write, flush, destroy, user_data, out_sink)` (§5.5):

- `write` y `out_sink` son obligatorios; `flush`, `destroy` y `user_data` son opcionales.
- `user_data` puede ser `NULL`.
- La creación exitosa **no** transfiere el ownership de `user_data`.
- Ante cualquier fallo, `*out_sink` permanece en `NULL` y el ownership de `user_data` permanece en el consumidor.

### 6.2 Callbacks

- `write` recibe el registro completo, ya formateado y escapado, terminado en NUL; `record_size` excluye el terminador.
- El puntero `record` solo es válido durante el callback; el consumidor debe copiar si necesita conservarlo.
- `flush` se ejecuta únicamente si `write` devuelve `LOG_STATUS_OK`; si no se proporciona, el vaciado se considera exitoso.
- Cualquier retorno distinto de `LOG_STATUS_OK` de `write` o `flush` es un fallo del Sink y contribuye a `LOG_RESULT_SINK_FAILURE`, incluso si el callback devuelve `LOG_STATUS_PLATFORM_FAILURE`.
- LogCore conserva el valor original en `LogSinkError.callback_status` y no lo interpreta como error de plataforma propio.
- `destroy` se ejecuta durante la destrucción, únicamente si fue proporcionado y el ownership de `user_data` fue transferido a LogCore.
- `destroy` se ejecuta como máximo una vez, incluso si la destrucción requiere reintentos.
- Si el `CustomSink` se destruye antes de incorporarse a un `Logger`, `destroy` no se ejecuta.

### 6.3 Concurrencia

- `write` y `flush` de una misma instancia se ejecutan serializados; no pueden solaparse.
- Los callbacks de distintos Sinks del mismo `Logger` se invocan secuencialmente en el orden de distribución.
- `write` y `flush` se ejecutan mientras el mutex del `Logger` propietario está adquirido.
- `destroy` no requiere el mutex del `Logger`.
- Los callbacks no deben registrar en ningún `Logger`, destruir loggers ni invocar operaciones que readquieran el mutex del Logger propietario.
- LogCore no mantiene bloqueos globales ni compartidos entre instancias mientras ejecuta callbacks.

## 7. Interacción con Core y Platform

- Core distribuye el mismo registro formateado a todos los Sinks aplicables, en orden de incorporación (RF-005, RF-009).
- `write` se ejecuta antes que `flush`; un fallo de `write` no dispara `flush` (RF-008, §5.5).
- Los Sinks dependen solo de contratos abstractos de Platform; no llaman directamente a pthreads, Windows API ni APIs de Apple (§10.2).
- Las operaciones de archivo, rutas, timestamps y sincronización se obtienen de Platform (§10.3).
- El registro global de rutas reservadas y la sincronización compartida de `ConsoleSink` son infraestructura interna de LogCore (§10.1, §9.2).

## 8. Decisiones ya fijadas por la especificación

- Niveles de `ConsoleSink`: `stdout` para TRACE/DEBUG/INFO y `stderr` para WARN/ERROR/FATAL (RF-006).
- `fflush()` después de cada escritura exitosa en consola y archivo (RF-006, §5.7.2).
- Sin `fsync` ni persistencia física garantizada (§5.7.2, §10.3).
- Apertura inmediata del archivo durante la creación del `FileSink` (RF-007).
- Reserva de ruta antes de abrir o truncar el archivo (§5.7.1).
- Registro global de rutas reservadas, sin coexistencia de rutas normalizadas iguales (RF-007).
- Callbacks de `CustomSink` como fallos del Sink ante cualquier retorno distinto de `LOG_STATUS_OK` (RF-008).
- `destroy` de `CustomSink` como máximo una vez (RF-008, §5.5).

## 9. Aspectos no definidos (resolver antes de implementar)

La especificación no fija estos puntos. No se asumen en este diseño:

1. **Representación interna del registro global de rutas reservadas:** estructura, capacidad y crecimiento no definidos.
2. **Granularidad de la sincronización compartida de `ConsoleSink`:** la spec exige serializar escritura y vaciado entre instancias, pero no fija si se usa un mecanismo único o uno por flujo.
3. **Mecanismo de despacho por tipo de Sink:** no se define si se usa una tabla de operaciones, un discriminante con `switch` u otra representación.
4. **Generación de `sink_id`:** la spec exige unicidad y no reutilización durante el proceso, pero no fija el mecanismo.
5. **Firmas concretas de las abstracciones de Platform:** no detalladas en la spec.
6. **Mapeo de errores nativos a `platform_error_code`:** la spec exige reportar el código cuando esté disponible, pero no fija el mapeo.
7. **Estrategia de copia y crecimiento de la ruta en `FileSink`:** no definida.
8. **Representación concreta del estado de destrucción reintentable del `FileSink`:** no definida.
9. **Tratamiento de `fflush()` sobre `stdout`/`stderr` cuando falla:** la spec lo clasifica como fallo ordinario del Sink, pero no detalla el código de error reportado.

Estos puntos deben resolverse en el diseño de implementación o en un ADR antes de escribir código, sin contradecir la especificación.

## 10. Trazabilidad

| Área de diseño | Requisitos | Estado |
|---|---|---|
| `ConsoleSink` y sincronización compartida | RF-006 | Pendiente |
| `FileSink` y reserva de rutas | RF-007 | Pendiente |
| `CustomSink` y callbacks | RF-008 | Pendiente |
| Portabilidad y estándar | RNF-001, RNF-002 | Pendiente |
| Símbolos y visibilidad | RNF-006 | Pendiente |
| Dependencias en runtime | RNF-013 | Pendiente |
| Compatibilidad ABI | RNF-020 | Pendiente |

La matriz completa y su estado verificable viven en `docs/traceability.md`. Este documento no marca ningún requisito como implementado.

## 11. Estado de implementación

- No hay código de Sinks ni headers públicos.
- No hay pruebas que verifiquen este diseño.
- No hay evidencia de CI.
- Este artefacto es una guía de implementación derivada de la especificación, no una prueba de funcionamiento.

Cuando exista implementación, este documento deberá actualizarse para distinguir lo realmente implementado de lo previsto, y la columna `Diseño` de `docs/traceability.md` deberá enlazarlo.
