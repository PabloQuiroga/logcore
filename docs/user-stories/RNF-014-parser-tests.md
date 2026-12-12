# RNF-014 — Pruebas del parser

## Metadatos

- **Requisito:** RNF-014
- **Fuente:** `docs/specification.md` §13 (RNF-012/RNF-014), §11 (RF-011)
- **Estado:** Implementada (CI verde, mergeada en develop, PR #49)
- **Rama:** `rnf/RNF-014-parser-tests`
- **Diseño:** `docs/design/core-logger.md`
- **ADR:** [ADR-0004](../adr/0004-format-validation-before-vsnprintf.md)
- **Tests:** `tests/unit/test_format_printf.c` (CTest: `format_printf`, labels `unit;RF-011`)

## Historia de usuario

Como mantenedor de LogCore,
quiero pruebas robustas del parser de formato printf,
para detectar regresiones en la validación sintáctica y evitar comportamientos indefinidos ante entradas malformadas.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] Casos válidos cubren conversiones ISO C17 soportadas, flags, width/precision (`*`), longitudes y secuencias `%%`.
- [x] Casos inválidos cubren `%n`, argumentos posicionales `$`, especificadores incompletos/truncados y conversiones desconocidas.
- [x] Fuzz-lite determinista con cadenas aleatorias no provoca crash y produce un resultado de parser válido.
- [x] La suite existente pasa bajo ASan/UBSan (RNF-012).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Conversiones/flags/width/precision/longitud/`%%` aceptados | unit | RNF-014, RF-011 | Pasando | `test_accepts_all_supported_conversions_and_percent_sequences`. |
| Formatos inválidos/incompletos/prohibidos rechazados | unit | RNF-014, RF-011 | Pasando | `test_rejects_invalid_incomplete_and_prohibited_formats`. |
| Fuzz-lite determinista (2000 cadenas) sin crash | unit/robustez | RNF-014 | Pasando | `test_parser_fuzz_deterministic_no_crash`. |

## Consideraciones

- Las pruebas ejercen el parser a través de `logcore_logger_log` (validación antes de formatear), manteniendo el contrato público.
- No se modifica el parser ni la gramática aceptada.
