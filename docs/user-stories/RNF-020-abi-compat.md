# RNF-020 — Compatibilidad ABI

## Metadatos

- **Requisito:** RNF-020
- **Fuente:** `docs/specification.md` §13 (RNF-020)
- **Estado:** Implementada (CI verde, mergeada en develop, PR #56); baselines major1 preparadas para 1.0.0
- **Rama:** `rnf/RNF-020-abi-compat`
- **Diseño:** `docs/abi/README.md`
- **ADR:** —
- **Tests/Evidencia:** `scripts/abi-check.sh --check` (abidiff), CI jobs `abi (linux-gcc, shared)`, `abi-symbols (macos-appleclang, shared)`, `abi-symbols (windows-msvc, shared)`

## Historia de usuario

Como mantenedor de LogCore,
quiero verificar automáticamente la compatibilidad ABI de la biblioteca compartida,
para evitar rupturas binarias inadvertidas en releases compatibles.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] Baseline ABI major1 versionada (`abi/linux-x86_64-gcc.major1.xml`) para lane Linux x86_64/GCC.
- [x] Baselines de símbolos major1 versionadas para macOS arm64/AppleClang y Windows x86_64/MSVC.
- [x] Script `scripts/abi-check.sh` genera baseline y compara ABI (abidw/abidiff).
- [x] CI falla ante cambios ABI incompatibles/símbolos removidos o añadidos según lane.
- [x] Limitaciones por plataforma/toolchain documentadas (`docs/abi/README.md`).
- [x] Prueba de compatibilidad binaria: consumidor compilado contra headers de referencia enlazado con biblioteca candidata (`scripts/abi-compat-smoke.sh`, job CI `abi-compat`).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Comparación ABI shared lib vs baseline | ABI/CI | RNF-020 | Pasando | `scripts/abi-check.sh --check` (linux-gcc, docker/local CI). |

## Consideraciones

- `major0` se mantiene como referencia histórica de la serie 0.x; `major1` es la baseline activa para el gate de CI.
- La baseline `major1` se sembró desde el estado aprobado de `develop` previo a 1.0.0; se actualizará solo como parte de una release aprobada.
- `abidiff` bit 1 (incompatible) bloquea; cambios compatibles/harmless se reportan pero no bloquean este corte.
- Burn-in 0.x: se aceptó excepción documentada (v0.1.0 + v0.2.0 publicadas, gates verdes) para declarar 1.0.0 (decisión de planificación).
