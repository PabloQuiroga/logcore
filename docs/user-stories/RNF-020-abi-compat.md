# RNF-020 — Compatibilidad ABI

## Metadatos

- **Requisito:** RNF-020
- **Fuente:** `docs/specification.md` §13 (RNF-020)
- **Estado:** Implementada (CI verde, mergeada en develop, PR #56)
- **Rama:** `rnf/RNF-020-abi-compat`
- **Diseño:** `docs/abi/README.md`
- **ADR:** —
- **Tests/Evidencia:** `scripts/abi-check.sh --check` (abidiff), CI job `abi (linux-gcc, shared)`

## Historia de usuario

Como mantenedor de LogCore,
quiero verificar automáticamente la compatibilidad ABI de la biblioteca compartida,
para evitar rupturas binarias inadvertidas en releases compatibles.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] Baseline ABI inicial versionada (`abi/linux-x86_64-gcc.major0.xml`) para lane Linux x86_64/GCC.
- [x] Script `scripts/abi-check.sh` genera baseline y compara ABI (abidw/abidiff).
- [x] CI job `abi` falla ante cambios ABI incompatibles.
- [x] Limitaciones por plataforma/toolchain documentadas (`docs/abi/README.md`).
- [ ] Lanes macOS/Windows (pendientes; limitación documentada).
- [ ] Proceso de actualización de baseline ligado a release aprobada (documentado; pendiente aplicar en primera release).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Comparación ABI shared lib vs baseline | ABI/CI | RNF-020 | Pasando | `scripts/abi-check.sh --check` (linux-gcc, docker/local CI). |

## Consideraciones

- Línea 0.x sin release publicada: baseline inicial sembrada desde estado aprobado de `develop`; actualización solo en release aprobada.
- `abidiff` bit 1 (incompatible) bloquea; cambios compatibles/harmless se reportan pero no bloquean este corte.
