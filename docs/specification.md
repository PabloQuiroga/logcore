# LogCore — Especificación del producto

**Versión:** 1.0  
**Estado:** Baseline aprobada  
**Lenguaje:** ISO C17  
**Licencia:** MIT

---

## 1. Propósito

LogCore es una biblioteca de logging modular, reutilizable y portable, desarrollada en ISO C17.

Su objetivo es proporcionar una API pública sencilla para registrar eventos desde aplicaciones C y C++, permitiendo múltiples instancias independientes, diferentes destinos de salida y mecanismos de extensión mediante sinks personalizados.

La biblioteca proporciona logging síncrono, con soporte para operaciones concurrentes y filtrado configurable por niveles.

LogCore debe poder integrarse como dependencia en proyectos independientes, sin obligar al consumidor a conocer sus detalles internos ni depender de frameworks externos.

## 2. Objetivos

- Proporcionar una API pública clara y documentada.
- Soportar múltiples loggers independientes.
- Permitir múltiples destinos de salida (*sinks*) por logger.
- Ofrecer filtrado por nivel en logger y sink.
- Proporcionar soporte para operaciones concurrentes mediante contratos explícitos de sincronización.
- Mantener una gestión explícita de memoria y ownership.
- Ser portable entre macOS, Linux y Windows.
- No introducir dependencias externas obligatorias de ejecución.
- Facilitar la integración mediante CMake, soportando bibliotecas estáticas y compartidas.
- Aplicar prácticas de Specification-Driven Development (SDD) y Test-Driven Development (TDD) durante el desarrollo.

## 3. Alcance del MVP

### 3.1 Funcionalidades incluidas

- Logger con niveles de severidad.
- Filtrado global por logger e individual por sink.
- ConsoleSink.
- FileSink.
- CustomSink para destinos personalizados.
- Formato textual uniforme y estable dentro de una misma versión mayor.
- Timestamps UTC en formato ISO 8601, con tres dígitos para la representación de milisegundos, sin garantizar una resolución real de un milisegundo.
- Niveles de severidad representados en mayúsculas.
- Registros de una única línea física, con mecanismos de escape definidos.
- Logging síncrono con soporte para operaciones concurrentes mediante contratos explícitos de sincronización.
- Distribución FIFO de registros hacia los sinks de un mismo logger.
- Distribución del mismo registro ya formateado y escapado a todos los sinks aplicables.
- Diagnóstico explícito de errores mediante LogStatus, LogResult, LogDiagnostic y LogSinkError.
- Gestión explícita de memoria, ownership y ciclo de vida.
- API pública basada en ISO C17, compatible con consumidores C y C++11.
- Construcción de bibliotecas estáticas y compartidas.
- Instalación y exportación de targets mediante CMake.
- Ejemplos ejecutables en C y C++.
- Testing automatizado y CI multiplataforma.
- Benchmarks independientes para evaluar rendimiento y detectar regresiones.

### 3.2 Fuera del MVP

- Logging asíncrono.
- Rotación automática de archivos.
- Formato JSON.
- Sinks remotos.
- Syslog.
- Sistemas generales de plugins y carga dinámica.
- Métricas de rendimiento integradas.
- Integración Java mediante JNA/JNI.

Estas funcionalidades podrán considerarse en un roadmap independiente y no formarán parte de los criterios de aceptación del MVP.

## 4. Requisitos funcionales

### RF-001. Creación del logger

La biblioteca permitirá crear múltiples instancias independientes.

Al crear un logger:

- Su nivel predeterminado será `LOG_LEVEL_INFO`.
- Su nombre será inicialmente `NULL`.
- No tendrá sinks asociados.
- No necesitará inicialización global.

La creación fallida deberá liberar todos los recursos parciales y no publicar una instancia parcialmente inicializada.

### RF-002. Niveles de logging

Se definirán seis niveles:

| Nivel | Valor |
|---|---:|
| TRACE | 0 |
| DEBUG | 1 |
| INFO | 2 |
| WARN | 3 |
| ERROR | 4 |
| FATAL | 5 |

Se aceptarán mensajes cuando:

`message_level >= configured_level`

FATAL representa exclusivamente severidad. Nunca finalizará ni abortará el proceso.

### RF-003. Filtrado

Existirán dos niveles de filtrado:

1. Nivel configurado en Logger.
2. Nivel individual de cada Sink.

El filtrado global tendrá prioridad sobre el filtrado individual de los Sinks.

Los Sinks tendrán `LOG_LEVEL_TRACE` como nivel predeterminado.

El procesamiento de un mensaje respetará el siguiente orden:

1. Validación de que la salida obligatoria `out_result` no sea `NULL`. Si es `NULL`, la operación finalizará con `LOG_STATUS_INVALID_ARGUMENT`.
2. Inicialización de `out_result` en `LOG_RESULT_NOT_EXECUTED`.
3. Validación de la coherencia de `LogDiagnostic`, cuando se proporcione. Si es incoherente, la operación finalizará con `LOG_STATUS_INVALID_ARGUMENT` sin modificar su contenido. Si es coherente, se inicializarán sus campos de diagnóstico.
4. Validación de los demás argumentos obligatorios y del nivel.
5. Adquisición del mutex del Logger. Si no se puede adquirir, la operación finalizará con `LOG_STATUS_PLATFORM_FAILURE` y establecerá `LOG_RESULT_PLATFORM_FAILURE` en `out_result`, sin iniciar el procesamiento del mensaje ni invocar callbacks.
6. Comprobación de que el Logger se encuentre en estado `ACTIVE`.
7. Inspección sintáctica de la cadena de formato.
8. Rechazo de formatos inválidos o prohibidos.
9. Comprobación de la existencia de Sinks incorporados al Logger.
10. Aplicación del nivel de filtrado del Logger.
11. Determinación de los Sinks aplicables según sus niveles individuales.
12. Finalización con `LOG_RESULT_FILTERED` cuando ningún Sink resulte aplicable.
13. Formateo del mensaje mediante `vsnprintf()`.
14. Escape de las barras invertidas y los caracteres de control del nombre del Logger y del contenido del mensaje.
15. Obtención de un único timestamp UTC para el registro.
16. Construcción completa del registro.
17. Distribución secuencial a los Sinks aplicables.
18. Consolidación de los resultados y del diagnóstico de la operación.

Los resultados de las etapas de filtrado serán:

- Si el Logger no tiene Sinks incorporados, la operación devolverá `LOG_RESULT_NO_SINKS`.
- Si el nivel configurado en el Logger filtra el mensaje, devolverá `LOG_RESULT_FILTERED`.
- Si el Logger acepta el mensaje, pero ninguno de sus Sinks resulta aplicable por su nivel individual, devolverá `LOG_RESULT_FILTERED`.
- Si existe al menos un Sink aplicable y el procesamiento finaliza correctamente, devolverá `LOG_RESULT_OK`.

Los resultados `LOG_RESULT_NO_SINKS` y `LOG_RESULT_FILTERED` no requieren obtener el timestamp, ejecutar `vsnprintf()` ni invocar callbacks.

La validación sintáctica del formato se realizará antes de comprobar la existencia de Sinks y aplicar los filtros. Por lo tanto, un formato inválido se detectará incluso cuando el Logger no tenga Sinks o el mensaje hubiera sido filtrado.

Si el Logger no se encuentra en estado `ACTIVE`, el procesamiento finalizará antes de validar sintácticamente el formato.

### RF-004. Nombre del logger

El nombre será opcional.

- `NULL` elimina el nombre.
- Una cadena vacía será inválida.
- LogCore conservará una copia.
- No existirá un límite artificial de longitud.
- No se realizará validación UTF-8.
- Los caracteres de control y barras invertidas se escaparán al construir el registro.

### RF-005. Distribución

Un logger podrá contener varios sinks.

El procesamiento será secuencial y respetará el orden de incorporación de los sinks.

Las llamadas concurrentes de logging sobre un mismo logger se procesarán en el orden en que adquieran el mecanismo interno de sincronización del logger.

Un fallo en un sink no impedirá procesar los siguientes sinks aplicables.

No existirá eliminación individual de sinks en el MVP.

### RF-006. ConsoleSink

El destino de salida dependerá del nivel:

- TRACE, DEBUG e INFO: `stdout`.
- WARN, ERROR y FATAL: `stderr`.

Cada registro se escribirá como una unidad completa y se ejecutará `fflush()` después de cada escritura.

Todas las instancias de ConsoleSink compartirán un mecanismo interno de sincronización para evitar intercalaciones entre sus propias escrituras.

No se garantiza sincronización ni atomicidad frente a escritores externos o procesos diferentes.

### RF-007. FileSink

El FileSink permitirá configurar una ruta y el comportamiento de apertura.

La apertura será inmediata durante su creación.

El modo de apertura se determinará explícitamente mediante el parámetro `append` de la API.

Con `append = false`, el archivo se truncará al crear el sink.

Reglas:

- LogCore conservará una copia de la ruta.
- Las rutas relativas se resolverán contra el directorio de trabajo actual al crear el sink.
- La ruta normalizada será absoluta.
- La normalización será léxica y contemplará los componentes `.` y `..` y los separadores propios de cada plataforma.

La interpretación de las rutas dependerá de la plataforma:

- En POSIX, `/` será el único separador. La barra invertida se tratará como un carácter ordinario.
- En Windows, se admitirán `/` y `\` como separadores, y ambos se normalizarán a `\`.
- En Windows, se admitirán rutas absolutas con unidad y rutas UNC con servidor y recurso compartido.
- En Windows, se rechazarán las rutas relativas a una unidad, como `C:logs\app.log`, y las rutas relativas a la raíz de la unidad actual, como `\logs\app.log`.

La normalización resolverá los componentes `.` y `..` sin permitir que el resultado ascienda por encima de la raíz de la ruta. En rutas UNC, la raíz estará constituida por el servidor y el recurso compartido.

Las rutas vacías o que no puedan resolverse como rutas absolutas válidas se rechazarán con `LOG_STATUS_INVALID_ARGUMENT`.

- No se crearán directorios automáticamente.
- No se modificarán permisos.
- No se resolverán enlaces simbólicos ni duros.
- No se garantizará protección frente a modificaciones externas.
- No habrá sincronización entre procesos.
- No se garantizará exclusividad física del archivo.

Se mantendrá un registro de rutas reservadas dentro del runtime de LogCore. Dos FileSink con la misma ruta normalizada no podrán coexistir, incluso entre loggers diferentes.

La reserva de rutas se realizará de forma sincronizada y se liberará durante la destrucción del sink, incluso si se produce un error al cerrar el archivo.

Si el archivo deja de estar disponible, el sink permanecerá asociado y se informará el error en los mensajes posteriores. No se garantiza la reapertura automática de handles definitivamente inválidos.

### RF-008. CustomSink

Los consumidores podrán implementar destinos personalizados mediante callbacks.

El callback de escritura recibirá el registro completo, ya formateado y escapado.

No recibirá campos individuales.

La escritura se ejecutará primero. Si existe callback de flush, se invocará solamente después de una escritura exitosa.

Los callbacks no podrán conservar el puntero del mensaje después de retornar, salvo que realicen una copia.

El callback de escritura deberá procesar el registro completo como una unidad lógica. Cualquier retorno distinto de `LOG_STATUS_OK` se considerará un fallo del sink.

### RF-009. Formato de salida

Todos los sinks aplicables recibirán el mismo registro formateado:

`2026-11-23T08:15:30.125Z [INFO] [network] Connection established`

Estructura:

`TIMESTAMP [LEVEL] [LOGGER_NAME] MESSAGE`

El campo del logger será opcional. Cuando no exista nombre, se omitirá completamente ese campo.

Características:

- Timestamp UTC ISO 8601.
- Tres dígitos para la representación de milisegundos, sin garantizar una resolución real de un milisegundo.
- Reloj de pared, no monotónico.
- Nivel en mayúsculas.
- Un registro por línea física.
- Un único `\n` final.
- Los elementos estructurales del registro, incluidos el timestamp, los delimitadores y el nivel, utilizarán caracteres ASCII.
- Los bytes no ASCII presentes en el nombre del Logger y en el mensaje se preservarán sin conversión.

El timestamp se obtendrá una sola vez por registro y será compartido por todos los sinks que lo reciban.

El formato no será configurable en el MVP.

### RF-010. Escape de contenido

Se escaparán los siguientes bytes:

| Byte original | Representación |
|---|---|
| Barra invertida (`0x5C`) | `\\` |
| Nueva línea (`0x0A`) | `\n` |
| Retorno de carro (`0x0D`) | `\r` |
| Tabulación (`0x09`) | `\t` |
| NUL interno (`0x00`) | `\x00` |
| Otros bytes de control C0 (`0x01`–`0x1F`) y DEL (`0x7F`) | `\xNN` |

Los bytes comprendidos entre `0x80` y `0xFF` se conservarán sin modificación, independientemente de la codificación del contenido.

Los escapes hexadecimales tendrán exactamente dos dígitos. Cuando el byte siguiente sea un dígito hexadecimal, se insertará un punto y coma (`;`) inmediatamente después del escape para evitar ambigüedades.

Estas reglas se aplicarán tanto al nombre del Logger como al mensaje.

### RF-011. Formato printf

La API aceptará especificadores de formato definidos por ISO C17.

Se utilizará `vsnprintf()` y se respetará la longitud devuelta.

No se admitirán:

- `%n`.
- Formatos posicionales, como `%2$d`.
- Extensiones GNU, POSIX o específicas de compiladores.
- Especificadores sintácticamente inválidos.

Se implementará un parser interno que inspeccione la cadena antes del filtrado.

El parser deberá:

- Reconocer la gramática de formatos definida por ISO C17.
- Detectar especificadores incompletos.
- Detectar modificadores de longitud sin conversión.
- Detectar combinaciones sintácticas inválidas.
- Detectar `%n`.
- Detectar referencias posicionales.
- Reconocer correctamente `%%`.
- No realizar asignaciones de memoria.
- No evaluar argumentos variádicos.

No intentará validar la compatibilidad entre los tipos de los argumentos y los especificadores. Esa responsabilidad corresponde al consumidor.

Los argumentos `%s` deberán ser punteros válidos, no NULL y apuntar a cadenas terminadas en NUL.

El formato será considerado confiable. El consumidor deberá evitar utilizar texto externo directamente como cadena de formato.

Se prohíben cambios globales de locale. La representación de los datos formateados podrá depender del locale del proceso.

### RF-012. Tamaño de mensajes

No existirá un límite artificial ni un máximo de tamaño configurable impuesto por LogCore.

El tamaño estará limitado exclusivamente por:

- Los recursos disponibles.
- La capacidad de representación de `size_t`.
- La capacidad de representación del valor devuelto por `vsnprintf()`, de tipo `int`, cuando corresponda.
- Las restricciones reales de las plataformas y de las operaciones de asignación de memoria.

Se utilizará la longitud devuelta por `vsnprintf()`, nunca `strlen()` para determinar la longitud del mensaje formateado.

El terminador NUL final no formará parte del registro.

Se comprobará overflow en todas las operaciones de cálculo y expansión, incluida la reserva de espacio para terminadores.

No se permitirá truncamiento silencioso.

Si no es posible completar el formateo o la expansión del registro, se informará el error correspondiente y no se distribuirá un registro incompleto.

### RF-013. Errores de escritura

Cada sink deberá recibir el registro completo como unidad lógica de escritura.

Una escritura incompleta se considerará fallida.

No se realizarán reintentos automáticos de escrituras parciales.

Si la escritura de un sink falla, no se ejecutará su correspondiente operación de flush.

Un fallo de escritura o flush no impedirá continuar la distribución hacia los siguientes sinks aplicables.

No se garantizará atomicidad frente a otros procesos o escritores externos.

Los errores devueltos por los callbacks de escritura o flush de un `CustomSink`, incluido `LOG_STATUS_PLATFORM_FAILURE`, se considerarán fallos del Sink y no interrumpirán la distribución hacia los siguientes Sinks aplicables.

Los errores internos de plataforma de LogCore que impidan continuar correctamente la distribución provocarán su interrupción inmediata. No se invocarán los callbacks de los Sinks restantes.

### RF-014. Flush

ConsoleSink y FileSink realizarán flush después de cada escritura exitosa.

Un CustomSink podrá omitir el callback de flush.

Cuando no se proporcione el callback de flush, la operación se considerará exitosa.

Cualquier retorno distinto de `LOG_STATUS_OK` del callback de flush se considerará un fallo del sink.

El flush de un stream o archivo no garantiza persistencia física inmediata en almacenamiento.

### RF-015. Destrucción

La destrucción será explícita y síncrona.

Los sinks asociados a un logger se destruirán en orden inverso al de incorporación (LIFO).

El proceso de distribución continuará respetando el orden FIFO.

El consumidor deberá garantizar que no existan operaciones concurrentes ni nuevos accesos durante la destrucción del logger.

La función `logcore_logger_destroy(Logger **logger)` recibirá un puntero obligatorio.

- Si `logger` es `NULL`, devolverá `LOG_STATUS_INVALID_ARGUMENT`.
- Si `logger` es válido y `*logger` es `NULL`, devolverá `LOG_STATUS_OK` sin realizar ninguna operación.
- Si la destrucción tiene éxito, liberará los recursos asociados y establecerá `*logger` en `NULL`.

La destrucción de sinks se realizará mediante funciones específicas para cada tipo:

- `logcore_console_sink_destroy(Sink **sink)`.
- `logcore_file_sink_destroy(Sink **sink)`.
- `logcore_custom_sink_destroy(Sink **sink)`.

Estas funciones recibirán un puntero obligatorio.

- Si el puntero externo es `NULL`, devolverán `LOG_STATUS_INVALID_ARGUMENT`.
- Si el puntero es válido y `*sink` es `NULL`, devolverán `LOG_STATUS_OK` sin realizar ninguna operación.
- Rechazarán la destrucción directa de sinks cuyo ownership haya sido transferido a un logger.
- Al completar correctamente la destrucción, establecerán `*sink` en `NULL`.

No existirá una función genérica `logcore_sink_destroy()` en el MVP.

### RF-016. Macros de conveniencia

Se ofrecerán macros para los seis niveles:

- `LOGCORE_TRACE`
- `LOGCORE_DEBUG`
- `LOGCORE_INFO`
- `LOGCORE_WARN`
- `LOGCORE_ERROR`
- `LOGCORE_FATAL`

Las macros:

- Recibirán logger, formato y argumentos.
- Devolverán `LogStatus`.
- Evaluarán cada argumento una sola vez cuando estén habilitadas.
- Podrán deshabilitarse individualmente mediante las siguientes macros de preprocesador:

  - `LOGCORE_DISABLE_TRACE`
  - `LOGCORE_DISABLE_DEBUG`
  - `LOGCORE_DISABLE_INFO`
  - `LOGCORE_DISABLE_WARN`
  - `LOGCORE_DISABLE_ERROR`
  - `LOGCORE_DISABLE_FATAL`

Cuando una macro de nivel esté deshabilitada, no evaluará ninguno de sus argumentos y devolverá `LOG_STATUS_OK`.

Las macros no serán símbolos exportados de la biblioteca.

La API principal continuará siendo `logcore_logger_log()`.

## 5. Contratos de API pública

### 5.1 Tipos principales

```c
typedef struct Logger Logger;
typedef struct Sink Sink;

typedef enum {
    LOG_LEVEL_TRACE = 0,
    LOG_LEVEL_DEBUG = 1,
    LOG_LEVEL_INFO = 2,
    LOG_LEVEL_WARN = 3,
    LOG_LEVEL_ERROR = 4,
    LOG_LEVEL_FATAL = 5
} LogLevel;

typedef enum {
    LOG_STATUS_OK = 0,
    LOG_STATUS_INVALID_ARGUMENT = 1,
    LOG_STATUS_OUT_OF_MEMORY = 2,
    LOG_STATUS_INTERNAL_ERROR = 3,
    LOG_STATUS_PLATFORM_FAILURE = 4,
    LOG_STATUS_BUFFER_TOO_SMALL = 5,
    LOG_STATUS_NOT_APPLICABLE = 6
} LogStatus;

typedef enum {
    LOG_RESULT_NOT_EXECUTED = 0,
    LOG_RESULT_OK = 1,
    LOG_RESULT_NO_SINKS = 2,
    LOG_RESULT_INVALID_FORMAT = 3,
    LOG_RESULT_MESSAGE_TOO_LARGE = 4,
    LOG_RESULT_OUT_OF_MEMORY = 5,
    LOG_RESULT_SINK_FAILURE = 6,
    LOG_RESULT_PLATFORM_FAILURE = 7,
    LOG_RESULT_INVALID_STATE = 8,
    LOG_RESULT_FILTERED = 9,
    LOG_RESULT_INTERNAL_ERROR = 10
} LogResult;

typedef enum {
    LOG_SINK_TYPE_CONSOLE = 0,
    LOG_SINK_TYPE_FILE = 1,
    LOG_SINK_TYPE_CUSTOM = 2
} LogSinkType;

typedef enum {
    LOG_SINK_ERROR_WRITE = 0,
    LOG_SINK_ERROR_FLUSH = 1,
    LOG_SINK_ERROR_INVALID_STATE = 2
} LogSinkErrorType;
```

`Logger` y `Sink` son tipos opacos. Su representación interna no forma parte de la API pública.

`LogLevel` define los niveles de severidad y su orden de comparación.

`LogStatus` representa el estado de ejecución de una operación de la API pública.

`LOG_STATUS_NOT_APPLICABLE` indica que los argumentos son válidos, pero la operación no puede aplicarse debido a las condiciones actuales del objeto, restricciones de ownership o conflictos con recursos existentes. Esta condición no representa por sí misma un error de plataforma ni una inconsistencia interna.

`LOG_STATUS_BUFFER_TOO_SMALL` indica que el buffer proporcionado por el consumidor no tiene capacidad suficiente para completar la operación solicitada. La operación no realizará una copia parcial.

`LOG_STATUS_INTERNAL_ERROR` Indica que se produjo un error durante una operación interna necesaria para ejecutar una operación de LogCore y que este impidió completarla correctamente.

`LogResult` representa el resultado del procesamiento de una operación de logging.

`LOG_RESULT_INVALID_STATE` indica que la operación de logging no pudo procesarse porque el Logger se encontraba en estado `DESTROYING` o `DESTROYED`.

`LOG_RESULT_INTERNAL_ERROR` Indica que se produjo un error durante el procesamiento interno del mensaje que impidió completarlo de forma segura.

`LogSinkType` identifica el tipo concreto de un Sink.

`LogSinkErrorType` identifica la operación del Sink que produjo un error.

Los valores numéricos de todas las enumeraciones públicas serán estables dentro de una misma versión mayor. Los nuevos valores se agregarán al final y nunca se reutilizarán valores anteriores.

Los consumidores no deberán asumir que conocen todos los valores futuros de las enumeraciones.

### 5.2 Diagnóstico
#### 5.2.1 Estructuras públicas

```c
typedef struct {
    uint64_t sink_id;
    LogSinkErrorType error_type;
    int platform_error_code;
    LogStatus callback_status;
} LogSinkError;

typedef struct {
    LogSinkError *sink_errors;
    size_t sink_errors_capacity;
    size_t sink_errors_count;
    size_t sink_errors_total;
    bool sink_errors_truncated;
} LogDiagnostic;
```

#### 5.2.2 Contrato de LogSinkError

- `sink_id` identifica de forma única al sink que produjo el error.
- `error_type` identifica la operación que falló: escritura, flush o estado inválido.
- `LOG_SINK_ERROR_INVALID_STATE` identifica una situación en la que LogCore detecta que un Sink no se encuentra en estado `ACTIVE` al intentar distribuirle un registro. Este diagnóstico representa una inconsistencia interna y no un fallo ordinario de escritura o flush.
- `platform_error_code` contiene el código de error nativo de la plataforma cuando está disponible. En caso contrario, su valor será `0`.
- `callback_status` contiene el valor devuelto por el callback de un CustomSink cuando este haya sido invocado y haya producido el error. Cuando no se haya invocado ningún callback, su valor será `LOG_STATUS_NOT_APPLICABLE`, independientemente del tipo de Sink.
#### 5.2.3 Contrato de LogDiagnostic

- `LogDiagnostic` es un parámetro opcional. Si es `NULL`, LogCore no recopila diagnósticos.
- `sink_errors` apunta a un buffer proporcionado y administrado por el consumidor. LogCore no reserva ni libera memoria para este buffer.
- Cuando `sink_errors_capacity` es `0`, `sink_errors` puede ser `NULL`.
- Cuando `sink_errors_capacity` es mayor que `0`, `sink_errors` debe ser un puntero válido a un buffer escribible con capacidad suficiente para almacenar la cantidad declarada de elementos.
- Las combinaciones incoherentes entre `sink_errors` y `sink_errors_capacity` producen `LOG_STATUS_INVALID_ARGUMENT`.
- El buffer no debe superponerse con la estructura `LogDiagnostic`.
- Después de validar la coherencia de `LogDiagnostic`, LogCore inicializa `sink_errors_count`, `sink_errors_total` y `sink_errors_truncated` en `0`, `0` y `false`, respectivamente.
- Esta inicialización ocurre antes de validar los demás argumentos de la operación. Si la estructura es incoherente, no se modifica.
- `sink_errors_count` indica la cantidad de errores almacenados efectivamente en el buffer.
- `sink_errors_total` indica la cantidad total de errores detectados durante la operación.
- `sink_errors_truncated` indica que no fue posible almacenar todos los errores detectados.
- LogCore escribe únicamente en las posiciones efectivamente utilizadas del buffer.
- Los errores se almacenan en orden FIFO, siguiendo el orden de procesamiento de los sinks.
- Se registra como máximo un error por sink durante cada operación de logging.
- Si falla la escritura de un sink, no se intenta ejecutar su operación de flush.
- Si falla el flush, se registra el error correspondiente.

#### 5.2.4 Capacidad y truncamiento

- Si la cantidad de errores supera la capacidad disponible, LogCore continúa procesando los sinks y almacena únicamente los errores que caben en el buffer.
- `sink_errors_total` se incrementa por cada error detectado, independientemente de que pueda almacenarse.
- Cuando se detecte un error que no pueda almacenarse por falta de capacidad, `sink_errors_truncated` se establecerá en `true`.
- Si el contador alcanza `SIZE_MAX`, permanece saturado en ese valor y `sink_errors_truncated` se establece en `true`.
- El desbordamiento del contador no interrumpe el procesamiento de los sinks.
- El truncamiento del diagnóstico no modifica por sí mismo el resultado del procesamiento de logging.
- Si se produce un fallo interno de plataforma que impide completar correctamente la operación, `LOG_RESULT_PLATFORM_FAILURE` tiene prioridad sobre `LOG_RESULT_SINK_FAILURE`.

#### 5.2.5 Concurrencia y responsabilidad del consumidor

- Cada operación de logging debe utilizar un buffer de diagnóstico independiente.
- El consumidor no debe compartir simultáneamente el mismo buffer entre operaciones concurrentes.
- La sincronización y la validez del buffer durante la llamada son responsabilidad del consumidor.
- LogCore no conserva referencias al buffer después de finalizar la operación.

### 5.3 API Logger

```c
LogStatus logcore_logger_create(Logger **out_logger);

LogStatus logcore_logger_destroy(Logger **logger);

LogStatus logcore_logger_set_name(
    Logger *logger,
    const char *name
);

LogStatus logcore_logger_get_name(
    const Logger *logger,
    const char **out_name
);

LogStatus logcore_logger_copy_name(
    const Logger *logger,
    char *buffer,
    size_t buffer_size,
    size_t *out_required_size
);

LogStatus logcore_logger_set_level(
    Logger *logger,
    LogLevel level
);

LogStatus logcore_logger_get_level(
    const Logger *logger,
    LogLevel *out_level
);

LogStatus logcore_logger_is_active(
    const Logger *logger,
    bool *out_is_active
);

LogStatus logcore_logger_get_sink_count(
    const Logger *logger,
    size_t *out_count
);

LogStatus logcore_logger_get_sink(
    const Logger *logger,
    size_t index,
    const Sink **out_sink
);

LogStatus logcore_logger_add_sink(
    Logger *logger,
    Sink **sink
);

LogStatus logcore_logger_log(
    Logger *logger,
    LogLevel level,
    LogResult *out_result,
    LogDiagnostic *out_diagnostic,
    const char *format,
    ...
);

LogStatus logcore_logger_log_simple(
    Logger *logger,
    LogLevel level,
    const char *format,
    ...
);
```

#### 5.3.1 Creación y destrucción

**`logcore_logger_create()`**

- `out_logger` es obligatorio.
- Si `out_logger` es `NULL`, devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- Si `out_logger` no es `NULL`, establece `*out_logger` en `NULL` antes de realizar las demás validaciones.
- Crea un Logger completamente inicializado, con nivel predeterminado `LOG_LEVEL_INFO`, sin nombre y sin Sinks asociados.
- Inicializa atómicamente el estado del ciclo de vida en `ACTIVE`.
- Inicializa la puerta atómica de admisión en estado habilitado.
- Inicializa el mutex del Logger mediante la abstracción proporcionada por Platform.
- La inicialización del mutex deberá realizarse después de completar las demás inicializaciones y reservas de recursos que puedan fallar.
- Si la inicialización del mutex falla, Platform deberá garantizar que este permanece sin inicializar y que la memoria que lo contiene puede liberarse de forma segura.
- Si se produce un error de asignación de memoria, devuelve `LOG_STATUS_OUT_OF_MEMORY`. Si falla una inicialización proporcionada por Platform, devuelve `LOG_STATUS_PLATFORM_FAILURE`. Si se detecta una inconsistencia interna que impida completar la creación de forma segura, devuelve `LOG_STATUS_INTERNAL_ERROR`.
- Ante cualquier fallo, libera todos los recursos cuya liberación pueda garantizarse de forma segura y mantiene `*out_logger` en `NULL`.
- Nunca publica una instancia parcialmente inicializada. `*out_logger` recibirá la dirección del Logger únicamente después de completar correctamente todas las inicializaciones.

**`logcore_logger_destroy()`**

- `logger` es obligatorio. Si es `NULL`, devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- Si `*logger` es `NULL`, devuelve `LOG_STATUS_OK` sin realizar ninguna operación.
- El consumidor deberá garantizar que no existan operaciones concurrentes sobre el Logger ni intentos de adquisición del mutex pendientes antes de invocar esta función. Tampoco deberá permitir nuevos accesos al Logger durante la destrucción.
- La función consultará atómicamente el estado del ciclo de vida del Logger, sin adquirir su mutex.
- Si el estado es `FAULTED`, devolverá `LOG_STATUS_PLATFORM_FAILURE`, conservará el puntero y todos los recursos asociados, y no intentará adquirir, liberar ni destruir el mutex ni liberar otros recursos internos del Logger.
- La función establecerá atómicamente el estado `DESTROYING` mediante una operación de comparación e intercambio que permita realizar únicamente la transición desde `ACTIVE`. Si el Logger ya se encuentra en `DESTROYING` debido a un intento anterior incompleto, continuará con el proceso de destrucción. No deberá sobrescribir los estados `FAULTED` ni `DESTROYED`.
- La destrucción del Logger no adquirirá ni liberará su mutex. La exclusión de operaciones concurrentes estará garantizada por el contrato de uso de esta función.
- La puerta de admisión permanecerá operativa durante todo el proceso de destrucción para permitir completar los procedimientos de liberación que pudieran encontrarse en curso.
- El estado `DESTROYING` impedirá el inicio de nuevas adquisiciones del mutex, conforme al protocolo establecido en la sección 10.3.
- La liberación final del mutex y de los recursos asociados al mecanismo de admisión se realizará únicamente cuando pueda garantizarse que no existen operaciones ni intentos de adquisición pendientes.
- Intenta destruir los `Sink` asociados en orden LIFO, inverso al orden en que fueron agregados. Si la destrucción de un `Sink` devuelve `LOG_STATUS_INTERNAL_ERROR`, interrumpe la destrucción de los Sinks restantes y conserva los recursos pendientes para permitir un reintento posterior, preservando el orden LIFO.
- Cuando la destrucción de un `Sink` se completa, LogCore lo elimina de los recursos pendientes del Logger. Esto incluye los casos en que la destrucción devuelve `LOG_STATUS_PLATFORM_FAILURE` debido a un error al cerrar un archivo.
- Si la destrucción de un `Sink` devuelve `LOG_STATUS_INTERNAL_ERROR`, ese `Sink` permanece asociado al Logger, en un estado interno coherente que permita reintentar su destrucción.
- Una llamada posterior a `logcore_logger_destroy()` continuará únicamente con los `Sink` cuya destrucción haya quedado pendiente. No volverá a intentar destruir los `Sink` cuya destrucción ya se haya completado.
- Si uno o más `Sink` no pudieron destruirse por una inconsistencia interna, la función devolverá `LOG_STATUS_INTERNAL_ERROR` y conservará el Logger para permitir reintentar la operación. LogCore liberará únicamente los recursos internos cuya liberación sea segura y conservará los necesarios para mantener el Logger coherente y permitir el reintento.
- Si durante la destrucción de uno o más `FileSink` se produce un error al cerrar el archivo, LogCore continuará con la destrucción de los demás `Sink`. Estos errores no impedirán continuar con la destrucción y se conservarán entre los distintos intentos.
- LogCore mantendrá un indicador interno `had_file_close_failure` en el Logger, inicializado en `false`. Cuando la destrucción de cualquier `FileSink` produzca un error al cerrar su archivo y la destrucción de ese `FileSink` se considere completada, establecerá este indicador en `true`. Una vez establecido, no volverá a `false` durante la vida del Logger. Su valor se conservará entre los distintos intentos de destrucción y determinará el resultado final de `logcore_logger_destroy()`.
- El indicador `had_file_close_failure` registrará exclusivamente los errores de cierre de archivos que no impidan completar la destrucción del `FileSink`. No se utilizará para registrar errores que dejen pendiente la destrucción de un `Sink`.
- Mientras queden recursos pendientes cuya destrucción no pueda completarse por una inconsistencia interna, `LOG_STATUS_INTERNAL_ERROR` tendrá prioridad sobre `LOG_STATUS_PLATFORM_FAILURE`.
- Una vez completada la destrucción de todos los `Sink`, LogCore liberará los recursos internos que no sean necesarios para completar o reintentar la destrucción. Conservará el estado, el mutex y cualquier otro recurso necesario para permitir reintentos seguros.
- Si la liberación de algún recurso no puede completarse por una inconsistencia interna, devolverá `LOG_STATUS_INTERNAL_ERROR` y conservará el estado y los recursos necesarios para reintentar la operación.
- Si la destrucción del mutex devuelve `LOG_STATUS_PLATFORM_FAILURE`, LogCore conservará el Logger y su puntero, sin establecer el estado `DESTROYED` ni liberar la memoria que contiene el mutex. Platform deberá garantizar que, ante un fallo de destrucción, el mutex permanece inicializado y en un estado válido que permita reintentar la operación.
- Una llamada posterior a `logcore_logger_destroy()` podrá reintentar la destrucción del mutex, siempre que este continúe inicializado y válido.
- Una vez completada la destrucción de todos los `Sink`, del mutex y de los demás recursos internos, LogCore establecerá atómicamente el estado `DESTROYED`. Esta transición se realizará antes de liberar la memoria que contiene el Logger.
- Una vez completada la destrucción, `*logger` se establecerá en `NULL`. La función devolverá `LOG_STATUS_PLATFORM_FAILURE` si `had_file_close_failure` es `true`, independientemente de si el error de cierre ocurrió durante el intento actual o uno anterior. Devolverá `LOG_STATUS_OK` únicamente si la destrucción se completó correctamente y no se produjo ningún error al cerrar archivos durante ninguno de los intentos. La destrucción completada no será reintentable.
- La operación es síncrona: no retorna hasta completar la destrucción o determinar que existen recursos cuya liberación debe reintentarse.
- El consumidor no debe utilizar referencias al Logger ni a sus `Sink` después de completar la destrucción.

#### 5.3.2 Nombre, nivel y consultas del Logger

**Regla general para parámetros de salida**

Salvo que el contrato de una función establezca explícitamente otro comportamiento, los parámetros de salida se modificarán únicamente cuando la operación haya obtenido y determinado correctamente el resultado solicitado.

Si la operación finaliza durante las validaciones iniciales o no consigue acceder a las estructuras protegidas, los parámetros de salida permanecerán sin modificaciones.

Si la consulta se completa, pero posteriormente falla la liberación del mutex, el parámetro de salida podrá contener el resultado obtenido, aunque la función devuelva `LOG_STATUS_PLATFORM_FAILURE`.

**`logcore_logger_set_name()`**

- `logger` es obligatorio.
- Si `name` es `NULL`, elimina el nombre asociado al Logger.
- Si `name` es una cadena vacía, devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- Copia internamente el nombre proporcionado; no conserva el puntero recibido.
- Si se produce un error de asignación de memoria al copiar el nombre, devuelve `LOG_STATUS_OUT_OF_MEMORY` y conserva el nombre anterior sin modificaciones. La eliminación del nombre mediante `name == NULL` no requiere asignación de memoria.
- La modificación se sincroniza internamente con las operaciones concurrentes del Logger.
- No se establece un límite artificial para la longitud del nombre, más allá de los límites representables y los recursos disponibles.

**`logcore_logger_get_name()`**

- `logger` y `out_name` son obligatorios.
- Si el Logger no tiene nombre, establece `*out_name` en `NULL`.
- Si existe un nombre, devuelve una referencia constante a la cadena almacenada internamente.
- El consumidor no debe modificar ni liberar esa referencia.
- La referencia permanece válida mientras el nombre no sea modificado ni eliminado y el Logger no sea destruido.
- La operación sincroniza internamente el acceso a la estructura del Logger durante la consulta.
- El consumidor debe sincronizar externamente el acceso y el uso de la referencia frente a modificaciones del nombre o destrucción del Logger.

**`logcore_logger_copy_name()`**

- `logger` y `out_required_size` son obligatorios.
- `buffer` puede ser `NULL` únicamente cuando `buffer_size` es `0`.
- Copia el nombre al buffer proporcionado, incluyendo el terminador nulo.
- `*out_required_size` indica el tamaño necesario en bytes, incluyendo el terminador nulo.
- Si el Logger no tiene nombre, devuelve `LOG_STATUS_OK`, establece `*out_required_size` en `0` y no modifica el buffer.
- Si el buffer es insuficiente, devuelve `LOG_STATUS_BUFFER_TOO_SMALL`, informa el tamaño requerido y no modifica parcialmente el buffer.
- La operación realiza la consulta y la copia de forma sincronizada con las modificaciones concurrentes del nombre.

**`logcore_logger_set_level()`**

- `logger` es obligatorio.
- El nivel debe pertenecer al rango `LOG_LEVEL_TRACE` a `LOG_LEVEL_FATAL`.
- Un nivel inválido produce `LOG_STATUS_INVALID_ARGUMENT`.
- La actualización se realiza de forma sincronizada con las operaciones de logging.
- El cambio afecta únicamente a las operaciones de logging que observen la nueva configuración después de la actualización; no modifica registros que ya estén siendo procesados.

**`logcore_logger_get_level()`**

- `logger` y `out_level` son obligatorios.
- Devuelve el nivel configurado actualmente.
- La lectura se realiza de forma sincronizada con las modificaciones concurrentes del nivel.

**`logcore_logger_is_active()`**

- `logger` y `out_is_active` son obligatorios.
- Devuelve `true` cuando el Logger se encuentra en estado `ACTIVE`.
- Devuelve `false` cuando se encuentra en estado `DESTROYING`, `DESTROYED` o `FAULTED`, siempre que el objeto todavía exista.
- La consulta del estado se realizará mediante la abstracción atómica proporcionada por Platform, sin adquirir el mutex del Logger.
- El consumidor no debe invocar esta función utilizando un puntero que haya quedado inválido por la destrucción del Logger.

**`logcore_logger_get_sink_count()`**

- `logger` y `out_count` son obligatorios.
- Devuelve la cantidad de Sinks asociados al Logger en el momento de la consulta.
- La lectura se realiza de forma sincronizada y representa una instantánea del estado interno.

**`logcore_logger_get_sink()`**

- `logger` y `out_sink` son obligatorios.
- El índice es de base cero y sigue el orden de incorporación de los Sinks.
- Si el índice está fuera del rango disponible, devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- Devuelve una referencia constante al Sink asociado, sin transferir ownership.
- El consumidor no debe modificar ni liberar el objeto obtenido.
- La referencia no debe utilizarse después de destruir el Logger.
- El consumidor debe sincronizar externamente el acceso y el uso de la referencia frente a modificaciones concurrentes o destrucción del Logger.

**Comportamiento ante estados no operativos y errores de Platform**

Las operaciones de esta sección que requieran acceso a las estructuras protegidas del Logger utilizarán el procedimiento de admisión y sincronización definido en la sección 10.3.

- Si el Logger se encuentra en estado `DESTROYING` o `DESTROYED`, la operación devolverá `LOG_STATUS_NOT_APPLICABLE`.
- Si el Logger se encuentra en estado `FAULTED`, devolverá `LOG_STATUS_PLATFORM_FAILURE`.
- Si se produce un error de Platform durante la adquisición o espera de la puerta atómica de admisión o del mutex, devolverá `LOG_STATUS_PLATFORM_FAILURE`.
- Si falla la liberación del mutex, devolverá `LOG_STATUS_PLATFORM_FAILURE` y el Logger pasará al estado `FAULTED`, conforme a la sección 10.3.
- Un fallo de liberación del mutex no implica que la operación solicitada no haya producido efecto. Si la modificación o consulta ya se completó antes del fallo, no se garantiza su reversión.

Estas reglas no se aplican a `logcore_logger_is_active()`, que consulta el estado mediante operaciones atómicas sin adquirir el mutex del Logger.

#### 5.3.3 Incorporación de Sinks

**`logcore_logger_add_sink()`**

- `logger` y `sink` son parámetros obligatorios.
- Si `logger` o `sink` son `NULL`, devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- `*sink` debe identificar un objeto `Sink` válido, activo y cuya propiedad todavía pertenezca al consumidor.
- Si `*sink` es `NULL`, devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- El consumidor es responsable de proporcionar un puntero válido y de garantizar que no existan operaciones concurrentes sobre el `Sink` durante la incorporación.
- Un `Sink` cuya propiedad ya haya sido transferida a un Logger no puede incorporarse nuevamente ni compartirse entre distintos Logger. Estas condiciones producen `LOG_STATUS_NOT_APPLICABLE`.
- Si la operación devuelve `LOG_STATUS_OK`, la propiedad del `Sink` se transfiere al Logger y `*sink` se establece en `NULL`. Si se trata de un `CustomSink`, también se transfiere a LogCore el ownership de su `user_data`, cuando corresponda.
- La transferencia de ownership se realiza únicamente cuando la incorporación se completa correctamente.
- Si la operación falla antes de completar la incorporación, el consumidor conserva la propiedad del `Sink` y el valor de `*sink` permanece sin modificaciones.
- La incorporación se realiza al final de la secuencia de Sinks, conservando el orden de inserción.
- La operación debe ser atómica respecto de las operaciones concurrentes sobre el Logger. No debe existir una transferencia parcial de propiedad.
- Si no hay memoria disponible para completar la incorporación, se devuelve `LOG_STATUS_OUT_OF_MEMORY` y no se modifica el estado del Logger ni la propiedad del Sink.
- La operación utilizará el procedimiento de admisión y sincronización definido en la sección 10.3.
- Si el Logger se encuentra en estado `DESTROYING` o `DESTROYED`, devuelve `LOG_STATUS_NOT_APPLICABLE`.
- Si el Logger se encuentra en estado `FAULTED`, devuelve `LOG_STATUS_PLATFORM_FAILURE`.
- Si se produce un error de Platform durante la adquisición o espera de la puerta atómica de admisión o del mutex, devuelve `LOG_STATUS_PLATFORM_FAILURE`. En estos casos, no se modifica la incorporación ni se transfiere la propiedad del Sink.
- Si la incorporación se completa, pero falla posteriormente la liberación del mutex, devuelve `LOG_STATUS_PLATFORM_FAILURE`. La transferencia de ownership se considera completada, `*sink` permanece en `NULL` y el Logger pasa al estado `FAULTED`, conforme a la sección 10.3.

#### 5.3.4. Procesamiento del mensaje y distribución

Si `out_result` no es `NULL`, la función establecerá inicialmente `LOG_RESULT_NOT_EXECUTED` antes de realizar las validaciones. Si `out_result` es `NULL`, devolverá `LOG_STATUS_INVALID_ARGUMENT`.

Si `out_diagnostic` no es `NULL`, se validará la coherencia de su estructura. Si es válida, se reiniciarán `sink_errors_count`, `sink_errors_total` y `sink_errors_truncated` en `0`, `0` y `false`, respectivamente, antes de realizar las demás validaciones. Si es incoherente, la función devolverá `LOG_STATUS_INVALID_ARGUMENT` sin modificar su contenido.

La función devolverá `LOG_STATUS_INVALID_ARGUMENT` cuando `logger` o `format` sean `NULL`, o cuando `level` esté fuera del rango `LOG_LEVEL_TRACE` a `LOG_LEVEL_FATAL`. En estos casos, el procesamiento finalizará sin modificar `out_result`, que conservará su valor inicial `LOG_RESULT_NOT_EXECUTED`.

Una vez validados los argumentos, se iniciará el procedimiento de admisión definido en la sección 10.3 para obtener acceso exclusivo a las estructuras protegidas del Logger.

Si durante dicho procedimiento el Logger se encuentra en estado `DESTROYING` o `DESTROYED`, la función devolverá `LOG_STATUS_OK` y establecerá `LOG_RESULT_INVALID_STATE` en `out_result`. El procesamiento finalizará sin validar el formato, obtener el timestamp ni invocar callbacks.

Si durante dicho procedimiento el Logger se encuentra en estado `FAULTED`, la función devolverá `LOG_STATUS_PLATFORM_FAILURE` y establecerá `LOG_RESULT_PLATFORM_FAILURE` en `out_result`. No se accederá a las estructuras protegidas ni se invocarán callbacks.

Si se produce un error de Platform durante la adquisición o espera de la puerta atómica de admisión o durante la adquisición o espera del mutex, la función devolverá `LOG_STATUS_PLATFORM_FAILURE` y establecerá `LOG_RESULT_PLATFORM_FAILURE` en `out_result`. No se iniciará el procesamiento del mensaje ni se invocarán callbacks. El diagnóstico conservará los valores inicializados al comienzo de la operación, sin registrar errores de Sink.

Una vez adquirido el mutex, y antes de acceder a las estructuras protegidas, se comprobará nuevamente que el Logger continúa en estado `ACTIVE`.

Si esta condición no se cumple, se aplicará el resultado correspondiente al estado detectado: `DESTROYING` o `DESTROYED` producirán `LOG_STATUS_OK` y `LOG_RESULT_INVALID_STATE`; `FAULTED` producirá `LOG_STATUS_PLATFORM_FAILURE` y `LOG_RESULT_PLATFORM_FAILURE`.

En todos los casos se liberará el mutex siguiendo el procedimiento definido en la sección 10.3. Si la liberación falla, prevalecerá `LOG_STATUS_PLATFORM_FAILURE` y se establecerá `LOG_RESULT_PLATFORM_FAILURE` en `out_result`. El diagnóstico conservará los valores inicializados al comienzo de la operación, sin registrar errores de Sink.

Una vez validados los argumentos y comprobado que el Logger se encuentra en estado `ACTIVE`, se validará sintácticamente la cadena de formato.

Si el formato es inválido, la operación devolverá `LOG_STATUS_OK` y establecerá `LOG_RESULT_INVALID_FORMAT` en `out_result`.

A continuación, se comprobará si el Logger tiene Sinks incorporados. Si no tiene ninguno, la operación devolverá `LOG_STATUS_OK` y establecerá `LOG_RESULT_NO_SINKS` en `out_result`.

Si existen Sinks, se aplicará el nivel de filtrado del Logger. Si el mensaje resulta filtrado, la operación devolverá `LOG_STATUS_OK` y establecerá `LOG_RESULT_FILTERED` en `out_result`.

Si el Logger acepta el mensaje, se determinarán los Sinks aplicables según sus niveles individuales. Si ninguno resulta aplicable, la operación devolverá `LOG_STATUS_OK` y establecerá `LOG_RESULT_FILTERED` en `out_result`.

Los resultados `LOG_RESULT_NO_SINKS` y `LOG_RESULT_FILTERED` finalizarán el procesamiento sin obtener el timestamp, ejecutar `vsnprintf()` ni invocar callbacks.

Cuando exista al menos un Sink aplicable, LogCore formateará el mensaje mediante `vsnprintf()` y comprobará que su longitud se encuentre dentro de los límites admitidos. A continuación, obtendrá un único timestamp UTC para el registro y construirá el mensaje completo antes de iniciar su distribución.

Si `vsnprintf()` devuelve un valor negativo, la operación devolverá `LOG_STATUS_INTERNAL_ERROR` y establecerá `LOG_RESULT_INTERNAL_ERROR` en `out_result`. No se continuará con la preparación ni se distribuirá el registro.

Si la longitud del mensaje no puede representarse mediante `size_t`, o si alguna operación necesaria para calcular o reservar el espacio requerido produce overflow, la operación devolverá `LOG_STATUS_OK` y establecerá `LOG_RESULT_MESSAGE_TOO_LARGE` en out_result. No se distribuirán registros incompletos.

La falta de memoria para reservar un tamaño representable se informará mediante `LOG_STATUS_OUT_OF_MEMORY` y `LOG_RESULT_OUT_OF_MEMORY`.

Un retorno negativo de `vsnprintf()` se tratará conforme al contrato de error de formateo establecido anteriormente.

Si se produce un error de asignación de memoria durante la preparación del registro, la operación devolverá `LOG_STATUS_OUT_OF_MEMORY` y establecerá `LOG_RESULT_OUT_OF_MEMORY` en `out_result`. Se liberarán los recursos temporales adquiridos y no se distribuirá un registro incompleto.

Si se produce un error de plataforma durante la obtención o conversión del timestamp, la operación devolverá `LOG_STATUS_PLATFORM_FAILURE` y establecerá `LOG_RESULT_PLATFORM_FAILURE` en `out_result`. Se liberarán los recursos temporales adquiridos y no se iniciará la distribución.

Si LogCore detecta una inconsistencia interna que impida continuar de forma segura o completar la operación, esta finalizará con `LOG_STATUS_INTERNAL_ERROR` y establecerá `LOG_RESULT_INTERNAL_ERROR` en `out_result`. Se liberarán los recursos temporales adquiridos.

Si durante la distribución se detecta que un Sink no se encuentra en estado `ACTIVE`, se registrará `LOG_SINK_ERROR_INVALID_STATE` en `out_diagnostic`, cuando se haya proporcionado. Este diagnóstico se registrará como máximo una vez para ese Sink durante la operación. La inconsistencia producirá `LOG_STATUS_INTERNAL_ERROR` y `LOG_RESULT_INTERNAL_ERROR`. Si la distribución ya hubiera comenzado, algunos Sinks podrían haber recibido el registro. No se continuará con los Sinks restantes cuando hacerlo no sea seguro.

La distribución se realizará secuencialmente, respetando el orden de incorporación de los Sinks al Logger.

Para cada Sink aplicable:

- Se invocará la operación de escritura.
- Si la escritura finaliza correctamente y el Sink dispone de una operación de flush, se invocará dicha operación.
- Si la escritura falla, no se invocará el flush de ese mismo Sink.
- Si falla la escritura o el flush, se registrará el error en `out_diagnostic`, cuando se haya proporcionado, y se continuará con los siguientes Sinks aplicables.

Los errores de escritura o flush informados por los Sinks producirán `LOG_STATUS_OK` y establecerán `LOG_RESULT_SINK_FAILURE` en `out_result`. Los estados devueltos por los callbacks de un `CustomSink`, incluido `LOG_STATUS_PLATFORM_FAILURE`, se considerarán fallos del Sink, según lo establecido en la sección 5.5.

Si durante las operaciones internas de LogCore se produce un error de plataforma que impida continuar correctamente la distribución, esta se interrumpirá inmediatamente. No se invocarán los callbacks de los Sinks restantes. La operación devolverá `LOG_STATUS_PLATFORM_FAILURE` y establecerá `LOG_RESULT_PLATFORM_FAILURE` en `out_result`, que tendrá prioridad sobre `LOG_RESULT_SINK_FAILURE`. Se conservarán los resultados de los Sinks procesados previamente y los errores registrados en `out_diagnostic`.

Los errores de infraestructura interna de los Sinks integrados que impidan completar de forma segura una operación, incluidos los fallos de sus mecanismos internos de sincronización, se tratarán como errores de plataforma y producirán `LOG_STATUS_PLATFORM_FAILURE` y `LOG_RESULT_PLATFORM_FAILURE`. Estos errores no se considerarán fallos ordinarios de escritura o flush.

Esta distinción no se aplica a los estados devueltos por los callbacks de un `CustomSink`, que siempre se tratarán como fallos del Sink conforme al contrato de la sección 5.5.

Una vez iniciada la distribución, se intentará procesar todos los Sinks aplicables, incluso cuando alguno haya sufrido un fallo de escritura o flush. Esta regla no se aplica cuando se detecta una inconsistencia interna que impide continuar de forma segura ni cuando se produce un error interno de plataforma que impide continuar correctamente la distribución.

El nivel `LOG_LEVEL_FATAL` no provocará la terminación del proceso ni alterará el comportamiento de distribución.

La operación no modificará la configuración del Logger ni los niveles de los Sinks.

**Liberación del mutex**

Una vez adquirido el mutex, LogCore deberá intentar liberarlo al finalizar la operación, independientemente del resultado del procesamiento.

Si la liberación falla, la operación devolverá `LOG_STATUS_PLATFORM_FAILURE` y establecerá `LOG_RESULT_PLATFORM_FAILURE` en `out_result`, con prioridad sobre cualquier resultado anterior. El Logger pasará al estado `FAULTED` mediante una actualización atómica independiente del mutex afectado.

Se conservarán los resultados y diagnósticos de los Sinks procesados previamente. No se realizarán nuevos accesos a las estructuras protegidas ni se invocarán callbacks adicionales.

#### 5.3.5 Registro simplificado

**`logcore_logger_log_simple()`**

Proporciona una interfaz simplificada para registrar mensajes sin exponer los resultados detallados del procesamiento ni los diagnósticos de los Sinks.

- `logger` y `format` son obligatorios. Si alguno es `NULL`, devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- `level` debe pertenecer al rango `LOG_LEVEL_TRACE` a `LOG_LEVEL_FATAL`. Un nivel inválido produce `LOG_STATUS_INVALID_ARGUMENT`.
- Recibe la cadena de formato y los argumentos adicionales mediante una lista variádica, siguiendo las mismas reglas de formato que `logcore_logger_log()`.
- Aplica las mismas validaciones, reglas de filtrado, preparación del mensaje, distribución y sincronización establecidas en la sección 5.3.4.
- Devuelve el mismo `LogStatus` que correspondería a la operación equivalente realizada mediante `logcore_logger_log()`, sin solicitar un diagnóstico.
- Internamente utiliza una variable local de tipo `LogResult` para recibir el resultado del procesamiento. No proporciona un `LogDiagnostic`.
- Los resultados detallados del procesamiento y los diagnósticos de los Sinks no se exponen al consumidor mediante esta función.
- Un resultado de procesamiento que normalmente se informa mediante `LOG_RESULT_SINK_FAILURE`, `LOG_RESULT_FILTERED` o cualquier otro `LogResult` compatible con `LOG_STATUS_OK` no modifica el valor de retorno de esta función.
- La función no implementará una lógica de procesamiento independiente. Compartirá con `logcore_logger_log()` los mecanismos internos de validación, formateo, sincronización y distribución.

La implementación deberá permitir que ambas funciones utilicen una rutina interna común basada en `va_list`, sin intentar reenviar directamente los argumentos variádicos de una función a otra.

### 5.4 API Sink

```c
LogStatus logcore_sink_get_type(
    const Sink *sink,
    LogSinkType *out_type
);

LogStatus logcore_sink_get_id(
    const Sink *sink,
    uint64_t *out_id
);

LogStatus logcore_sink_is_active(
    const Sink *sink,
    bool *out_is_active
);

LogStatus logcore_sink_set_level(
    Sink *sink,
    LogLevel level
);

LogStatus logcore_sink_get_level(
    const Sink *sink,
    LogLevel *out_level
);

LogStatus logcore_console_sink_destroy(Sink **sink);

LogStatus logcore_file_sink_destroy(Sink **sink);

LogStatus logcore_custom_sink_destroy(Sink **sink);
```

El nivel predeterminado de un `Sink` será `LOG_LEVEL_TRACE`.

El consumidor podrá consultar y modificar el nivel del `Sink` mientras conserve su ownership.

Una vez transferido el ownership al `Logger`, el nivel del `Sink` permanecerá inmutable y el consumidor no podrá modificarlo ni destruirlo directamente. Las operaciones de consulta seguirán disponibles mientras el objeto permanezca válido.

El tipo y el identificador del `Sink` serán inmutables durante su ciclo de vida. El identificador será único y no se reutilizará durante la ejecución del proceso.

#### 5.4.1 Contratos de las operaciones

- Los parámetros de salida obligatorios no podrán ser `NULL`. Cuando corresponda, se inicializarán con valores seguros antes de realizar otras validaciones.
- `logcore_sink_get_type()` devuelve el tipo inmutable del `Sink`.
- `logcore_sink_get_id()` devuelve el identificador único asignado durante su creación.
- `logcore_sink_is_active()` devuelve `true` si el `Sink` está en estado `ACTIVE` y `false` si está en estado `DESTROYING` o `DESTROYED`, siempre que el objeto todavía exista.
- `logcore_sink_get_level()` devuelve el nivel de filtrado actual. Puede utilizarse tanto antes como después de transferir el ownership.
- `logcore_sink_set_level()` solo puede utilizarse mientras el consumidor conserve el ownership del `Sink` y este se encuentre en estado `ACTIVE`. Después de transferir el ownership a un `Logger`, o si el `Sink` ya no está activo, la operación devuelve `LOG_STATUS_NOT_APPLICABLE` y no modifica su configuración.
- Las operaciones de consulta sincronizan el acceso a los datos internos correspondientes cuando sea necesario.
- El consumidor es responsable de garantizar que no existan operaciones concurrentes sobre el `Sink` durante la transferencia de ownership a un Logger.
- Las funciones de destrucción requieren un puntero externo válido. Si el puntero externo es `NULL`, devuelven `LOG_STATUS_INVALID_ARGUMENT`.
- Si `*sink` es `NULL`, las funciones de destrucción devuelven `LOG_STATUS_OK` sin realizar ninguna operación.
- Cada función de destrucción acepta exclusivamente el tipo de `Sink` correspondiente. Si el tipo no coincide, devuelve `LOG_STATUS_INVALID_ARGUMENT` sin modificar el puntero. Si el ownership fue transferido a un `Logger`, devuelve `LOG_STATUS_NOT_APPLICABLE`, también sin modificar el puntero.
- Cuando la destrucción se completa, el objeto se libera y `*sink` se establece en `NULL`, independientemente de que el resultado informado sea `LOG_STATUS_OK` o `LOG_STATUS_PLATFORM_FAILURE`.
- Si se detecta una inconsistencia interna que impida completar la destrucción de forma segura, la función devolverá `LOG_STATUS_INTERNAL_ERROR` y liberará únicamente los recursos cuya liberación sea segura. `*sink` permanecerá sin modificaciones mientras el objeto siga siendo válido.
- Si la destrucción devuelve `LOG_STATUS_INTERNAL_ERROR`, el `Sink` permanecerá en un estado interno coherente que permita reintentar la operación. Una llamada posterior a la función de destrucción correspondiente podrá continuar la liberación de los recursos pendientes.
- En el caso de `FileSink`, el resultado del cierre del archivo se conservará internamente mientras la destrucción permanezca incompleta. El cierre se intentará una sola vez y no se repetirá durante los reintentos.
- Si el cierre del archivo falla, pero pueden liberarse todos los recursos asociados, incluida la reserva de la ruta normalizada, la destrucción se considerará completada. La función devolverá `LOG_STATUS_PLATFORM_FAILURE`, liberará el objeto y establecerá `*sink` en `NULL`.
- Si no puede liberarse de forma segura la reserva de la ruta normalizada, la destrucción permanecerá incompleta y devolverá `LOG_STATUS_INTERNAL_ERROR`. El objeto y la reserva deberán conservarse en un estado coherente que permita reintentar la operación. Si el cierre del archivo ya se había intentado y había fallado, ese resultado deberá conservarse. Cuando un intento posterior complete la liberación de los recursos pendientes, la función devolverá `LOG_STATUS_PLATFORM_FAILURE`, liberará el objeto y establecerá `*sink` en `NULL`.
- El consumidor es responsable de garantizar que no existan operaciones concurrentes sobre el objeto durante su destrucción y de no utilizar referencias después de que el objeto haya sido liberado.

### 5.5 API CustomSink

```c
typedef LogStatus (*LogSinkWriteFn)(
    void *user_data,
    const char *record,
    size_t record_size
);

typedef LogStatus (*LogSinkFlushFn)(
    void *user_data
);

typedef void (*LogSinkDestroyFn)(
    void *user_data
);

LogStatus logcore_custom_sink_create(
    LogSinkWriteFn write,
    LogSinkFlushFn flush,
    LogSinkDestroyFn destroy,
    void *user_data,
    Sink **out_sink
);
```

`write` y `out_sink` son obligatorios. `flush`, `destroy` y `user_data` son opcionales.

`out_sink` se establecerá en `NULL` antes de realizar las validaciones.

La función devolverá `LOG_STATUS_INVALID_ARGUMENT` si `write` o `out_sink` son `NULL`. Si se produce un error de asignación de memoria, devolverá `LOG_STATUS_OUT_OF_MEMORY`. Si falla la inicialización de algún recurso de plataforma necesario, devolverá `LOG_STATUS_PLATFORM_FAILURE`. Si se detecta una inconsistencia interna que impida completar la creación de forma segura, devolverá `LOG_STATUS_INTERNAL_ERROR`.

Ante cualquier fallo, `*out_sink` permanecerá en `NULL` y el ownership de `user_data` permanecerá en el consumidor.

La creación exitosa de un `CustomSink` no transfiere el ownership de `user_data` a LogCore. El consumidor conserva su propiedad hasta que la incorporación del `Sink` a un `Logger` finaliza correctamente mediante `logcore_logger_add_sink()`.

Si se proporciona el callback `destroy`, el ownership de `user_data` se transfiere a LogCore al completarse correctamente dicha incorporación. Si no se proporciona, el consumidor conserva el ownership de `user_data` durante toda la vida del `CustomSink` y es responsable de garantizar su validez.

Si la creación falla, el consumidor conserva el ownership de `user_data` y el callback `destroy` no se ejecuta.

El callback `write` recibe el registro completo, ya formateado y terminado en NUL. `record_size` indica su longitud en bytes, sin incluir el terminador.

El puntero `record` solo es válido durante la ejecución del callback. El consumidor deberá copiar su contenido si necesita conservarlo.

El callback `flush` se ejecuta únicamente cuando `write` devuelve `LOG_STATUS_OK`. Si no se proporciona, el vaciado se considera exitoso.

Cualquier retorno distinto de `LOG_STATUS_OK` de los callbacks `write` o `flush` se considera un fallo del Sink y contribuye al resultado `LOG_RESULT_SINK_FAILURE`, incluso cuando el callback devuelve `LOG_STATUS_PLATFORM_FAILURE`.

LogCore conservará el estado original en `LogSinkError.callback_status` y no lo interpretará como un error de plataforma propio.

El callback `destroy` se ejecuta durante la destrucción del `Sink`, después de finalizar las operaciones pendientes y únicamente si fue proporcionado y el ownership de `user_data` fue transferido a LogCore.

El callback es responsable de liberar los recursos asociados a `user_data`. Si el `Sink` se destruye antes de ser incorporado a un `Logger`, el callback no se ejecuta.

El callback `destroy` se ejecutará como máximo una vez. LogCore deberá registrar internamente su ejecución para evitar invocaciones repetidas si la destrucción del `Sink` queda incompleta y requiere reintento.

La ejecución del callback `destroy` se considera completada independientemente de que posteriormente falle alguna otra etapa de la destrucción del `Sink`.

Se permite que `user_data` sea `NULL`.

#### 5.5.1 Concurrencia y restricciones de los callbacks

- Los callbacks `write` y `flush` de una misma instancia de `CustomSink` se ejecutan de manera serializada. No pueden ejecutarse simultáneamente.
- Los callbacks de distintos Sinks pertenecientes al mismo `Logger` se invocan secuencialmente, respetando el orden de distribución establecido por el `Logger`.
- Los callbacks `write` y `flush` se ejecutan mientras el mutex del `Logger` propietario permanece adquirido, según lo establecido en la sección 9.1.
- El callback `destroy` se ejecuta durante el proceso de destrucción del `Sink` y no requiere que el mutex del `Logger` propietario esté adquirido.
- Los callbacks no deben invocar operaciones de registro sobre ningún `Logger`.
- Los callbacks no deben destruir ningún `Logger` ni intentar destruir directamente el `Sink` cuyo callback se está ejecutando.
- Los callbacks no deben invocar, directa ni indirectamente, operaciones sobre el `Logger` propietario que requieran adquirir nuevamente su mutex. Esto incluye las operaciones de consulta sincronizada, como `logcore_logger_get_sink_count()`.
- El incumplimiento de estas restricciones puede provocar deadlocks o accesos inválidos y constituye comportamiento indefinido.
- LogCore no mantendrá bloqueos globales ni bloqueos compartidos entre distintas instancias mientras ejecute callbacks.

### 5.6 API ConsoleSink

```c
LogStatus logcore_console_sink_create(
    Sink **out_sink
);
```

`out_sink` es obligatorio y se establecerá en `NULL` antes de realizar las validaciones.

La función devolverá `LOG_STATUS_INVALID_ARGUMENT` si `out_sink` es `NULL`. Si se produce un error de asignación de memoria, devolverá `LOG_STATUS_OUT_OF_MEMORY`. Si falla la inicialización de algún recurso de plataforma necesario, incluido el mecanismo de sincronización global compartido por las instancias de `ConsoleSink`, devolverá `LOG_STATUS_PLATFORM_FAILURE`. Si se detecta una inconsistencia interna que impida completar la creación de forma segura, devolverá `LOG_STATUS_INTERNAL_ERROR`.

Ante cualquier fallo, `*out_sink` permanecerá en `NULL` y no se transferirá ningún recurso al consumidor.

El `ConsoleSink` solo se publica cuando se encuentra completamente inicializado.

Todos los registros de nivel `TRACE`, `DEBUG` e `INFO` se escriben en `stdout`.

Todos los registros de nivel `WARN`, `ERROR` y `FATAL` se escriben en `stderr`.

Cada registro se escribe como una unidad completa, utilizando la longitud explícita del registro. No se incluirá el terminador NUL en los bytes escritos.

Si la escritura finaliza correctamente, se ejecuta `fflush()` sobre el flujo correspondiente antes de liberar el mecanismo de sincronización.

Si una escritura falla o resulta incompleta, no se ejecuta `fflush()` para ese registro. LogCore no realiza reintentos automáticos ni intenta completar escrituras parciales.

Los errores ordinarios de escritura y vaciado se informan al `Logger` como fallos del Sink y contribuyen a `LOG_RESULT_SINK_FAILURE`. Estos fallos no impiden que el `Logger` continúe procesando los demás Sinks aplicables.

Todas las instancias de `ConsoleSink` comparten un mecanismo interno de sincronización de plataforma. Este mecanismo serializa conjuntamente la escritura y el vaciado de cada registro, evitando intercalaciones entre escrituras realizadas por instancias de `ConsoleSink` de LogCore.

Los fallos al adquirir, esperar o liberar este mecanismo de sincronización se consideran errores de plataforma y se informan como `LOG_STATUS_PLATFORM_FAILURE`, no como fallos ordinarios del Sink. Ante estos errores, LogCore no realizará nuevas operaciones sobre el flujo afectado durante esa operación de logging.

No se garantiza la sincronización con escrituras realizadas directamente por otros componentes del proceso, ni con procesos externos.

LogCore no es propietario de `stdout` ni de `stderr`. No cerrará estos flujos ni modificará su configuración global.

### 5.7 API FileSink

La API FileSink permite crear un `Sink` que escribe los registros en un archivo.

#### 5.7.1 Creación

```c
LogStatus logcore_file_sink_create(
    const char *path,
    bool append,
    Sink **out_sink
);
```

**Parámetros:**

- `path`: ruta del archivo de destino. Es obligatorio y no puede ser una cadena vacía.
- `append`: determina si el archivo conserva su contenido existente (`true`) o se trunca durante la creación (`false`).
- `out_sink`: puntero obligatorio donde se almacena el `Sink` creado.

**Contrato:**

- Si `out_sink` es `NULL`, devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- Si `out_sink` no es `NULL`, establece inicialmente `*out_sink = NULL`.
- Si `path` es `NULL` o está vacío, devuelve `LOG_STATUS_INVALID_ARGUMENT`.
- Si falla una reserva de memoria, devuelve `LOG_STATUS_OUT_OF_MEMORY`.
- Si falla una operación del sistema operativo necesaria para resolver la ruta o abrir el archivo, devuelve `LOG_STATUS_PLATFORM_FAILURE`.
- Los fallos de inicialización de los mecanismos de sincronización o de la infraestructura global necesaria para administrar las reservas de rutas se informan como `LOG_STATUS_PLATFORM_FAILURE`.
- Si se detecta una inconsistencia interna, devuelve `LOG_STATUS_INTERNAL_ERROR`.
- Si la ruta normalizada ya está reservada por otro `FileSink`, devuelve `LOG_STATUS_NOT_APPLICABLE`. Esta condición no modifica el archivo ni altera la reserva existente.

La creación sigue este orden lógico:

1. Validar los argumentos.
2. Resolver y normalizar la ruta del archivo.
3. Preparar las estructuras internas y los recursos de memoria y sincronización necesarios.
4. Reservar atómicamente la ruta normalizada.
5. Abrir el archivo según el valor de `append`.
6. Publicar el `Sink` mediante `*out_sink` una vez completada la creación.

La reserva de la ruta debe realizarse antes de abrir el archivo. En particular, cuando `append` es `false`, nunca debe truncarse un archivo antes de comprobar que la ruta pudo reservarse correctamente.

La operación de reserva debe ser atómica respecto de todas las creaciones y destrucciones de `FileSink`. La comprobación de disponibilidad y la incorporación de la ruta al registro global deben constituir una única operación sincronizada.

La detección de una ruta ya reservada no constituye un error de plataforma ni una inconsistencia interna: devuelve `LOG_STATUS_NOT_APPLICABLE`.

Si la ruta ya está reservada, la función no debe abrir ni modificar el archivo.

Si cualquier operación posterior a la reserva falla, la función debe liberar la reserva y los recursos adquiridos. En cualquier caso de creación fallida, `*out_sink` permanece en `NULL`.

El archivo se abre durante la creación del `FileSink`, no durante la primera escritura.

La ruta se copia internamente. Las modificaciones posteriores de la cadena proporcionada por el llamador no afectan al `FileSink`.

Las rutas relativas se interpretan respecto del directorio de trabajo actual en el momento de la creación.

La ruta se normaliza léxicamente y se almacena como una ruta absoluta. La normalización resuelve los componentes `.` y `..` y unifica los separadores según las reglas de la plataforma.

La comparación de rutas normalizadas es sensible a mayúsculas y minúsculas y no aplica normalización Unicode.

En Windows, la comparación de rutas normalizadas también será sensible a mayúsculas y minúsculas, aunque el sistema de archivos normalmente no distinga entre ellas. Por lo tanto, distintas rutas normalizadas podrán identificar el mismo archivo físico. En esos casos, LogCore no garantizará exclusividad ni sincronización entre los FileSink involucrados.

La normalización no resuelve enlaces simbólicos ni enlaces duros. Por lo tanto, la exclusividad se garantiza únicamente para rutas que producen la misma cadena normalizada, no para todas las rutas que pudieran identificar físicamente el mismo archivo.

No se crean directorios ni se modifican permisos. Si el directorio no existe o el archivo no puede abrirse, la función devuelve `LOG_STATUS_PLATFORM_FAILURE`.

No pueden coexistir dos instancias de `FileSink` asociadas a la misma ruta normalizada, incluso si pertenecen a distintos `Logger`.

La reserva de la ruta se realiza de forma sincronizada y permanece vigente durante toda la vida del `FileSink`. Se libera cuando su destrucción se considera completada.

El archivo se abrirá en modo binario para evitar conversiones automáticas de bytes dependientes de la plataforma.

- Cuando `append` sea `true`, se utilizará el modo de apertura equivalente a `"ab"`.
- Cuando `append` sea `false`, se utilizará el modo de apertura equivalente a `"wb"`.

El contenido escrito respetará el formato de registro definido en RF-009 y las reglas de escape establecidas en RF-010.

#### 5.7.2 Escritura

Cada instancia de `FileSink` mantiene su propio mecanismo de sincronización para las operaciones sobre el archivo.

Cada registro se escribe como una unidad completa respecto de las operaciones concurrentes realizadas a través de esa misma instancia. El bloqueo debe abarcar la escritura completa del registro y la ejecución de su correspondiente operación de `fflush`. Ninguna otra operación de escritura sobre la misma instancia podrá intercalarse durante ese intervalo.

La escritura debe procesar exactamente `record_size` bytes. No debe depender de un terminador NUL ni interpretar el contenido del registro como una cadena de texto.

Una escritura exitosa debe ir seguida de una operación de `fflush`.

No se realiza `fsync` ni se garantiza la persistencia física inmediata de los datos en el dispositivo de almacenamiento.

Si una escritura falla o resulta incompleta, no se ejecuta `fflush` para ese registro. La operación no se reintenta, ni siquiera para escribir el fragmento restante, y el archivo no se vuelve a abrir automáticamente.

El contenido parcial que pudiera haberse escrito no se elimina ni se intenta reparar. Los registros posteriores podrán procesarse normalmente, sin garantía de que el archivo conserve registros completos después del fallo.

Los errores de escritura o de `fflush` se informan como fallos del `Sink`, conforme al contrato general de procesamiento y distribución de registros. Estos fallos no provocan por sí mismos que el `Logger` pase al estado `FAULTED`.

El mecanismo de sincronización debe liberarse incluso cuando falle la escritura o el `fflush`. Si se produce un fallo en la infraestructura de sincronización que impide completar de forma segura la operación o liberar el bloqueo, se informa `LOG_STATUS_PLATFORM_FAILURE`, conforme al contrato de Platform Layer.

La sincronización de una instancia no garantiza exclusividad frente a modificaciones realizadas externamente al `FileSink`, ya sea mediante otras instancias del proceso, otros procesos o mecanismos del sistema operativo.

#### 5.7.3 Destrucción

La destrucción cierra el archivo y libera los recursos asociados al `FileSink`, incluida la reserva de la ruta normalizada.

El cierre del archivo se intentará una sola vez. Si falla, el resultado se conservará mientras existan recursos pendientes de liberación. Una vez liberados todos los recursos, la destrucción se considerará completada y devolverá `LOG_STATUS_PLATFORM_FAILURE`. No se realizará un nuevo intento de cierre ni se generará un diagnóstico adicional.

Si no puede liberarse de forma segura la reserva de la ruta normalizada, la destrucción permanecerá incompleta y devolverá `LOG_STATUS_INTERNAL_ERROR`. El objeto y la reserva deberán conservarse en un estado coherente que permita reintentar la operación. En los reintentos se continuará con la liberación de los recursos pendientes, sin repetir el cierre del archivo. Si el cierre había fallado, ese resultado se conservará y se informará cuando la destrucción finalmente se complete.

### 5.8 API Macros

LogCore proporciona seis macros públicas para simplificar el registro de mensajes según su nivel de severidad:

```c
LOGCORE_TRACE(logger, ...);
LOGCORE_DEBUG(logger, ...);
LOGCORE_INFO(logger, ...);
LOGCORE_WARN(logger, ...);
LOGCORE_ERROR(logger, ...);
LOGCORE_FATAL(logger, ...);
```

Cada macro recibe un `Logger` y una lista variádica que contiene obligatoriamente la cadena de formato y, opcionalmente, los argumentos adicionales requeridos por dicha cadena.

Cada macro delega el procesamiento del mensaje en `logcore_logger_log_simple()`, utilizando el nivel de severidad asociado a su nombre.

Las macros habilitadas devuelven el mismo `LogStatus` que devuelve `logcore_logger_log_simple()`.

Cada argumento proporcionado, incluido `logger`, se evalúa como máximo una vez cuando la macro está habilitada. El orden de evaluación de los argumentos sigue las reglas del lenguaje C y no está garantizado.

Cada macro podrá deshabilitarse individualmente mediante la definición de su correspondiente símbolo de compilación:

- `LOGCORE_DISABLE_TRACE`
- `LOGCORE_DISABLE_DEBUG`
- `LOGCORE_DISABLE_INFO`
- `LOGCORE_DISABLE_WARN`
- `LOGCORE_DISABLE_ERROR`
- `LOGCORE_DISABLE_FATAL`

Cada símbolo deshabilita exclusivamente la macro asociada a su nivel de severidad. La deshabilitación depende de que el símbolo esté definido, independientemente de su valor.

Cuando una macro está deshabilitada:

- No se evalúa ninguno de sus argumentos, incluido `logger`, la cadena de formato y los argumentos variádicos.
- No se invoca `logcore_logger_log_simple()`.
- La macro devuelve `LOG_STATUS_OK`.

Las macros son mecanismos de preprocesador y no representan símbolos exportados por la biblioteca.

La configuración de deshabilitación se aplica durante la compilación del código consumidor que utiliza las macros.

La función `logcore_logger_log()` continúa siendo la API principal para el registro de mensajes cuando se requiere obtener el resultado del procesamiento y los diagnósticos asociados mediante sus parámetros de salida.

La función `logcore_logger_log_simple()` proporciona una interfaz simplificada para el registro de mensajes cuando no se necesitan esos resultados adicionales.

```c
#ifdef LOGCORE_DISABLE_TRACE
#define LOGCORE_TRACE(logger, ...) (LOG_STATUS_OK)
#else
#define LOGCORE_TRACE(logger, ...) \
    logcore_logger_log_simple((logger), LOG_LEVEL_TRACE, __VA_ARGS__)
#endif

#ifdef LOGCORE_DISABLE_DEBUG
#define LOGCORE_DEBUG(logger, ...) (LOG_STATUS_OK)
#else
#define LOGCORE_DEBUG(logger, ...) \
    logcore_logger_log_simple((logger), LOG_LEVEL_DEBUG, __VA_ARGS__)
#endif

#ifdef LOGCORE_DISABLE_INFO
#define LOGCORE_INFO(logger, ...) (LOG_STATUS_OK)
#else
#define LOGCORE_INFO(logger, ...) \
    logcore_logger_log_simple((logger), LOG_LEVEL_INFO, __VA_ARGS__)
#endif

#ifdef LOGCORE_DISABLE_WARN
#define LOGCORE_WARN(logger, ...) (LOG_STATUS_OK)
#else
#define LOGCORE_WARN(logger, ...) \
    logcore_logger_log_simple((logger), LOG_LEVEL_WARN, __VA_ARGS__)
#endif

#ifdef LOGCORE_DISABLE_ERROR
#define LOGCORE_ERROR(logger, ...) (LOG_STATUS_OK)
#else
#define LOGCORE_ERROR(logger, ...) \
    logcore_logger_log_simple((logger), LOG_LEVEL_ERROR, __VA_ARGS__)
#endif

#ifdef LOGCORE_DISABLE_FATAL
#define LOGCORE_FATAL(logger, ...) (LOG_STATUS_OK)
#else
#define LOGCORE_FATAL(logger, ...) \
    logcore_logger_log_simple((logger), LOG_LEVEL_FATAL, __VA_ARGS__)
#endif
```

Este patrón utiliza macros variádicas estándar de C99 y compatibles con C++11. No requiere extensiones del preprocesador.

## 6. Ownership y ciclo de vida

### 6.1 Logger

El `Logger` administra:

- Su estructura interna.
- La copia de su nombre.
- Los `Sink` incorporados exitosamente.
- Los recursos internos de sincronización.
- Los recursos asociados a los `Sink` cuya administración haya asumido conforme a sus contratos.

El `Logger` no adquiere ownership de objetos de aplicación ajenos a los `Sink`, salvo aquellos recursos cuyo ownership se transfiera explícitamente mediante los contratos de la API.

### 6.2 Sink

Un `Sink` recién creado pertenece al consumidor.

La incorporación exitosa mediante `logcore_logger_add_sink()` transfiere el ownership del `Sink` al `Logger`.

Si la incorporación falla:

- El consumidor conserva el ownership.
- El consumidor conserva la responsabilidad de destruir el `Sink`.
- No se produce ninguna transferencia parcial de ownership.

La transferencia será atómica respecto del resultado de la operación.

Un `Sink` no podrá pertenecer a más de un `Logger`.

Un `Sink` duplicado será rechazado.

Una vez transferido, el consumidor no podrá destruir ni modificar el `Sink` directamente. Su ciclo de vida quedará bajo la administración del `Logger`.

### 6.3 CustomSink context

La creación de un `CustomSink` no transfiere el ownership de `user_data`.

El consumidor conserva su propiedad y responsabilidad hasta que la incorporación del `CustomSink` a un `Logger` finaliza exitosamente mediante `logcore_logger_add_sink()`.

Si se proporciona el callback `destroy`, una vez completada la incorporación:

- LogCore asume el ownership de `user_data`.
- El callback `destroy` será responsable de liberar los recursos asociados al contexto.
- LogCore invocará `destroy(user_data)` durante la destrucción del `CustomSink`, conforme al contrato de la sección 5.5.

Si no se proporciona el callback `destroy`, el consumidor conserva el ownership de `user_data` durante toda la vida del `CustomSink` y es responsable de garantizar su validez. LogCore no realizará ninguna liberación específica del contexto.

Si el `CustomSink` se destruye antes de transferir su ownership a un `Logger`, LogCore no invocará el callback `destroy` y el consumidor conservará el ownership de `user_data`.

### 6.4 Estado de ownership

El ownership del `Sink` seguirá estas transiciones:

`CONSUMER_OWNED → LOGGER_OWNED`

El ownership de `user_data` de un `CustomSink` seguirá estas reglas:

- Si se proporciona el callback `destroy`, la incorporación exitosa del `Sink` transferirá el ownership de `CONSUMER_OWNED` a `LOGCORE_OWNED`.
- Si no se proporciona el callback `destroy`, el ownership permanecerá en `CONSUMER_OWNED` durante toda la vida del `CustomSink`.

No existirá una transición inversa de ownership en el MVP.

La destrucción de un objeto finalizará su ciclo de vida y no constituirá una transferencia de ownership.

## 7. Resultados de logging

La API utiliza dos mecanismos complementarios para informar el resultado de una operación de logging:

- `LogStatus` indica si la operación pudo ejecutarse correctamente desde el punto de vista de la API.
- `LogResult` describe el resultado del procesamiento del mensaje.

Un `LOG_STATUS_OK` no implica necesariamente que el mensaje haya sido escrito. La operación puede haberse ejecutado correctamente y, aun así, el mensaje no haberse procesado o distribuido.

### 7.1 Resultados disponibles

`LogResult` podrá asumir los siguientes valores:

| Resultado | Significado |
|---|---|
| `LOG_RESULT_NOT_EXECUTED` | La operación no llegó a procesar el mensaje. Es el valor inicial de `out_result`. |
| `LOG_RESULT_OK` | El mensaje fue distribuido correctamente a todos los Sinks aplicables. |
| `LOG_RESULT_NO_SINKS` | El Logger no tiene Sinks asociados. |
| `LOG_RESULT_INVALID_FORMAT` | El formato del mensaje no cumple las reglas de formato establecidas por la API. |
| `LOG_RESULT_MESSAGE_TOO_LARGE` | La longitud o el tamaño requerido no pudo representarse de forma segura mediante los tipos utilizados o produjo overflow en un cálculo de tamaño. |
| `LOG_RESULT_OUT_OF_MEMORY` | No fue posible completar la preparación del mensaje por falta de memoria. |
| `LOG_RESULT_SINK_FAILURE` | Uno o más Sinks aplicables fallaron durante la escritura o el flush. |
| `LOG_RESULT_PLATFORM_FAILURE` | Se produjo un error de plataforma que impidió completar correctamente la operación. |
| `LOG_RESULT_INVALID_STATE` | El Logger se encontraba en estado `DESTROYING` o `DESTROYED` al intentar procesar el mensaje. |
| `LOG_RESULT_FILTERED` | El Logger o todos los Sinks aplicables filtraron el mensaje. |
| `LOG_RESULT_INTERNAL_ERROR` | Se produjo un error durante el procesamiento interno del mensaje que impidió completarlo de forma segura. |

### 7.2 Condiciones de resultado

Los resultados se establecerán según las condiciones definidas en el contrato de `logcore_logger_log()`:

- `LOG_RESULT_NOT_EXECUTED` será el valor inicial de `out_result` y se conservará cuando la operación finalice durante las validaciones iniciales de argumentos, antes de iniciar el procesamiento del mensaje, o cuando ocurra otro error que impida establecer un resultado de procesamiento.
- `LOG_RESULT_INVALID_STATE` se establecerá cuando el Logger se encuentre en estado `DESTROYING` o `DESTROYED` al intentar procesar el mensaje. Si se encuentra en estado `FAULTED`, se establecerá `LOG_RESULT_PLATFORM_FAILURE`.
- `LOG_RESULT_INVALID_FORMAT` se establecerá cuando el formato no cumpla las reglas de formato establecidas por la API.
- `LOG_RESULT_NO_SINKS` se establecerá cuando el Logger no tenga Sinks asociados.
- `LOG_RESULT_FILTERED` se establecerá cuando el Logger filtre el mensaje o cuando todos los Sinks aplicables lo filtren.
- `LOG_RESULT_MESSAGE_TOO_LARGE` se establecerá cuando la longitud o el tamaño requerido no pueda representarse de forma segura mediante los tipos utilizados, o cuando se detecte overflow durante el cálculo del espacio necesario.
- `LOG_RESULT_OUT_OF_MEMORY` se establecerá cuando falle una asignación de memoria necesaria para preparar el mensaje.
- `LOG_RESULT_SINK_FAILURE` se establecerá cuando uno o más Sinks aplicables fallen durante la escritura o el flush, sin que se produzca un error de infraestructura que impida continuar de forma segura.
- `LOG_RESULT_PLATFORM_FAILURE` se establecerá cuando un error de plataforma impida completar correctamente la operación.
- `LOG_RESULT_INTERNAL_ERROR` se establecerá cuando se produzca un error durante el procesamiento interno del mensaje que impida continuarlo de forma segura.
- `LOG_RESULT_OK` se establecerá cuando todos los Sinks aplicables completen correctamente las operaciones de escritura y flush.

Si falla la liberación del mutex del Logger, `LOG_RESULT_PLATFORM_FAILURE` tendrá prioridad sobre cualquier resultado establecido previamente, conforme al contrato de la sección 5.3.4.

Cuando un error de infraestructura impida continuar de forma segura, no se invocarán nuevos callbacks ni se realizarán nuevos accesos a las estructuras protegidas.

### 7.3 Relación entre LogStatus y LogResult

Los errores de procesamiento que no impidan ejecutar la operación de la API podrán devolver `LOG_STATUS_OK`, informando el resultado mediante `LogResult`.

Por ejemplo, los mensajes filtrados, los formatos inválidos, los mensajes demasiado grandes y los fallos ordinarios de los Sinks se informarán mediante `out_result`, de acuerdo con las condiciones establecidas en la sección 5.3.4.

Los errores que impidan completar la operación desde el punto de vista de la API se informarán mediante el correspondiente `LogStatus`. Cuando corresponda, `out_result` también reflejará el resultado del procesamiento.

La relación entre ambos mecanismos se establece mediante las siguientes reglas:

- `LOG_STATUS_OK` indica que la operación de la API se ejecutó conforme a su contrato. No garantiza que el mensaje haya sido escrito.
- `LOG_STATUS_PLATFORM_FAILURE` indica que un fallo de infraestructura de plataforma impidió completar correctamente la operación.
- `LOG_STATUS_OUT_OF_MEMORY` indica que no fue posible completar una operación necesaria por falta de memoria.
- `LOG_STATUS_INTERNAL_ERROR` indica que se detectó una inconsistencia interna que impidió completar la operación de forma segura.
- Los fallos ordinarios de escritura o flush de los Sinks se informan mediante `LOG_RESULT_SINK_FAILURE` y no implican por sí mismos que `LogStatus` deje de ser `LOG_STATUS_OK`.

`LogDiagnostic` proporcionará información adicional sobre los errores producidos por los Sinks durante la distribución.

Los fallos de adquisición del mutex del Logger al iniciar una operación de logging se informarán mediante `LOG_STATUS_PLATFORM_FAILURE` y `LOG_RESULT_PLATFORM_FAILURE` en `out_result`, sin iniciar el procesamiento del mensaje ni invocar callbacks.

Cuando una operación de logging no pueda iniciar la adquisición del mutex porque el Logger se encuentre en estado `DESTROYING` o `DESTROYED`, se informará mediante `LOG_STATUS_OK` y `LOG_RESULT_INVALID_STATE`, conforme al contrato de Platform Layer.

Cuando el Logger se encuentre en estado `FAULTED`, la operación devolverá `LOG_STATUS_PLATFORM_FAILURE` y establecerá `LOG_RESULT_PLATFORM_FAILURE` en `out_result`.

Los errores de la infraestructura interna de sincronización de un `Sink` que impidan completar de forma segura una operación se informarán mediante `LOG_STATUS_PLATFORM_FAILURE` y `LOG_RESULT_PLATFORM_FAILURE`. Estos errores no se considerarán fallos ordinarios de escritura o flush del `Sink`.

Los estados devueltos por los callbacks de escritura de un `CustomSink` se tratarán como fallos del `Sink`, independientemente del valor de `LogStatus` devuelto, conforme al contrato establecido en la sección 5.5.

## 8. Orden de procesamiento

El procesamiento de un mensaje seguirá este orden:

1. Validar que `out_result` no sea `NULL`. Si es `NULL`, finalizar la operación con `LOG_STATUS_INVALID_ARGUMENT`.
2. Inicializar `out_result` en `LOG_RESULT_NOT_EXECUTED`.
3. Validar la coherencia de `LogDiagnostic`, cuando se proporcione. Si es incoherente, finalizar la operación con `LOG_STATUS_INVALID_ARGUMENT` sin modificar su contenido. Si es coherente, inicializar `sink_errors_count`, `sink_errors_total` y `sink_errors_truncated` en `0`, `0` y `false`, respectivamente.
4. Validar los demás argumentos obligatorios y el nivel. Si alguno es inválido, finalizar la operación con `LOG_STATUS_INVALID_ARGUMENT`.
5. Iniciar el procedimiento de admisión y adquisición del mutex del Logger conforme a la sección 10.3.
   - Si el Logger se encuentra en estado `DESTROYING` o `DESTROYED`, finalizar con `LOG_STATUS_OK` y establecer `LOG_RESULT_INVALID_STATE`.
   - Si se produce un error de plataforma durante la admisión, adquisición o espera, finalizar con `LOG_STATUS_PLATFORM_FAILURE` y establecer `LOG_RESULT_PLATFORM_FAILURE`.
   - Si el Logger se encuentra en estado `FAULTED`, finalizar con `LOG_STATUS_PLATFORM_FAILURE` y establecer `LOG_RESULT_PLATFORM_FAILURE`.
6. Una vez adquirido el mutex, comprobar nuevamente que el Logger se encuentre en estado `ACTIVE`. Si no lo está, establecer el resultado correspondiente al estado y finalizar el procesamiento, respetando el protocolo de liberación del mutex.
7. Inspeccionar sintácticamente el formato mediante el parser interno.
8. Rechazar los formatos que no cumplan las reglas de formato de la API o contengan construcciones expresamente prohibidas, estableciendo `LOG_RESULT_INVALID_FORMAT`.
9. Verificar la existencia de Sinks. Si no existen, establecer `LOG_RESULT_NO_SINKS` y finalizar el procesamiento.
10. Aplicar el filtrado del Logger. Si el mensaje resulta filtrado, establecer `LOG_RESULT_FILTERED` y finalizar el procesamiento.
11. Identificar los Sinks aplicables según sus niveles individuales.
12. Si ningún Sink resulta aplicable, establecer `LOG_RESULT_FILTERED` y finalizar el procesamiento.
13. Formatear el mensaje mediante `vsnprintf()`.
14. Verificar que la longitud del mensaje sea representable mediante size_t y que los cálculos necesarios para reservar y construir el registro no produzcan overflow. Si alguna condición falla, establecer `LOG_RESULT_MESSAGE_TOO_LARGE`.
15. Reservar la memoria necesaria para almacenar el mensaje. Si la asignación falla, establecer `LOG_RESULT_OUT_OF_MEMORY`.
16. Obtener un único timestamp UTC para el registro. Si se produce un error de plataforma, establecer `LOG_RESULT_PLATFORM_FAILURE` y finalizar el procesamiento.
17. Construir el registro completo conforme al formato de registro establecido por la especificación.
18. Distribuir secuencialmente el registro a los Sinks aplicables, respetando el orden de incorporación.
19. Consolidar los resultados y el diagnóstico de la operación.
20. Liberar el mutex del Logger conforme al protocolo de Platform Layer. Si la liberación falla, establecer `LOG_RESULT_PLATFORM_FAILURE`, que tendrá prioridad sobre cualquier resultado anterior, y marcar el Logger como `FAULTED`.

El parser de formatos no asignará memoria ni ejecutará conversiones. Su responsabilidad se limitará a validar la sintaxis y detectar las construcciones expresamente prohibidas por el contrato de formato.

La construcción del registro deberá finalizar antes de comenzar la distribución.

Los resultados `LOG_RESULT_NO_SINKS` y `LOG_RESULT_FILTERED` finalizarán el procesamiento sin obtener el timestamp, ejecutar `vsnprintf()` ni invocar callbacks.

Los errores ordinarios de escritura o flush de un Sink no impedirán continuar con los siguientes Sinks aplicables. En cambio, un error de infraestructura que impida continuar correctamente la distribución provocará su interrupción inmediata.

Si se produce un error de infraestructura durante la distribución, `LOG_RESULT_PLATFORM_FAILURE` tendrá prioridad sobre los fallos ordinarios de los Sinks. Se conservarán los diagnósticos y resultados obtenidos hasta ese momento.

La liberación del mutex se intentará siempre que la operación haya adquirido correctamente dicho recurso. Un fallo durante su liberación impedirá realizar nuevos accesos a las estructuras protegidas o invocar nuevos callbacks.

La operación respetará los contratos de validación, inicialización de salidas, errores y distribución establecidos en las secciones RF-003, 5.3.4 y 10.3.

## 9. Concurrencia y thread safety

### 9.1 Logger

Las operaciones normales sobre una misma instancia de `Logger` estarán sincronizadas internamente mediante su mutex.

El mutex del Logger protegerá:

- Configuración.
- Nivel.
- Nombre.
- Incorporación de Sinks.
- Procesamiento y distribución de mensajes.
- Acceso a las estructuras internas protegidas del Logger.

El bloqueo se mantendrá durante el procesamiento completo de cada mensaje, incluida la ejecución de los callbacks `write` y `flush`.

Los callbacks `destroy` de los Sinks no se ejecutarán bajo el mutex del Logger, conforme a los contratos de destrucción correspondientes.

Los registros no se intercalarán entre operaciones concurrentes de un mismo Logger.

El orden será el orden de serialización obtenido mediante sincronización, no necesariamente el orden de invocación de los hilos.

El protocolo de admisión, adquisición y liberación del mutex, así como las transiciones de estado del Logger, se regirán por la sección 10.3.

El consumidor deberá garantizar la sincronización externa de las operaciones concurrentes sobre un mismo `Sink` cuando puedan entrar en conflicto por modificar su configuración, transferir su ownership o destruirlo. Esto incluye, entre otras, las operaciones `logcore_sink_set_level()`, `logcore_logger_add_sink()` y las funciones de destrucción correspondientes.

Una vez transferido el ownership del Sink al Logger, el consumidor no podrá modificarlo ni destruirlo directamente.

Las operaciones de consulta podrán ejecutarse concurrentemente siempre que el objeto permanezca válido y no exista una operación concurrente que pueda destruirlo. Los requisitos adicionales para conservar la validez de referencias devueltas por las consultas se establecen en los contratos de cada API.

### 9.2 Instancias independientes

Cada Logger tendrá sincronización independiente.

Se utilizarán mecanismos de sincronización compartidos únicamente cuando sea necesario:

- `ConsoleSink`: protección compartida entre todas sus instancias para evitar intercalaciones entre sus propias escrituras en `stdout` y `stderr`.
- `FileSink`: protección del registro global de rutas reservadas.

Cada instancia de `FileSink` tendrá además la sincronización interna necesaria para proteger sus operaciones sobre el archivo.

Los mecanismos compartidos no deberán introducir bloqueos globales durante la ejecución de callbacks.

### 9.3 Modificación concurrente de la configuración

Las siguientes operaciones podrán ejecutarse concurrentemente sobre un mismo Logger:

- Modificación del nivel del Logger.
- Incorporación de Sinks.
- Operaciones de logging.

Estas operaciones se serializarán mediante el mutex del Logger.

Cada operación de logging observará una configuración consistente, correspondiente al estado del Logger protegido por el mutex durante el procesamiento del mensaje.

Las modificaciones de configuración realizadas por otras operaciones concurrentes no afectarán una operación de logging que ya haya adquirido el mutex.

La modificación del nivel de un Sink será posible únicamente mientras el consumidor conserve su ownership, conforme al contrato de la sección 5.4.

### 9.4 Reentrancia

No se soportará invocación recursiva del mismo Logger desde sus callbacks.

Los callbacks no podrán invocar operaciones de logging sobre ningún Logger de LogCore.

Los callbacks tampoco podrán invocar, directa ni indirectamente, operaciones sobre el Logger propietario que requieran adquirir nuevamente su mutex. Esto incluye operaciones de consulta sincronizada.

No se permitirá consultar ni modificar el nivel del Logger propietario ni los niveles de sus Sinks durante la ejecución de sus callbacks.

El incumplimiento de estas restricciones puede provocar deadlocks o accesos inválidos y constituye comportamiento indefinido.

Se permitirá interactuar con recursos externos, siempre que no se infrinjan las restricciones de concurrencia y reentrancia establecidas.

### 9.5 Destrucción

El consumidor garantizará la ausencia de operaciones concurrentes sobre un Logger durante su destrucción, incluidos los intentos pendientes de adquisición de su mutex, conforme al contrato de la sección 5.3.1.

El consumidor también deberá garantizar la ausencia de operaciones concurrentes sobre un Sink durante su destrucción.

No se garantiza recuperación ante la terminación abrupta de un hilo durante una operación.

Los callbacks deberán finalizar razonablemente. No habrá timeouts ni terminación automática de callbacks bloqueados.

La destrucción de un Logger y de sus Sinks seguirá los protocolos de ciclo de vida y recuperación ante errores definidos en las secciones 5.3.1, 5.4, 5.5, 5.7 y 10.3.

### 9.6 Fork y señales

No se garantiza el uso seguro de instancias heredadas después de `fork()`.

No habrá sincronización entre procesos.

LogCore no instalará ni modificará handlers de señales y no será async-signal-safe.

No se garantiza limpieza de recursos ante terminación abrupta del proceso.

## 10. Arquitectura

### 10.1. Componentes

La arquitectura de LogCore se organiza en las siguientes capas y componentes:

**Core**

- Logger.
- Filtrado de mensajes.
- Validación y formateo.
- Distribución de registros.
- Gestión del ciclo de vida y ownership de los Sinks.
- Coordinación de las operaciones de logging.

**Sinks**

- ConsoleSink.
- FileSink.
- CustomSink.

Cada Sink implementa el contrato correspondiente y delega en Platform las operaciones de bajo nivel que necesita.

Los mecanismos de sincronización compartidos por las instancias de ConsoleSink y FileSink forman parte de la infraestructura interna de LogCore.

**Platform**

Proporciona las abstracciones necesarias para interactuar con los recursos y servicios del sistema operativo:

- Inicialización, adquisición, espera, liberación y destrucción de mutex.
- Operaciones atómicas para el estado del ciclo de vida del Logger.
- Coordinación mediante el mecanismo de admission gate.
- Obtención de timestamps UTC.
- Operaciones de filesystem.
- Normalización y resolución de rutas.
- Registro global de rutas reservadas.
- Operaciones de escritura, flush y cierre de archivos.
- Sincronización de los recursos compartidos de ConsoleSink y FileSink.

**Internal**

Contiene utilidades privadas utilizadas por la implementación:

- Gestión de memoria.
- Parser de formatos.
- Utilidades comunes.
- Dependencias sustituibles para testing.
- Mecanismos internos de coordinación.

Estos componentes no forman parte de la API pública.

### 10.2. Dirección de dependencias

La arquitectura establece las siguientes reglas:

- Core define los contratos y las reglas de funcionamiento de la biblioteca.
- Los Sinks implementan los contratos de distribución definidos por Core.
- Platform proporciona servicios de bajo nivel utilizados por Core y los Sinks.
- Core y los Sinks dependen exclusivamente de contratos abstractos de Platform, nunca de implementaciones concretas ni de APIs específicas de un sistema operativo.
- Platform no implementa reglas de negocio ni lógica propia de Logger o de los Sinks.
- Internal proporciona utilidades privadas sin asumir responsabilidades que correspondan a otras capas.
- No se permiten dependencias circulares entre componentes.

Las implementaciones específicas de cada plataforma quedan aisladas detrás de las abstracciones correspondientes.

### 10.3. Platform Layer

Core no utilizará directamente pthreads, Windows API ni APIs específicas de Apple.

La capa Platform proporcionará abstracciones para:

**Sincronización y ciclo de vida**

- Inicialización de mutex.
- Adquisición no bloqueante de mutex.
- Espera controlada e interrumpible para adquirir mutex.
- Liberación de mutex.
- Destrucción de mutex.
- Consulta y actualización atómica del estado del ciclo de vida del Logger.
- Coordinación de los procedimientos de adquisición y liberación mediante un admission gate exclusivo.

El estado del ciclo de vida del Logger será independiente del mutex utilizado para proteger sus estructuras internas.

Las transiciones de estado serán monotónicas y no podrán restaurar estados anteriores.

Los estados atómicos y el admission gate no requerirán recursos externos para su inicialización o destrucción. Se implementarán mediante primitivas atómicas de C17 o mecanismos equivalentes proporcionados por Platform.

No se exigirá que las operaciones atómicas sean lock-free, pero su funcionamiento no dependerá del mutex del Logger.

**Adquisición del mutex**

La adquisición se realizará mediante intentos no bloqueantes y esperas controladas.

El procedimiento será:

1. Obtener acceso exclusivo al admission gate.
2. Comprobar que el Logger se encuentra en estado ACTIVE.
3. Intentar adquirir el mutex de forma no bloqueante.
4. Liberar el admission gate independientemente del resultado del intento.
5. Si el mutex está ocupado, realizar una espera controlada e interrumpible antes de volver a intentarlo.

La espera deberá poder interrumpirse cuando el estado del Logger deje de ser ACTIVE.

Una vez adquirido el mutex, se deberá comprobar nuevamente el estado del ciclo de vida antes de acceder a cualquier estructura protegida.

Una comprobación ACTIVE realizada antes de adquirir el mutex no será suficiente para autorizar el acceso.

Si el estado deja de ser ACTIVE después de adquirir el mutex, la operación no accederá a las estructuras protegidas y deberá liberar el mutex mediante el procedimiento establecido.

Los resultados de la adquisición serán:

- Logger ACTIVE y mutex adquirido: la operación podrá continuar después de verificar nuevamente el estado.
- Logger DESTROYING o DESTROYED: la operación no accederá a las estructuras protegidas.
- Logger FAULTED: la operación finalizará informando un error de infraestructura.
- Error de Platform durante la adquisición o espera: se informará `LOG_STATUS_PLATFORM_FAILURE`.

**Liberación del mutex y admission gate**

El admission gate coordinará los procedimientos de adquisición y liberación para evitar que una nueva adquisición se produzca durante una liberación.

El procedimiento normal de liberación será:

1. Obtener acceso exclusivo al admission gate.
2. Liberar el mutex.
3. Liberar el admission gate.

El admission gate permanecerá disponible durante el estado DESTROYING para permitir que las operaciones que ya adquirieron el mutex completen su procedimiento de liberación.

El estado DESTROYING impedirá nuevas adquisiciones mediante la comprobación del ciclo de vida.

Si la liberación del mutex falla, se deberá establecer atómicamente el estado FAULTED mientras se mantiene el acceso exclusivo al admission gate.

El admission gate no volverá a habilitarse después de alcanzar FAULTED.

El estado `FAULTED` es terminal y no recuperable en el MVP. Cuando un Logger alcanza este estado, LogCore no intentará recuperar la sincronización ni completar su destrucción. El Logger y los recursos asociados permanecerán retenidos hasta la finalización del proceso, para evitar accesos concurrentes o liberaciones en condiciones no seguras.

Si no fuera posible obtener el admission gate durante un procedimiento de liberación, se deberá conservar el mutex adquirido y establecer FAULTED mediante el mecanismo atómico independiente del admission gate.

Esta alternativa será segura únicamente mientras la operación que inició la liberación conserve el mutex. Ninguna operación concurrente podrá acceder a las estructuras protegidas sin adquirirlo y comprobar nuevamente el estado del Logger.

La operación que mantiene el mutex no podrá abandonar el procedimiento de liberación ni liberar recursos asociados hasta completar correctamente dicho procedimiento o dejar el Logger en estado FAULTED.

Los intentos de adquisición que estuvieran en curso deberán comprobar el estado del ciclo de vida antes de acceder a las estructuras protegidas. Una comprobación anterior no autorizará el acceso.

Si se produce un error de Platform durante la espera para obtener el admission gate en un procedimiento de liberación, se deberá establecer FAULTED y conservar el mutex adquirido. No se permitirá continuar con accesos protegidos ni liberar recursos que dependan de esa sincronización.

**Errores de sincronización**

- Los errores durante la inicialización, adquisición o espera del mutex se informarán como `LOG_STATUS_PLATFORM_FAILURE`.
- Un error durante la liberación del mutex establecerá el Logger en estado FAULTED.
- Un error durante la destrucción del mutex deberá dejarlo inicializado y en condiciones válidas para un nuevo intento de destrucción.
- Si Platform no puede garantizar que el mutex permanezca válido y reutilizable después de un error de destrucción, el Logger deberá quedar en estado FAULTED y conservar el puntero y los recursos asociados. No se permitirá un nuevo intento de destrucción en esas condiciones.
- Si la inicialización del mutex falla, Platform deberá garantizar que el mutex quede sin inicializar y que pueda liberarse de forma segura cualquier recurso asociado.

Un Logger en estado FAULTED no permitirá nuevas operaciones sobre sus estructuras protegidas.

La destrucción de un Logger en estado FAULTED devolverá `LOG_STATUS_PLATFORM_FAILURE` y conservará el objeto y sus recursos.

Los errores durante la liberación del mutex en operaciones de logging prevalecerán sobre cualquier resultado de procesamiento anterior. Los diagnósticos ya registrados deberán conservarse.

Los errores durante la liberación del mutex en otras operaciones también establecerán el estado FAULTED y devolverán `LOG_STATUS_PLATFORM_FAILURE`.

No se permitirá acceder a estructuras protegidas sin haber adquirido correctamente el mutex y verificado el estado del ciclo de vida.

La implementación no asumirá la disponibilidad de `threads.h` ni de una implementación específica de hilos de C.

**Recursos globales**

Los recursos globales de LogCore deberán:

- Inicializarse de forma segura ante accesos concurrentes.
- Evitar la publicación de estados parcialmente inicializados.
- Garantizar que un error de inicialización no deje recursos globales parcialmente publicados.
- Permanecer disponibles durante toda la vida del proceso.
- No requerir una operación pública de shutdown.
- No destruirse mientras existan instancias de Logger o Sink que dependan de ellos.

El registro global de rutas reservadas deberá estar sincronizado.

La liberación de una ruta reservada se realizará cuando la destrucción del FileSink correspondiente haya finalizado correctamente en términos de liberación de sus recursos, de acuerdo con el contrato definido en la sección 5.7.

**Operaciones de archivos**

Platform proporcionará operaciones de filesystem que permitan:

- Abrir archivos en modo binario.
- Abrir archivos en modo append o truncate, según la configuración del FileSink.
- Escribir una cantidad explícita de bytes.
- Detectar escrituras parciales.
- Ejecutar flush.
- Cerrar archivos.

Las operaciones de escritura utilizarán longitudes explícitas. No dependerán de la terminación NUL de los registros.

No se garantizará la persistencia física de los datos mediante `fsync` ni mecanismos equivalentes.

Los errores ordinarios de escritura y flush se informarán como fallos del Sink.

Los errores de cierre se tratarán según el contrato de destrucción del FileSink definido en la sección 5.7.

Los errores de sincronización de Platform y los errores que impidan liberar de forma segura recursos internos no se clasificarán como simples fallos de escritura o flush.

### 10.4. Dependency Injection

LogCore permitirá sustituir determinadas dependencias internas para facilitar las pruebas automatizadas.

Las dependencias sustituibles podrán incluir:

- Clock.
- FileSystem.
- Implementación instrumentada de mutex.
- Allocator.

Estas dependencias serán privadas y estarán destinadas exclusivamente a la implementación y al testing.

No formarán parte de la API pública ni se expondrán como símbolos de la biblioteca.

La configuración de estas dependencias deberá realizarse antes de crear cualquier instancia de LogCore.

No se permitirá modificar las dependencias mientras existan instancias activas que las utilicen.

Las dependencias deberán permanecer válidas durante todo el ciclo de vida de las instancias que dependan de ellas.

## 11. Requisitos no funcionales

### RNF-001. Portabilidad

Plataformas objetivo:

- macOS.
- Linux.
- Windows.

La compatibilidad real estará condicionada a la validación en CI para cada plataforma y toolchain soportados.

No se considerará una plataforma validada hasta que sus compilaciones y pruebas correspondientes hayan finalizado correctamente.

### RNF-002. Estándar

La implementación deberá utilizar ISO C17 estricto.

Configuración CMake:

```cmake
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
```

No se permitirán extensiones GNU ni dependencias de APIs o extensiones exclusivas de Apple Clang.

La implementación deberá compilar sin depender de extensiones específicas del compilador.

### RNF-003. Compatibilidad C++

Los headers públicos deberán ser compatibles con C++ mediante bloques `extern "C"` cuando corresponda.

La implementación continuará siendo C17.

Las excepciones C++ no podrán atravesar la API C.

Los consumidores que implementen callbacks en C++ deberán capturar las excepciones dentro de sus callbacks y convertirlas en los resultados `LogStatus` correspondientes.

### RNF-004. Headers públicos

Cada header será autocontenido e incluirá todas sus dependencias directas.

Estructura:

```text
include/logcore/
├── logcore.h
├── logger.h
├── sink.h
├── console_sink.h
├── file_sink.h
└── custom_sink.h
```

`logcore.h` será el header umbrella y proporcionará acceso a la API pública completa.

Los headers públicos no expondrán estructuras ni detalles internos de implementación que no formen parte del contrato público.

### RNF-005. Headers privados

Los headers internos no se instalarán ni tendrán garantías de compatibilidad.

Ubicación:

```text
src/
├── core/
├── sinks/
├── platform/
└── internal/
    └── logcore_internal.h
```

Los consumidores no deberán depender de estos headers ni de sus declaraciones internas.

### RNF-006. Símbolos

Los símbolos públicos se exportarán mediante macros portables de visibilidad.

La implementación deberá contemplar las diferencias entre bibliotecas estáticas y compartidas, así como los mecanismos de exportación e importación requeridos por cada plataforma.

Los símbolos internos permanecerán ocultos cuando la plataforma y el toolchain lo permitan.

Se soportarán bibliotecas estáticas y compartidas.

### RNF-007. CMake

La biblioteca ofrecerá:

- CMake mínimo 3.20.
- Instalación de headers públicos.
- Exportación de targets.
- Target `LogCore::LogCore`.
- Integración mediante `find_package(LogCore CONFIG REQUIRED)`.

La instalación deberá proporcionar los archivos de configuración y exportación necesarios para que los consumidores puedan utilizar el target importado sin depender de rutas internas del repositorio.

### RNF-008. Testing independiente

Los tests no formarán parte de la biblioteca instalada ni de su API pública.

Se ofrecerá la opción:

```cmake
LOGCORE_BUILD_TESTS
```

Las dependencias de testing serán exclusivas del entorno de desarrollo y no se incorporarán como dependencias obligatorias de ejecución de LogCore.

### RNF-009. Calidad de código

Se utilizarán las siguientes advertencias para GCC y Clang:

- `-Wall`
- `-Wextra`
- `-Wpedantic`

MSVC utilizará opciones equivalentes.

Las advertencias relevantes serán tratadas como errores en CI.

La configuración de advertencias deberá aplicarse de manera específica a los targets correspondientes, sin imponer opciones incompatibles a los consumidores de la biblioteca.

Se utilizará clang-format con configuración versionada.

Se aplicará análisis estático mediante:

- Clang Static Analyzer.
- clang-tidy.

Los resultados relevantes deberán evaluarse y corregirse antes de integrar cambios.

### RNF-010. Formato de código

La implementación seguirá estos criterios:

- Funciones pequeñas y con responsabilidades claras.
- Ownership explícito.
- Nombres consistentes.
- Evitar estado global mutable innecesario.
- Aislar el estado compartido inevitable.
- Utilizar macros portables para atributos de formato printf cuando estén disponibles.
- No exponer internals mediante la API pública.

### RNF-011. Testing

Objetivos de cobertura y validación:

- 100 % de las funciones públicas ejecutadas por los tests.
- Cobertura de ramas críticas.
- Casos de concurrencia.
- Fallos controlados de memoria e I/O.
- Casos límite del parser.
- Destrucción parcial de Logger y reintentos.
- Conservación del estado de los Sink cuya destrucción quedó pendiente.
- Ausencia de doble destrucción de los Sink liberados correctamente.
- Conservación de errores de cierre de archivos entre intentos de destrucción.

La cobertura de funciones no sustituirá la evaluación de ramas, condiciones, escenarios de error ni contratos de comportamiento.

Los objetivos de cobertura deberán medirse mediante las herramientas definidas en RNF-018.

### RNF-012. Sanitizadores

Se utilizarán AddressSanitizer y UndefinedBehaviorSanitizer cuando estén soportados por el compilador y la plataforma.

Los resultados deberán evaluarse como parte de la validación de CI correspondiente.

La ausencia de soporte para un sanitizador en una combinación concreta de plataforma y compilador deberá documentarse.

### RNF-013. Dependencias

No habrá dependencias externas obligatorias de ejecución.

Las dependencias de desarrollo deberán estar justificadas, versionadas y verificadas en cuanto a licencia y mantenimiento.

Unity será el framework de unit testing.

Se incorporará como dependencia vendorizada en:

```text
tests/third_party/unity/
```

Se utilizará una versión fijada y se incluirá su licencia correspondiente.

No se requerirán descargas durante la ejecución normal de los tests.

### RNF-014. Pruebas del parser

Se incorporarán:

- Tests unitarios de gramática.
- Casos límite de modificadores de longitud.
- Secuencias de porcentajes consecutivos.
- Formatos inválidos y prohibidos.
- Fuzz testing con cadenas aleatorias.
- Ejecución bajo ASan y UBSan cuando estén disponibles.

Las pruebas deberán verificar el comportamiento del parser sin asumir que puede detectar incompatibilidades entre especificadores de formato y los tipos reales de los argumentos variádicos.

### RNF-015. Pruebas de concurrencia

Se cubrirán:

- Múltiples hilos sobre un mismo Logger.
- Cambios concurrentes de niveles.
- Incorporación concurrente de Sinks.
- Loggers independientes.
- Sincronización global de ConsoleSink.
- Reservas concurrentes de rutas FileSink.
- Ausencia de intercalación entre registros emitidos por instancias de ConsoleSink que utilicen la sincronización interna de LogCore.

No se realizarán pruebas de destrucción concurrente de Logger o Sink, dado que estas operaciones están prohibidas por contrato.

Las pruebas deberán verificar también los protocolos de adquisición, espera y liberación del mutex, así como las transiciones del ciclo de vida y del admission gate.

### RNF-016. Stress testing

Se realizarán pruebas de estrés complementarias, ejecutadas en CI sin bloquear la validación principal de cada cambio.

Incluirán:

- Alto volumen de mensajes.
- Múltiples hilos y Loggers.
- Tamaños variables de mensajes.
- Incorporación progresiva de Sinks.
- Fallos reiterados de I/O.
- Ciclos repetidos de creación y destrucción.
- Fallos controlados de destrucción de Sink mediante mecanismos internos de testing que produzcan `LOG_STATUS_INTERNAL_ERROR`.
- Continuidad de la destrucción de los demás Sinks ante errores de cierre de archivos que permitan completar la destrucción del Sink afectado.
- Interrupción de la destrucción ante LOG_STATUS_INTERNAL_ERROR, conservando los Sinks pendientes y verificando que se respete el orden LIFO durante los reintentos.
- Reintentos de destrucción parcial de Logger.
- Verificación de que los Sinks ya destruidos no vuelvan a procesarse.
- Conservación de errores de cierre de archivos entre intentos.
- Liberación del Logger únicamente cuando todos sus recursos pendientes hayan sido destruidos.

Las pruebas deberán verificar que los recursos y estados internos permanezcan coherentes después de cada fallo y reintento.

### RNF-017. Pruebas independientes

Los tests deberán:

- Ser independientes del orden de ejecución.
- Liberar todos los recursos que adquieran.
- No depender de rutas compartidas fijas.
- Utilizar directorios temporales.
- Usar reloj controlado en lugar de esperas arbitrarias.
- Poder ejecutarse individualmente o en suite completa.

Las pruebas de concurrencia utilizarán mecanismos de coordinación controlados, evitando depender de tiempos de espera arbitrarios para establecer el orden de ejecución.

### RNF-018. Cobertura

Se utilizarán herramientas según compilador:

- GCC: gcov.
- Clang: llvm-cov.
- MSVC: Code Coverage cuando esté disponible.

Los componentes de terceros y archivos generados se excluirán con justificación documentada.

Los informes deberán permitir identificar la cobertura correspondiente al código propio de LogCore.

La cobertura de funciones tendrá como objetivo el 100 % del código propio de LogCore.

La cobertura de ramas y condiciones se medirá para identificar caminos de ejecución no ejercitados.

Los caminos críticos, especialmente los relacionados con errores, concurrencia, ownership, ciclo de vida y liberación de recursos, deberán contar con pruebas específicas para cada resultado relevante.

Los porcentajes de cobertura no sustituirán la evaluación de los criterios de aceptación ni garantizarán por sí solos la suficiencia de las pruebas.

### RNF-019. Benchmarks

Los benchmarks no bloquearán CI.

Medirán:

- Throughput.
- Latencia.
- Diferentes cantidades de Sinks.
- Contención entre hilos.
- Coste del filtrado.

Las optimizaciones deberán basarse en resultados reproducibles y no comprometer corrección, memoria, concurrencia ni contratos.

### RNF-020. Compatibilidad ABI

La compatibilidad ABI de las bibliotecas compartidas será verificada automáticamente.

Para cada combinación soportada de plataforma, arquitectura y toolchain se mantendrá una referencia ABI correspondiente a la última release de la misma línea MAJOR.

CI deberá:

- Comparar la ABI de la biblioteca compartida candidata con la referencia correspondiente.
- Detectar modificaciones incompatibles en símbolos exportados, firmas de funciones, tipos públicos y layouts de estructuras expuestas por la API.
- Ejecutar pruebas de compatibilidad binaria mediante consumidores compilados contra los headers de la referencia y enlazados con la biblioteca candidata, cuando la plataforma lo permita.
- Impedir la integración o publicación de una release MINOR o PATCH cuando se detecten incompatibilidades ABI no justificadas.
- Exigir un incremento MAJOR para incorporar cambios incompatibles.

Las herramientas y limitaciones de validación ABI deberán documentarse para cada plataforma y toolchain.

Las actualizaciones de las referencias ABI requerirán una release aprobada y no podrán utilizarse para ocultar incompatibilidades.

## 12. Testing y estrategia de desarrollo

Se aplicarán obligatoriamente Specification-Driven Development (SDD) y Test-Driven Development (TDD).

### 12.1. Specification-Driven Development (SDD)

La especificación será la fuente de verdad del proyecto.

Cada requisito tendrá un identificador único, estable y no reutilizable.

Se mantendrá trazabilidad bidireccional entre cada requisito y los siguientes elementos:

- Diseño.
- ADR.
- Componentes.
- Casos de prueba.
- Estado de implementación.
- Evidencia de CI.

Cada requisito deberá tener asociado uno o más casos de prueba o una justificación documentada cuando no corresponda su verificación mediante pruebas automatizadas.

Los casos de prueba deberán identificar los requisitos que verifican.

Los cambios de requisitos requerirán:

1. Análisis de impacto.
2. Identificación de los artefactos afectados.
3. Actualización de la especificación y de las referencias correspondientes.
4. Aprobación del cambio antes de su implementación.

No se considerará implementado un requisito únicamente por existir código asociado. Su cumplimiento deberá estar respaldado por pruebas y evidencia de validación.

Toda obligación normativa o contractual de la especificación deberá estar asociada a uno o más requisitos identificados mediante un identificador único.

Las secciones de diseño, arquitectura, contratos de API, testing y demás secciones técnicas podrán desarrollar y precisar dichos requisitos, pero no introducir obligaciones independientes sin trazabilidad.

Cuando se incorpore una nueva obligación normativa, deberá crearse o actualizarse el requisito correspondiente y establecerse su trazabilidad hacia el diseño, los casos de prueba y la evidencia de validación aplicable.

### 12.2. Test-Driven Development (TDD)

Cada funcionalidad seguirá obligatoriamente el ciclo:

1. **Red:** escribir una prueba que exprese el comportamiento esperado y comprobar que falla por la ausencia de la implementación correspondiente.
2. **Green:** implementar el comportamiento mínimo necesario para que la prueba pase.
3. **Refactor:** mejorar la implementación manteniendo todas las pruebas en estado satisfactorio.

La prueba deberá existir antes de implementar el comportamiento correspondiente.

Las pruebas deberán derivarse de los contratos y requisitos establecidos en la especificación.

No se considerará completada una funcionalidad mientras no cumpla sus pruebas y los criterios de aceptación asociados.

### 12.3. Framework y ejecución

Unity será utilizado para las pruebas unitarias.

CMake y CTest administrarán la configuración, registro y ejecución de las pruebas.

Las pruebas de integración estarán separadas de las pruebas unitarias y se implementarán mediante ejecutables independientes.

La separación permitirá identificar y ejecutar cada categoría de pruebas de manera independiente.

Las pruebas deberán poder ejecutarse localmente y en CI mediante los mecanismos definidos por el proyecto.

### 12.4. Verificación de trazabilidad

CI verificará automáticamente la consistencia de la trazabilidad.

Como mínimo, detectará:

- Requisitos sin casos de prueba ni justificación documentada.
- Tests sin requisito asociado ni justificación documentada.
- Identificadores de requisitos duplicados.
- Referencias a requisitos inexistentes.
- Referencias a ADR inexistentes.
- Referencias a componentes o casos de prueba inexistentes.
- Requisitos marcados como implementados sin evidencia de validación asociada.

Las inconsistencias detectadas deberán impedir la validación satisfactoria de CI.

Las excepciones deberán estar justificadas y documentadas en los artefactos correspondientes.

La verificación de trazabilidad no sustituirá la ejecución de las pruebas ni la evaluación de sus resultados.

## 13. Integración continua

La integración continua (CI) se incorporará desde el primer incremento funcional.

Cada cambio deberá someterse a las verificaciones correspondientes antes de considerarse integrable.

### 13.1. Matriz de plataformas y compiladores

Se utilizará la siguiente matriz:

| Plataforma | Compiladores |
|---|---|
| macOS | Apple Clang |
| Linux | GCC y Clang |
| Windows | MSVC |

Se verificarán las configuraciones Debug y Release.

Se probarán bibliotecas estáticas y compartidas.

Se verificarán consumidores independientes que utilicen:

- ISO C17.
- C++11.

Las combinaciones de plataforma, compilador, configuración y tipo de biblioteca deberán quedar identificadas en la matriz de CI.

Se ejecutarán AddressSanitizer y UndefinedBehaviorSanitizer donde estén soportados.

Las limitaciones de soporte de cada combinación deberán documentarse.

### 13.2. Compilación y pruebas

CI ejecutará:

- Compilación de la biblioteca.
- Tests unitarios.
- Tests de integración.
- Verificaciones de concurrencia.
- Pruebas de instalación.
- Análisis estático.
- Verificación de formato.
- Medición de cobertura.
- Verificación de trazabilidad.

Los tests deberán ejecutarse en las configuraciones y plataformas definidas por la matriz.

Los fallos de compilación, pruebas o verificaciones obligatorias impedirán considerar satisfactorio el proceso de CI.

### 13.3. Pruebas de instalación

CI deberá verificar el consumo de LogCore desde un proyecto independiente del repositorio.

El procedimiento incluirá:

1. Compilar LogCore.
2. Instalar la biblioteca en un directorio de instalación temporal.
3. Crear un proyecto consumidor independiente.
4. Configurar el proyecto mediante `find_package(LogCore CONFIG REQUIRED)`.
5. Encontrar el paquete instalado sin depender del árbol de fuentes de LogCore.
6. Enlazar mediante `LogCore::LogCore`.
7. Compilar y ejecutar ejemplos de consumidores C y C++.
8. Verificar las variantes estática y compartida.

Las pruebas deberán comprobar que la instalación incluya los headers públicos y los archivos de configuración y exportación necesarios.

También deberán verificar que los símbolos públicos requeridos estén disponibles y que los símbolos internos no formen parte de la interfaz exportada cuando la plataforma lo permita.

### 13.4. Análisis adicional

CI ejecutará:

- Análisis estático mediante Clang Static Analyzer y clang-tidy.
- Verificación de formato mediante clang-format.
- Medición de cobertura.
- Análisis de vulnerabilidades de dependencias.
- Verificación automática de trazabilidad.
- Ejecución de sanitizadores cuando estén disponibles.
- Verificación automatizada de compatibilidad ABI de la biblioteca compartida frente a la última release estable de la misma versión MAJOR.

El análisis de dependencias incluirá las dependencias de desarrollo y los componentes de terceros incorporados al repositorio.

La verificación ABI deberá detectar cambios incompatibles en los símbolos públicos exportados, las interfaces binarias y los layouts de los tipos públicos cuando corresponda.

Las incompatibilidades ABI no justificadas por un cambio de versión MAJOR bloquearán CI.

La verificación se realizará mediante herramientas compatibles con cada plataforma y formato binario soportado. Cuando no exista una herramienta automatizable para una plataforma determinada, el análisis deberá documentarse y revisarse explícitamente antes de aprobar la release.

Los resultados relevantes deberán quedar disponibles como evidencia de CI.

### 13.5. Criterios de validación

Una ejecución de CI se considerará satisfactoria cuando todas las verificaciones obligatorias correspondientes a su matriz hayan finalizado correctamente.

Las verificaciones no ejecutables por limitaciones justificadas de plataforma o herramienta deberán identificarse explícitamente y no se considerarán pruebas superadas.

Los resultados, informes y registros necesarios para demostrar el cumplimiento deberán conservarse como evidencia de CI.

## 14. Distribución y releases

### 14.1. Versionado

Se utilizará Semantic Versioning 2.0.0 (SemVer):

`MAJOR.MINOR.PATCH`

Los incrementos tendrán el siguiente significado:

- **MAJOR:** cambios incompatibles en la API pública o ABI.
- **MINOR:** incorporación de funcionalidades compatibles con versiones anteriores dentro de la misma major.
- **PATCH:** correcciones de errores compatibles que no introduzcan cambios incompatibles en API, ABI ni comportamiento contractual.

Las versiones minor y patch de una misma major preservarán la compatibilidad de los contratos públicos, incluyendo ownership, ciclo de vida, sincronización y semántica de resultados.

Los cambios incompatibles requerirán incrementar MAJOR.

Las versiones podrán utilizar identificadores de pre-release y metadatos de compilación conforme a SemVer 2.0.0.

### 14.2. Deprecación

Las APIs públicas no se eliminarán sin un proceso previo de deprecación.

El proceso incluirá:

1. Declaración explícita de obsolescencia.
2. Documentación de la alternativa recomendada.
3. Mantenimiento de la API deprecada durante la línea major vigente.
4. Eliminación únicamente en una nueva major.

Las APIs deprecadas deberán continuar respetando sus contratos mientras permanezcan disponibles.

La deprecación no implicará por sí misma una modificación de comportamiento ni una ruptura de compatibilidad.

### 14.3. Releases

Cada release incluirá:

- Git tag `vMAJOR.MINOR.PATCH`.
- Release notes.
- Artefactos estáticos y compartidos.
- Headers públicos.
- Archivos CMake de integración.
- Checksums SHA-256 de cada artefacto distribuido.
- Manifiesto con versión, plataforma, arquitectura y compilador.
- Evidencia de CI exitosa para las configuraciones correspondientes.
- SBOM en formato CycloneDX o SPDX.

Los artefactos se generarán automáticamente desde tags mediante workflows y herramientas versionadas.

Cada release deberá corresponder exactamente al contenido identificado por su tag.

Los artefactos publicados serán inmutables. Una corrección requerirá generar una nueva versión.

Los checksums permitirán verificar la integridad de los artefactos distribuidos.

El manifiesto identificará las características relevantes de cada binario para evitar ambigüedades entre plataformas, arquitecturas y toolchains.

La firma criptográfica de artefactos y las attestations de procedencia quedan previstas para una etapa posterior al MVP.

### 14.4. Compatibilidad y mantenimiento

La línea major más reciente será la línea activa.

No se garantizará mantenimiento de líneas major anteriores.

Los errores críticos detectados en versiones anteriores podrán evaluarse individualmente para determinar la necesidad de publicar correcciones adicionales.

Esta evaluación no implicará un compromiso de mantenimiento ni de publicación de nuevas versiones para líneas major anteriores.

La compatibilidad API y ABI se evaluará conforme a las reglas de versionado establecidas en RNF y en los contratos de la API pública.

## 15. Documentación pública

Toda API pública deberá contar con documentación completa y consistente con su contrato de funcionamiento.

Como mínimo, la documentación de cada función, tipo, enumeración y macro pública deberá incluir, cuando corresponda:

- **Propósito:** responsabilidad y comportamiento de la API.
- **Parámetros:** significado, restricciones, valores permitidos y obligatoriedad.
- **Precondiciones:** condiciones necesarias para ejecutar la operación.
- **Retornos:** valores posibles y significado de cada resultado.
- **Errores:** condiciones que pueden producir cada error y sus efectos sobre el estado interno.
- **Ownership:** responsabilidades de creación, transferencia, utilización y destrucción de recursos.
- **Concurrencia:** garantías de sincronización, restricciones y operaciones permitidas concurrentemente.
- **Ciclo de vida:** estados válidos, transiciones y restricciones de uso.
- **Efectos secundarios:** modificaciones de estado, transferencias de ownership y operaciones sobre recursos externos.
- **Limitaciones:** restricciones conocidas y comportamientos no garantizados.
- **Compatibilidad:** consideraciones relevantes para consumidores C y C++.
- **Ejemplos:** ejemplos de utilización que respeten los contratos de la API.

La documentación deberá describir explícitamente las garantías de cada operación ante errores, incluyendo si los recursos permanecen válidos, si la operación puede reintentarse y si se producen modificaciones parciales.

Los ejemplos deberán compilar con las versiones de lenguaje y configuraciones soportadas por el proyecto.

La documentación deberá mantenerse sincronizada con la especificación y la implementación.

Todo cambio en la API pública requerirá actualizar la documentación y sus ejemplos como parte del mismo cambio.

No se documentarán como garantizados comportamientos que no estén definidos por la especificación o respaldados por la implementación.

## 16. Ejemplos

Se proporcionarán ejemplos ejecutables, independientes y documentados para demostrar los principales casos de uso de LogCore.

Se incluirán como mínimo:

- **ConsoleSink:** creación de Logger y utilización de ConsoleSink.
- **FileSink:** configuración, escritura y destrucción de FileSink.
- **Múltiples Sinks:** incorporación de varios Sinks y distribución de registros.
- **Filtrado por niveles:** configuración de niveles en Logger y Sinks.
- **CustomSink:** implementación de callbacks personalizados y gestión de `user_data`.
- **Integración C++:** consumo de la API desde C++11, incluyendo la implementación de callbacks y el tratamiento de excepciones.

Cada ejemplo tendrá su propio proyecto CMake independiente.

Los ejemplos utilizarán exclusivamente la API pública instalada de LogCore y no dependerán de headers privados, símbolos internos ni rutas del repositorio de desarrollo.

Cada proyecto consumidor deberá poder localizar LogCore mediante:

`find_package(LogCore CONFIG REQUIRED)`

y enlazar mediante:

`LogCore::LogCore`

Los ejemplos participarán en CI y deberán compilar y ejecutarse correctamente en las configuraciones y plataformas correspondientes de la matriz de validación.

La interoperabilidad Java queda fuera del MVP.

Su incorporación podrá estudiarse posteriormente mediante JNA/JNI y un adaptador no variádico que permita exponer una interfaz compatible con las restricciones de interoperabilidad de Java.

## 17. Seguridad

### 17.1. Alcance y responsabilidades

LogCore no proporcionará mecanismos de:

- Redacción automática de información sensible.
- Cifrado de registros.
- Detección o escaneo de información sensible.
- Elevación de privilegios.
- Instalación de handlers de señales.

El consumidor será responsable de:

- Evitar el registro de información sensible.
- Utilizar formatos confiables.
- Controlar los datos incorporados a los mensajes.
- Gestionar los permisos y la protección de los archivos generados según sus necesidades de seguridad.

LogCore no garantizará la confidencialidad ni la integridad criptográfica de los registros.

### 17.2. Seguridad del formateo

El contenido del mensaje no será interpretado como un segundo formato.

El formato será proporcionado explícitamente mediante el parámetro correspondiente de la API.

Los datos incorporados mediante los argumentos variádicos serán tratados conforme a las reglas de formateo establecidas por el contrato de la API.

El consumidor será responsable de utilizar especificadores compatibles con los tipos reales de los argumentos proporcionados.

No se garantizará la detección de incompatibilidades entre especificadores de formato y tipos de argumentos variádicos.

### 17.3. Prevención de falsificación visual de registros

Los caracteres de control presentes en los mensajes deberán escaparse antes de distribuir el registro.

La política de escape deberá:

- Evitar que saltos de línea y retornos de carro introduzcan registros visualmente falsificados.
- Representar de forma visible los caracteres de control.
- Mantener una representación determinista.
- No modificar los datos originales utilizados por el consumidor.
- Aplicarse de manera consistente a los registros distribuidos por los Sinks.

La representación escapada formará parte del registro final y estará sujeta únicamente a las limitaciones de representación, disponibilidad de memoria y prevención de overflow establecidas en RF-012.

### 17.4. Archivos y permisos

Los permisos de archivos dependerán de las capacidades y políticas del sistema operativo.

LogCore no realizará elevación de privilegios ni modificará políticas de seguridad del sistema.

La creación y apertura de archivos estarán sujetas a los permisos efectivos del proceso y a las restricciones del filesystem.

Los errores de acceso y permisos se informarán mediante los mecanismos de error definidos para FileSink.

El consumidor será responsable de configurar el entorno de ejecución y los permisos adecuados para proteger los registros almacenados.

## 18. Licencia y terceros

### 18.1. Licencia del proyecto

La licencia del proyecto será MIT.

El repositorio incluirá el archivo `LICENSE` con el texto completo de la licencia.

La distribución de LogCore conservará los avisos de copyright y las condiciones de licencia correspondientes.

### 18.2. Dependencias y componentes de terceros

Cada dependencia y componente de terceros conservará sus avisos de copyright, licencias y condiciones originales.

Se mantendrá un inventario de terceros que incluirá:

- Nombre.
- Versión.
- Licencia.
- Propósito.
- Procedencia.
- Ubicación dentro del repositorio o mecanismo de incorporación.
- Estado de mantenimiento.

Se verificará la compatibilidad de las licencias con la distribución de LogCore.

Las dependencias de desarrollo y los componentes vendorizados también deberán estar incluidos en el inventario.

Los cambios de versiones o la incorporación de nuevos componentes requerirán actualizar el inventario y verificar nuevamente sus condiciones de licencia.

### 18.3. Contribuciones externas

Las contribuciones externas deberán cumplir las condiciones establecidas en `CONTRIBUTING.md`.

Deberán:

- Respetar las convenciones y decisiones arquitectónicas del proyecto.
- Incluir pruebas cuando corresponda.
- Mantener la trazabilidad de requisitos.
- Superar las verificaciones obligatorias de CI.
- No incorporar dependencias sin justificación y evaluación previa.

No se exigirá Contributor License Agreement (CLA) para el MVP.

Toda contribución externa enviada al proyecto se considerará ofrecida bajo los términos de la licencia MIT del proyecto.

Al enviar una contribución, su autor declara:

- Tener los derechos necesarios para aportar el contenido.
- Estar autorizado para aceptar que la contribución se distribuya bajo la licencia MIT.
- No incorporar código o materiales de terceros cuyas condiciones de licencia sean incompatibles con la distribución del proyecto.

No se requerirá la cesión de los derechos de autor ni la firma de un Contributor License Agreement (CLA).

### 18.4. Reporte de vulnerabilidades

Se incluirá `SECURITY.md` con instrucciones para reportar vulnerabilidades mediante un canal privado.

Los reportes no deberán requerir la publicación de detalles técnicos sensibles en issues públicos.

Las vulnerabilidades se evaluarán según:

- Impacto potencial.
- Severidad.
- Posibilidad de explotación.
- Versiones y plataformas afectadas.
- Disponibilidad de mitigaciones.

### 18.5. Gestión de vulnerabilidades

Las vulnerabilidades confirmadas deberán evaluarse para determinar las medidas correctivas correspondientes.

Las correcciones podrán incluir:

- Cambios en la implementación.
- Pruebas de regresión.
- Actualización de documentación.
- Actualización de dependencias afectadas.
- Releases de seguridad.

Las correcciones deberán validarse mediante las pruebas y verificaciones de CI correspondientes.

La publicación de una corrección deberá incluir información suficiente para identificar las versiones afectadas y corregidas, sin divulgar detalles que faciliten la explotación antes de que exista una solución disponible.

## 19. Gobierno del proyecto

### 19.1. Estrategia de ramas

Se utilizará el siguiente flujo de trabajo:

- `main`: contiene versiones estables y releases.
- `develop`: rama obligatoria de integración del próximo incremento.
- `feature/*`: desarrollo de funcionalidades.
- `fix/*`: correcciones de errores detectados durante el desarrollo.
- `docs/*`: cambios de documentación.
- `refactor/*`: refactorizaciones.
- `test/*`: incorporación y modificación de pruebas.
- `hotfix/*`: correcciones urgentes sobre versiones publicadas.

Las ramas de trabajo ordinario se crearán a partir de `develop` y deberán integrarse mediante Pull Requests dirigidos a `develop`.

Las releases se integrarán mediante un Pull Request desde `develop` hacia `main`.

Las correcciones urgentes de producción se crearán a partir de `main` mediante ramas `hotfix/*`. Su integración requerirá:

- Un Pull Request hacia `main`.
- El cumplimiento de las verificaciones obligatorias.
- La integración posterior de la corrección en `develop`, para evitar divergencias entre ambas ramas.

Después de integrar una release en `main`, los cambios correspondientes deberán quedar sincronizados con `develop`.

`main` y `develop` estarán protegidas contra pushes directos.

Ninguna integración podrá omitir los requisitos de revisión y validación establecidos en esta sección.

### 19.2. Convención de commits

Se utilizará Conventional Commits.

Los tipos admitidos serán:

- `feat`
- `fix`
- `docs`
- `test`
- `refactor`
- `build`
- `ci`
- `chore`

Los mensajes de commit se escribirán en inglés.

Los cambios incompatibles deberán identificarse mediante `!` en el encabezado o mediante una sección `BREAKING CHANGE:` en el cuerpo del mensaje, conforme a la especificación de Conventional Commits.

Los commits deberán describir claramente el propósito del cambio.

### 19.3. Pull Requests

Todo cambio integrado en `main` requerirá:

- Pull Request.
- CI exitoso.
- Revisión mediante checklist.
- Evidencia de pruebas.
- Documentación actualizada cuando corresponda.
- Identificación de los requisitos afectados.
- Actualización de ADR cuando el cambio modifique decisiones arquitectónicas existentes.

Los Pull Requests deberán ser pequeños, enfocados y revisables.

El checklist deberá contemplar, cuando corresponda:

- Cumplimiento de la especificación.
- Trazabilidad de requisitos.
- Cobertura de pruebas.
- Impacto sobre API y ABI.
- Ownership y ciclo de vida.
- Concurrencia y sincronización.
- Documentación.
- Dependencias y licencias.

`main` no aceptará integraciones que incumplan las verificaciones obligatorias.

### 19.4. Architecture Decision Records (ADR)

Las decisiones arquitectónicas relevantes se documentarán mediante ADR.

Cada ADR incluirá:

- Identificador y título.
- Estado.
- Contexto.
- Decisión.
- Alternativas consideradas.
- Consecuencias.
- Requisitos afectados.

Los identificadores serán únicos y no reutilizables.

Los estados permitirán identificar si una decisión está propuesta, aceptada, rechazada o sustituida.

Las decisiones aceptadas no se modificarán retroactivamente.

Cuando una decisión deba cambiarse, se creará un nuevo ADR que documentará la decisión alternativa y hará referencia al ADR sustituido.

Los ADR anteriores se conservarán como parte del historial arquitectónico del proyecto.

## 20. Definition of Done

### 20.1. Funcionalidad terminada

Una funcionalidad estará terminada cuando se cumplan todas las condiciones aplicables:

- Su requisito y contrato estén documentados y aprobados.
- Su diseño esté aprobado y sea consistente con la arquitectura.
- Sus requisitos tengan identificadores y trazabilidad verificable.
- Las pruebas correspondientes hayan sido implementadas mediante TDD.
- La implementación supere las pruebas unitarias y de integración correspondientes.
- Se hayan evaluado los casos límite y escenarios de error relevantes.
- La documentación pública esté actualizada cuando corresponda.
- Los ADR afectados estén actualizados cuando corresponda.
- CI haya superado las verificaciones obligatorias aplicables.
- No existan defectos conocidos que incumplan los criterios de aceptación.

Una funcionalidad no se considerará terminada únicamente por estar implementada o compilar correctamente.

### 20.2. Release terminada

Una release estará terminada cuando se cumplan todas las condiciones siguientes:

- Todos los requisitos incluidos en el alcance de la release estén implementados y validados.
- La matriz obligatoria de CI haya finalizado satisfactoriamente.
- No existan defectos críticos o bloqueantes conocidos.
- La trazabilidad de requisitos esté verificada.
- La documentación pública, los ejemplos y las release notes estén actualizados.
- Los artefactos de instalación hayan sido generados y verificados.
- Se hayan validado las variantes estática y compartida correspondientes.
- Los paquetes CMake y los consumidores independientes hayan superado las pruebas de instalación.
- Los checksums y el manifiesto de distribución estén generados.
- La SBOM esté generada y disponible.
- La versión sea consistente entre el código, CMake, los artefactos y el Git tag.
- Los artefactos publicados correspondan exactamente al contenido identificado por el Git tag.

Una release no se considerará terminada hasta que sus artefactos hayan superado las verificaciones de distribución e instalación correspondientes.

## 21. Criterios de aceptación del MVP

El MVP se considerará aceptado cuando se cumplan todas las condiciones siguientes:

1. Todos los requisitos aprobados e incluidos en el alcance del MVP estén implementados y validados.
2. ConsoleSink, FileSink y CustomSink cumplan sus contratos públicos.
3. La API pública esté documentada conforme a los requisitos de documentación establecidos.
4. Los ejemplos C y C++ sean ejecutables y utilicen exclusivamente la API pública instalada.
5. La instalación e integración mediante CMake funcionen desde proyectos independientes.
6. La matriz obligatoria de CI haya finalizado satisfactoriamente.
7. Se cumplan los criterios de testing, seguridad y trazabilidad definidos en esta especificación.
8. No existan defectos críticos o bloqueantes conocidos.
9. Se haya generado y verificado una primera release versionada y distribuible, conforme a los criterios de distribución y al Definition of Done.

La aceptación del MVP requiere evidencia verificable del cumplimiento de estos criterios.

## 22. Roadmap

Las siguientes funcionalidades quedan fuera del alcance del MVP y podrán evaluarse para versiones futuras:

- Formato JSON.
- Logging asíncrono.
- Rotación de archivos.
- Sinks remotos y syslog.
- Integración Java.
- Métricas de rendimiento.
- Sistema general de plugins.

Su priorización considerará el valor para los consumidores, la complejidad de implementación, el costo de mantenimiento, la portabilidad, la seguridad y la compatibilidad.

La inclusión de cualquier funcionalidad futura requerirá análisis de impacto y aprobación previa. Su incorporación deberá actualizar los requisitos, el diseño, las pruebas y la documentación afectados.

El roadmap expresa posibilidades de evolución y no constituye un compromiso de implementación ni modifica el alcance aprobado del MVP.