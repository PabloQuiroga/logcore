# RNF-012 — Sanitizadores

## Metadatos

- **Requisito:** RNF-012
- **Fuente:** `docs/specification.md` §13 (RNF-012)
- **Estado:** Implementada (CI local verde; PR #48 CI verde, pendiente merge)
- **Rama:** `rnf/RNF-012-sanitizers`
- **Diseño:** `docs/design/core-logger.md`, `docs/design/platform.md`
- **ADR:** —
- **Tests:** suite CTest completa bajo sanitizers (CTest labels existentes)

## Historia de usuario

Como mantenedor de LogCore,
quiero ejecutar la suite con sanitizers soportados (ASan/UBSan y TSan cuando sea viable),
para detectar errores de memoria, comportamiento indefinido y data races como parte de la validación.

## Criterios de aceptación

Referencian los contratos normativos de la especificación; no los reemplazan.

- [x] Opción CMake `LOGCORE_SANITIZERS` para habilitar `address`, `undefined`, `address;undefined` o `thread` (GCC/Clang/AppleClang; MSVC rechazado en esta configuración).
- [x] Job CI `sanitizers` ejecuta ASan+UBSan (Linux gcc/clang, macOS AppleClang) y TSan (Linux clang) en Debug/shared=OFF.
- [x] Script local `scripts/ci-local.sh --sanitizers <asan-ubsan|tsan>` soporta ejecución local.
- [x] La suite CTest existente pasa bajo ASan+UBSan y TSan.
- [ ] Ausencia de soporte por plataforma/compilador documentada cuando aplique (MSVC pendiente de evaluar).

## Cobertura de test

| Caso | Tipo | Requisito | Estado | Notas |
|---|---|---|---|---|
| Suite CTest completa bajo ASan+UBSan | sanitizers/CI | RNF-012 | Pasando | CI job `sanitizers` (linux-gcc, linux-clang, macos-appleclang) y local macOS. |
| Suite CTest completa bajo TSan | sanitizers/CI | RNF-012 | Pasando | CI job `sanitizers` (linux-clang) y local macOS. |

## Consideraciones

- TSan detectó un data race en `tests/unit/test_logger_name.c` (flags compartidos); se corrigió usando atomics (incluido en PR #48).
- LSan en Linux detectó un leak intencional en un test de logger FAULTED; se ajustó el test para liberar la asignación.
- TSan no se combina con ASan/UBSan; se ejecuta en job separado.
