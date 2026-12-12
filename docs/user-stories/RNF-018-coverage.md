# RNF-018 — Cobertura

## Metadatos

- **Requisito:** RNF-018
- **Fuente:** `docs/specification.md` §13 (RNF-018)
- **Estado:** Implementada (CI verde, mergeada en develop, PR #54)
- **Rama:** `rnf/RNF-018-coverage`
- **Diseño:** `docs/design/core-logger.md`
- **ADR:** —
- **Tests:** suite CTest completa con instrumentación de cobertura

## Historia de usuario

Como mantenedor de LogCore,
quiero generar reportes de cobertura del código propio,
para identificar caminos no ejercitados y sostener el objetivo de calidad.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] Opción CMake `LOGCORE_ENABLE_COVERAGE` (GCC/Clang, gcov-style) para instrumentar build de tests.
- [x] Script local `scripts/coverage-local.sh` genera reporte filtrado (excluye `third_party/` y `tests/`).
- [x] Job CI `coverage` (linux-gcc) ejecuta tests y publica artifact con `coverage.filtered.info` y `summary.txt`.
- [ ] Cobertura MSVC (Code Coverage) cuando esté disponible (pendiente).
- [ ] Gate de porcentaje (no exigido por spec; se publica reporte).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Build+tests instrumentados con `--coverage` | infra/CI | RNF-018 | Pasando | CI job `coverage` (linux-gcc) + script local. |

## Consideraciones

- La cobertura no se combina con `LOGCORE_SANITIZERS` en este corte.
- Se excluyen `tests/` y `third_party/` del reporte para reflejar código propio de LogCore.
