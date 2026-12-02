# ADR-0005: Formato de registro fijo, timestamp UTC único y escape

- **Estado:** Accepted
- **Fecha:** 2026-12-02
- **Requisitos afectados:** RF-009, RF-010

> Este ADR no introduce una decisión nueva: registra como decisión de arquitectura el contrato de formato de registro ya normado en `docs/specification.md` RF-009, RF-010, §8 paso 16 y §17.3. El rationale se deriva de esas secciones; no proviene de una evaluación externa.

## Contexto

Todos los Sinks aplicables reciben el mismo registro. Para que el comportamiento sea predecible, portable y verificable por tests, la especificación necesita un formato textual estable, una fuente temporal común por registro y reglas de escape que impidan que el contenido altere visualmente la estructura del log.

El formato también tiene implicaciones de seguridad: saltos de línea, retornos de carro u otros caracteres de control en el nombre del Logger o en el mensaje podrían falsificar visualmente registros si no se representan de forma determinista.

Las fuerzas relevantes son: estabilidad del contrato observable, portabilidad, ausencia de configuración de formato en el MVP, consistencia entre Sinks y prevención de falsificación visual.

## Decisión

1. Todos los Sinks aplicables reciben el mismo registro formateado (RF-009).
2. La estructura del registro es:
   `TIMESTAMP [LEVEL] [LOGGER_NAME] MESSAGE` (RF-009).
3. El campo `[LOGGER_NAME]` es opcional; cuando no existe nombre, se omite completamente ese campo (RF-009).
4. El timestamp es UTC ISO 8601, con tres dígitos para milisegundos, sin garantizar resolución real de un milisegundo; proviene de un reloj de pared, no monotónico (RF-009).
5. Se obtiene un único timestamp UTC por registro y se comparte entre todos los Sinks que lo reciben (§8 paso 16, RF-009).
6. El nivel se representa en mayúsculas (RF-009).
7. Cada registro es una línea física con un único `\n` final (RF-009).
8. Los elementos estructurales del registro (timestamp, delimitadores y nivel) usan caracteres ASCII; los bytes no ASCII del nombre del Logger y del mensaje se preservan sin conversión (RF-009).
9. El formato no es configurable en el MVP (RF-009).
10. Se escapan los bytes de control y la barra invertida en el nombre del Logger y en el mensaje, con la siguiente representación determinista (RF-010):

    | Byte original | Representación |
    |---|---|
    | `\` (`0x5C`) | `\\` |
    | LF (`0x0A`) | `\n` |
    | CR (`0x0D`) | `\r` |
    | TAB (`0x09`) | `\t` |
    | NUL (`0x00`) | `\x00` |
    | C0 `0x01`–`0x1F` y DEL `0x7F` | `\xNN` |

11. Los bytes `0x80`–`0xFF` se conservan sin modificación, independientemente de la codificación (RF-010).
12. Los escapes hexadecimales tienen exactamente dos dígitos; si el byte siguiente es un dígito hexadecimal, se inserta `;` inmediatamente después del escape para evitar ambigüedades (RF-010).
13. El escape se aplica antes de distribuir el registro, de forma consistente en todos los Sinks, sin modificar los datos originales del consumidor (§17.3).
14. La representación escapada forma parte del registro final y está sujeta a las limitaciones de representación, memoria y prevención de overflow de RF-012 (§17.3).

## Alternativas consideradas

- **Formato configurable en el MVP.** Descartada: RF-009 establece que el formato no es configurable en el MVP.
- **Timestamp por Sink o por escritura.** Descartada: RF-009 y §8 exigen un único timestamp UTC por registro, compartido por todos los Sinks.
- **Reloj monotónico.** Descartada: RF-009 especifica reloj de pared, no monotónico.
- **No escapar caracteres de control.** Descartada: RF-010 y §17.3 exigen escape para evitar falsificación visual y mantener representación determinista.
- **Convertir o normalizar bytes no ASCII.** Descartada: RF-009 exige preservar bytes no ASCII sin conversión.

Estas alternativas se enumeran por incompatibilidad con la especificación; no se registra una evaluación empírica que no haya ocurrido.

## Consecuencias

- **Positivas:**
  - Contrato textual estable y verificable por pruebas.
  - Mismo registro y mismo timestamp para todos los Sinks aplicables.
  - Reducción del riesgo de falsificación visual por caracteres de control.
  - Compatibilidad con contenido de bytes arbitrarios sin imponer una codificación.
- **Negativas / costos:**
  - No hay personalización de formato en el MVP.
  - El escape incrementa el tamaño del registro y puede afectar a los límites de RF-012.
  - El reloj de pared puede presentar saltos o no tener resolución real de milisegundo.
  - La preservación de bytes `0x80`–`0xFF` deja la interpretación de codificación al consumidor.
- **Seguimiento:**
  - Implementar la construcción del registro con timestamp único y escape antes de la distribución.
  - Probar formato con y sin nombre de Logger, escapes de control, NUL, `;` de desambiguación y preservación de bytes no ASCII.
  - Enlazar este ADR en la columna `ADR` de `docs/traceability.md` para `RF-009` y `RF-010`.
