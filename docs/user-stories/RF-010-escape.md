# RF-010 — Escape de contenido

## Metadatos

- **Requisito:** RF-010
- **Fuente:** `docs/specification.md` §4 (RF-010), §4 (RF-009, RF-004), §8
- **Estado:** Implementada (CI verde, pendiente de merge a develop)
- **Rama:** `rf/RF-010-escape`
- **Diseño:** `docs/design/formatting.md`
- **ADR:** —
- **Tests:** `tests/unit/test_escape.c` (CTest: `escape`, labels `unit;RF-010`)

## Historia de usuario

Como mantenedor de LogCore,
quiero escapar bytes de control y barras invertidas en nombre y mensaje,
para que cada registro sea una línea física inequívoca y segura al construir la salida.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] **CA-1:** barra invertida (`0x5C`) se escapa como `\\`.
- [x] **CA-2:** `\n` (`0x0A`), `\r` (`0x0D`) y `\t` (`0x09`) se escapan como `\n`, `\r`, `\t`.
- [x] **CA-3:** NUL interno (`0x00`) se escapa como `\x00`.
- [x] **CA-4:** otros bytes C0 (`0x01`–`0x1F`) y DEL (`0x7F`) se escapan como `\xNN` con dos dígitos hexadecimales.
- [x] **CA-5:** bytes `0x80`–`0xFF` se preservan sin modificación.
- [x] **CA-6:** cuando el byte siguiente al escape hex es un dígito hexadecimal ASCII, se inserta `;` inmediatamente después del escape.
- [x] **CA-7:** la operación acepta longitud explícita (puede contener NUL interno) y no usa `strlen()` para determinar el contenido a escapar.
- [x] **CA-8:** si el buffer de salida es insuficiente, no se produce truncamiento silencioso; se reporta tamaño requerido/error según contrato interno.

## Análisis detallado de cambios incluidos

- **Internal:** agregar utilidad interna de escape (header + implementación) para uso por el formateo de registro (RF-009).
- **Testing:** `tests/unit/test_escape.c` con casos por cada clase de byte, ambigüedad `;`, NUL interno, bytes altos y buffer insuficiente.
- **Sin cambios de API pública.**

## Fuera de alcance

- Construcción del registro completo (RF-009).
- Aplicación al nombre del logger en el flujo de log real (se integrará con RF-009/RF-003 pipeline).
- Validación UTF-8 (no requerida por spec).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Escapa barra invertida | unit | RF-010 | Pasando | `\` -> `\\`. |
| Escapa LF/CR/TAB | unit | RF-010 | Pasando | Secuencias C cortas. |
| Escapa NUL interno | unit | RF-010 | Pasando | Entrada con longitud explícita; conserva semántica `;` por ambigüedad. |
| Escapa C0 y DEL como `\xNN` | unit | RF-010 | Pasando | Cubre 0x01-0x1F,0x7F. |
| Preserva ASCII imprimible y 0x80-0xFF | unit | RF-010 | Pasando | Sin modificación. |
| Inserta `;` cuando sigue dígito hex | unit | RF-010 | Pasando | Ej. 0x01 + `A/a/9/F`. |
| No inserta `;` cuando sigue no-hex | unit | RF-010 | Pasando | Ej. 0x01 + `G/g///:`. |
| Calcula tamaño requerido / buffer insuficiente | unit | RF-010 | Pasando | `BUFFER_TOO_SMALL`, sin escritura parcial. |
| Entrada vacía | unit | RF-010 | Pasando | `len==0` devuelve OK y required 0. |

## Consideraciones futuras

- **RF-009:** usará esta utilidad para nombre y mensaje antes de distribuir.
- **RF-012:** los cálculos de tamaño deben detectar overflow cuando se integre al formateo.
