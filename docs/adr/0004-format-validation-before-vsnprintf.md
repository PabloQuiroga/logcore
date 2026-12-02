# ADR-0004: Validación sintáctica de formato antes de `vsnprintf()`

- **Estado:** Accepted
- **Fecha:** 2026-12-02
- **Requisitos afectados:** RF-011, RF-012, RNF-014

> Este ADR no introduce una decisión nueva: registra como decisión de arquitectura el modelo de validación de formato ya normado en `docs/specification.md` RF-011, RF-012, §8 y §17.2. El rationale se deriva de esas secciones; no proviene de una evaluación externa.

## Contexto

La API de logging acepta formatos compatibles con `printf` y argumentos variádicos. En C17, los argumentos variádicos no transportan información de tipo y la cadena de formato puede contener construcciones peligrosas (`%n`), extensiones no portables (formatos posicionales, extensiones GNU/POSIX) o especificadores inválidos.

La especificación exige que LogCore no interprete el contenido del mensaje como un segundo formato (§17.2) y que el consumidor proporcione explícitamente la cadena de formato. También exige ausencia de límites artificiales de tamaño, uso de la longitud devuelta por `vsnprintf()`, verificación de overflow y prohibición de truncamiento silencioso (RF-012).

Las fuerzas relevantes son: seguridad del formateo, portabilidad entre toolchains, ausencia de dependencias externas en runtime (RNF-013) y detección temprana de formatos no aceptados antes de asignar memoria o invocar callbacks.

## Decisión

1. Se implementa un parser interno que inspecciona la cadena de formato antes del filtrado del mensaje (RF-011, §8 paso 7).
2. El parser valida únicamente la sintaxis; no asigna memoria, no evalúa argumentos variádicos y no ejecuta conversiones (RF-011, §8).
3. El parser reconoce la gramática de formatos definida por ISO C17 y detecta:
   - especificadores incompletos;
   - modificadores de longitud sin conversión;
   - combinaciones sintácticamente inválidas;
   - `%n`;
   - referencias posicionales;
   - `%%` correctamente reconocido (RF-011).
4. No se admiten extensiones GNU, POSIX ni de compiladores (RF-011).
5. Un formato que no cumple estas reglas se rechaza con `LOG_RESULT_INVALID_FORMAT` antes de ejecutar `vsnprintf()`, reservar memoria, obtener timestamp, construir el registro o distribuirlo (§8 pasos 8, 13–16).
6. El parser no valida la compatibilidad entre tipos de argumentos y especificadores; esa responsabilidad corresponde al consumidor (RF-011, §17.2).
7. Los argumentos `%s` deben ser punteros válidos, no `NULL` y apuntar a cadenas terminadas en NUL (RF-011).
8. La longitud del mensaje formateado se obtiene de la longitud devuelta por `vsnprintf()`; nunca de `strlen()` (RF-012).
9. El terminador NUL no forma parte del registro (RF-012).
10. Se comprueba la representabilidad de longitudes en `size_t` y en el valor `int` devuelto por `vsnprintf()`, y se verifica overflow en todos los cálculos y expansiones, incluida la reserva para terminadores (RF-012, §8 paso 14).
11. No existe límite artificial ni máximo configurable de tamaño; los límites son recursos disponibles, representación de tipos y restricciones de plataforma (RF-012).
12. No se permite truncamiento silencioso: si no se puede completar formateo o expansión, se informa el error y no se distribuye un registro incompleto (RF-012).
13. No se realizan cambios globales de locale; la representación de datos formateados puede depender del locale del proceso (RF-011).
14. El contenido del mensaje no se interpreta como un segundo formato (§17.2).

## Alternativas consideradas

- **Confiar únicamente en `vsnprintf()` sin parser previo.** Descartada: no permite rechazar `%n`, formatos posicionales, extensiones ni combinaciones inválidas con `LOG_RESULT_INVALID_FORMAT`, y contradice RF-011 y §8.
- **Parser que asigne memoria para representar el formato.** Descartada: RF-011 y §8 exigen que el parser no realice asignaciones.
- **Parser que valide tipos de argumentos variádicos.** Descartada: C17 no expone esos tipos en la llamada; la spec asigna esa responsabilidad al consumidor (RF-011, §17.2).
- **Imponer un tamaño máximo configurable de mensaje.** Descartada: RF-012 prohíbe límites artificiales.
- **Usar `strlen()` para calcular la longitud formateada.** Descartada: RF-012 exige usar el valor devuelto por `vsnprintf()`.

Estas alternativas se enumeran por incompatibilidad con la especificación; no se registra una evaluación empírica que no haya ocurrido.

## Consecuencias

- **Positivas:**
  - Rechazo temprano de formatos peligrosos o no portables antes de asignar memoria o invocar callbacks.
  - Cumplimiento de la gramática ISO C17 sin dependencias externas.
  - Cálculo de tamaño basado en la longitud real devuelta por `vsnprintf()`, con verificación de overflow.
  - El consumidor conserva la responsabilidad explícita sobre los tipos de argumentos.
- **Negativas / costos:**
  - Doble recorrido del formato: validación sintáctica y posterior formateo.
  - El parser debe cubrir de forma exhaustiva la gramática C17 y las construcciones prohibidas.
  - No se detectan incompatibilidades entre especificadores y tipos de argumentos.
  - Requiere pruebas específicas del parser para cada construcción aceptada y rechazada.
- **Seguimiento:**
  - Implementar el parser sin asignaciones ni evaluación de argumentos.
  - Probar `%n`, posicionales, extensiones, especificadores incompletos, modificadores sin conversión, combinaciones inválidas y `%%`.
  - Probar ausencia de truncamiento y detección de overflow en cálculos de tamaño.
  - Enlazar este ADR en la columna `ADR` de `docs/traceability.md` para `RF-011`, `RF-012` y `RNF-014`.
