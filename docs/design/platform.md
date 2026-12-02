# Diseño de la capa Platform

## Metadatos

- **Estado:** diseño conceptual previsto. **No implementado.**
- **Fuente de verdad:** `docs/specification.md` v1.0 (baseline aprobada).
- **Alcance:** capa Platform descrita en `docs/specification.md` §10.3 y §10.4.
- **Evidencia de estado:** el repositorio no contiene `include/logcore/`, `src/`, `tests/`, `CMakeLists.txt` ni workflows de CI. Este documento describe el diseño derivado de la especificación, no código existente.
- **Convención:** `docs/design/README.md`.

Este artefacto no reemplaza la especificación ni introduce decisiones nuevas. Organiza el contenido normativo de Platform y deja explícitos los puntos que la especificación todavía no fija.

## 1. Propósito y límites

Platform provee las abstracciones necesarias para interactuar con recursos y servicios del sistema operativo, sin implementar reglas de negocio (§10.1, §10.2).

Queda dentro de Platform:

- Sincronización: inicialización, adquisición, espera, liberación y destrucción de mutex.
- Estado atómico del ciclo de vida del Logger.
- Admission gate para coordinar adquisición y liberación.
- Obtención de timestamps UTC.
- Operaciones de filesystem.
- Normalización y resolución de rutas.
- Registro global de rutas reservadas.
- Escritura, flush y cierre de archivos.
- Sincronización compartida de `ConsoleSink` y del registro de rutas de `FileSink`.
- Recursos globales del proceso.

Queda fuera:

- Reglas de negocio, filtrado, formato y distribución (Core).
- La implementación concreta de los Sinks (Sinks).
- Utilidades privadas de memoria y parser (Internal).

## 2. Servicios de Platform

| Servicio | Responsabilidad | Referencia |
|---|---|---|
| Mutex | Inicializar, adquirir de forma no bloqueante, esperar, liberar y destruir el mutex del Logger y los mutex internos de Sinks. | §10.3 |
| Estado de ciclo de vida | Consultar y actualizar atómicamente `ACTIVE`, `DESTROYING`, `DESTROYED` y `FAULTED`. | §10.3 |
| Admission gate | Coordinar adquisición y liberación del mutex, exclusivo durante cada procedimiento. | §10.3 |
| Clock | Obtener un timestamp UTC de reloj de pared. | RF-009, §10.3 |
| FileSystem | Abrir, escribir bytes explícitos, detectar escrituras parciales, flush y cerrar. | §10.3 |
| Path | Normalizar y resolver rutas a forma absoluta. | RF-007, §10.3 |
| Registro de rutas | Mantener sincronizado el conjunto de rutas reservadas por `FileSink`. | RF-007, §10.3 |
| Sincronización compartida | Serializar escritura y vaciado entre instancias de `ConsoleSink`. | RF-006, §9.2 |
| Recursos globales | Inicialización segura ante concurrencia, sin publicación parcial. | §10.3 |
| Dependencias sustituibles | Clock, FileSystem, mutex instrumentado y Allocator para testing. | §10.4 |

## 3. Modelo de estados del Logger

Estados (§10.3):

- `ACTIVE`: operativo.
- `DESTROYING`: destrucción iniciada; no se admiten nuevas adquisiciones.
- `DESTROYED`: destrucción completada; el objeto deja de ser utilizable.
- `FAULTED`: estado terminal por fallo de sincronización; no recuperable en el MVP.

Reglas:

- El estado es independiente del mutex que protege las estructuras internas.
- Las transiciones son monotónicas; no restauran estados anteriores.
- La actualización se realiza mediante operaciones atómicas.
- No se exige que las operaciones atómicas sean lock-free.
- El admission gate y los estados atómicos no requieren recursos externos para inicializarse o destruirse.
- `FAULTED` no se recupera: el Logger y sus recursos permanecen retenidos hasta el fin del proceso.
- `logcore_logger_destroy()` no adquiere el mutex; consulta el estado atómicamente y establece `DESTROYING` solo desde `ACTIVE`, sin sobrescribir `FAULTED` ni `DESTROYED`.
- El admission gate permanece disponible durante `DESTROYING` para permitir liberaciones en curso.

## 4. Protocolo de adquisición del mutex

Procedimiento normativo (§10.3):

1. Obtener acceso exclusivo al admission gate.
2. Comprobar que el Logger está en `ACTIVE`.
3. Intentar adquirir el mutex de forma no bloqueante.
4. Liberar el admission gate independientemente del resultado del intento.
5. Si el mutex está ocupado, realizar una espera controlada e interrumpible antes de reintentar.

Reglas:

- La espera debe poder interrumpirse cuando el estado deja de ser `ACTIVE`.
- Una vez adquirido el mutex, se debe comprobar nuevamente el estado antes de acceder a estructuras protegidas.
- Una comprobación `ACTIVE` previa a la adquisición no autoriza el acceso.
- Si el estado deja de ser `ACTIVE` después de adquirir el mutex, no se accede a las estructuras protegidas y se libera el mutex por el procedimiento establecido.
- Resultados: `ACTIVE` + mutex adquirido → continuar; `DESTROYING`/`DESTROYED` → no acceder; `FAULTED` → error de infraestructura; error de Platform → `LOG_STATUS_PLATFORM_FAILURE`.

## 5. Protocolo de liberación y admission gate

Procedimiento normal (§10.3):

1. Obtener acceso exclusivo al admission gate.
2. Liberar el mutex.
3. Liberar el admission gate.

Reglas:

- El admission gate coordina adquisición y liberación para evitar una nueva adquisición durante una liberación.
- El gate permanece disponible en `DESTROYING`; el estado impide nuevas adquisiciones.
- Si falla la liberación del mutex, se establece atómicamente `FAULTED` mientras se mantiene el acceso exclusivo al gate.
- El gate no vuelve a habilitarse después de `FAULTED`.
- Si no se puede obtener el gate durante la liberación, se conserva el mutex y se establece `FAULTED` mediante el mecanismo atómico independiente.
- La operación que conserva el mutex no abandona el procedimiento ni libera recursos dependientes hasta completar la liberación o dejar el Logger en `FAULTED`.

## 6. Errores de sincronización

- Errores de inicialización, adquisición o espera → `LOG_STATUS_PLATFORM_FAILURE`.
- Error de liberación → Logger en `FAULTED`.
- Error de destrucción del mutex → debe quedar inicializado y reutilizable para reintentar.
- Si no se puede garantizar mutex válido y reutilizable tras un error de destrucción → `FAULTED`, conservar puntero y recursos, sin reintento.
- Si falla la inicialización del mutex → debe quedar sin inicializar y sus recursos deben poder liberarse de forma segura.
- Un Logger en `FAULTED` no permite nuevas operaciones sobre estructuras protegidas.
- La destrucción de un Logger en `FAULTED` devuelve `LOG_STATUS_PLATFORM_FAILURE` y conserva el objeto y sus recursos.
- Un error de liberación del mutex prevalece sobre el resultado de procesamiento anterior y conserva los diagnósticos.

## 7. Recursos globales

Requisitos (§10.3):

- Inicialización segura ante accesos concurrentes.
- Sin publicación de estados parcialmente inicializados.
- Un error de inicialización no deja recursos globales parcialmente publicados.
- Permanecen disponibles durante toda la vida del proceso.
- No requieren operación pública de shutdown.
- No se destruyen mientras existan instancias de Logger o Sink que dependan de ellos.
- El registro global de rutas reservadas está sincronizado.
- La reserva de una ruta se libera cuando la destrucción del `FileSink` correspondiente se completa.

## 8. Operaciones de archivos

Platform debe permitir (§10.3):

- Abrir archivos en modo binario.
- Abrir en modo append o truncate según el `FileSink`.
- Escribir una cantidad explícita de bytes.
- Detectar escrituras parciales.
- Ejecutar flush.
- Cerrar archivos.

Reglas:

- Las escrituras usan longitudes explícitas; no dependen de terminación NUL.
- No se garantiza persistencia física mediante `fsync` ni equivalente.
- Los errores ordinarios de escritura y flush se informan como fallos del Sink.
- Los errores de cierre se tratan según el contrato de destrucción del `FileSink` (§5.7.3).
- Los errores de sincronización de Platform y los que impiden liberar recursos internos de forma segura no se clasifican como simples fallos de escritura o flush.

## 9. Inyección de dependencias

Dependencias sustituibles (§10.4):

- Clock.
- FileSystem.
- Implementación instrumentada de mutex.
- Allocator.

Reglas:

- Son privadas y exclusivas de implementación y testing.
- No forman parte de la API pública ni se exportan como símbolos.
- Se configuran antes de crear cualquier instancia de LogCore.
- No se modifican mientras existan instancias activas que las usen.
- Deben permanecer válidas durante todo el ciclo de vida de las instancias que dependan de ellas.

## 10. Plataformas objetivo

Objetivo de portabilidad (RNF-001): macOS, Linux y Windows. La compatibilidad real queda condicionada a la validación en CI por plataforma y toolchain; ninguna plataforma se considera validada hasta que sus compilaciones y pruebas finalicen correctamente.

Matriz prevista (§13.1):

| Plataforma | Compiladores |
|---|---|
| macOS | Apple Clang |
| Linux | GCC y Clang |
| Windows | MSVC |

Se prevén configuraciones Debug y Release, bibliotecas estáticas y compartidas, y consumidores ISO C17 y C++11. Nada de esto está validado todavía: no existe CI.

## 11. Decisiones ya fijadas por la especificación

- Core no usa directamente pthreads, Windows API ni APIs de Apple (§10.3).
- El estado del ciclo de vida es atómico e independiente del mutex (§10.3).
- La adquisición usa intentos no bloqueantes y espera controlada e interrumpible (§10.3).
- El admission gate es exclusivo y no se rehabilita tras `FAULTED` (§10.3).
- `FAULTED` es terminal y conserva recursos hasta el fin del proceso (§10.3).
- Los recursos globales no requieren shutdown público (§10.3).
- Las escrituras de archivos usan longitudes explícitas y no garantizan `fsync` (§10.3).
- Las dependencias sustituibles son privadas y se configuran antes de crear instancias (§10.4).

## 12. Aspectos no definidos (resolver antes de implementar)

La especificación no fija estos puntos. No se asumen en este diseño:

1. **Primitivas concretas por plataforma:** no se define el mecanismo POSIX, Windows o Apple para mutex, atómicos o espera.
2. **Algoritmo y parámetros de la espera controlada:** la spec exige espera interrumpible, pero no fija backoff, intervalo ni límite.
3. **Representación del registro global de rutas reservadas:** estructura, capacidad y crecimiento no definidos.
4. **Mecanismo de configuración de las dependencias inyectables:** no se define si es API interna, compilación condicional u otro.
5. **Orden exacto de inicialización de recursos globales:** no detallado.
6. **Fuente de reloj y resolución del timestamp:** la spec exige reloj de pared UTC, pero no fija la API de plataforma.
7. **Algoritmo concreto de normalización de rutas:** reglas semánticas definidas, implementación no.
8. **Firmas y ABI de las interfaces internas de Platform:** no definidas.
9. **Mapeo de errores nativos a `platform_error_code`:** no fijado.
10. **Estrategia de sincronización compartida de `ConsoleSink`:** no se define si es un mecanismo único o uno por flujo.

Estos puntos deben resolverse en el diseño de implementación o en un ADR antes de escribir código, sin contradecir la especificación.

## 13. Trazabilidad

| Área de diseño | Requisitos | Estado |
|---|---|---|
| Portabilidad y matriz de plataformas | RNF-001 | Pendiente |
| ISO C17 estricto | RNF-002 | Pendiente |
| Compatibilidad de cabeceras con C++ | RNF-003 | Pendiente |
| Símbolos internos no exportados | RNF-006 | Pendiente |
| Sin dependencias externas en runtime | RNF-013 | Pendiente |
| Concurrencia y sincronización | RNF-015 | Pendiente |
| Compatibilidad ABI | RNF-020 | Pendiente |
| Ciclo de vida y destrucción | RF-015 | Pendiente |
| Distribución y orden | RF-005 | Pendiente |

La matriz completa y su estado verificable viven en `docs/traceability.md`. Este documento no marca ningún requisito como implementado.

## 14. Estado de implementación

- No hay código de Platform ni headers internos.
- No hay pruebas que verifiquen este diseño.
- No hay evidencia de CI ni plataforma validada.
- Este artefacto es una guía de implementación derivada de la especificación, no una prueba de funcionamiento.

Cuando exista implementación, este documento deberá actualizarse para distinguir lo realmente implementado de lo previsto, y la columna `Diseño` de `docs/traceability.md` deberá enlazarlo.
