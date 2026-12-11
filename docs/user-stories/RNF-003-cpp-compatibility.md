# RNF-003 — Compatibilidad C++

## Metadatos

- **Requisito:** RNF-003
- **Fuente:** `docs/specification.md` §10 (RNF-003)
- **Estado:** Implementada (CI verde, mergeada en develop, PR #52)
- **Rama:** `rnf/RNF-003-cpp-compatibility`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/platform.md`
- **ADR:** —
- **Tests:** `tests/smoke/smoke_c.c` (CTest: `smoke_c`), `tests/smoke/smoke_cpp.cpp` (CTest: `smoke_cpp`) — labels `unit;smoke;RNF-003`

## Historia de usuario

Como consumidor C++ de LogCore,
quiero incluir y enlazar los headers públicos desde C++,
para integrar la biblioteca en proyectos C++ sin wrappers adicionales.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] Los headers públicos compilan en un translation unit C++ (`smoke_cpp.cpp`).
- [x] El ejecutable C++ enlaza contra `LogCore::LogCore` y ejecuta un flujo mínimo (create/add/log/destroy).
- [x] El smoke C equivalente compila/enlaza (control).
- [ ] Verificación explícita de `extern "C"` en todos los headers públicos (cubierta por compilación/enlace C++; revisión documental implícita).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Smoke C compila/enlaza/ejecuta flujo mínimo | smoke | RNF-003 | Pasando | `smoke_c`. |
| Smoke C++ compila/enlaza/ejecuta flujo mínimo | smoke | RNF-003 | Pasando | `smoke_cpp` (C++17). |

## Consideraciones

- La implementación sigue siendo C17; solo se valida compatibilidad de consumo desde C++.
- No se usan excepciones en el smoke; RNF-003 exige que excepciones C++ no atraviesen la API C.
