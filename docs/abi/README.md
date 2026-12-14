# ABI compatibility (RNF-020)

## Scope

- **Supported full lane (abidiff/libabigail):** Linux x86_64, GCC, shared library (`liblogcore.so`), compared with `abidiff`/`abidw`.
- **Supported symbol-export lane (automated):** macOS arm64, AppleClang, shared library (`liblogcore.dylib`), compared by exported symbol list (`nm -gU`) against a baseline. This catches exported symbol add/remove changes, but **not** type/layout ABI changes (libabigail is not available on macOS runners).
- **Limitations (documented):** Windows lane is not yet verified in CI (tooling/baseline pending). macOS lane is symbol-level only. This does not weaken the spec requirement; it records current coverage.

## Baselines

- Linux abidiff baselines live in `abi/` and are named by platform/arch/toolchain/major line, e.g. `abi/linux-x86_64-gcc.major0.xml`.
- macOS symbol baselines live in `abi/` as `abi/macos_arm64-appleclang.symbols.txt`.
- Baselines represent the **last approved release of the same MAJOR line** (spec RNF-020).
- For the current pre-release 0.x line (no published stable release yet), initial baselines are seeded from the current approved `develop` state and may be refreshed only as part of an approved release process. Baseline updates must not be used to hide incompatibilities.

## Commands

Linux (full ABI, requires `abigail-tools`):

```bash
bash scripts/abi-check.sh --generate-baseline --compiler gcc --baseline abi/linux-x86_64-gcc.major0.xml
bash scripts/abi-check.sh --check --compiler gcc --baseline abi/linux-x86_64-gcc.major0.xml
```

macOS (exported symbols):

```bash
bash scripts/abi-symbols-check.sh --generate --baseline abi/macos_arm64-appleclang.symbols.txt --build-dir build-abi --compiler clang
bash scripts/abi-symbols-check.sh --check --baseline abi/macos_arm64-appleclang.symbols.txt --build-dir build-abi
```

## CI

- `abi (linux-gcc, shared)`: builds shared library and fails on incompatible ABI changes (libabigail bit 1).
- `abi-symbols (macos-appleclang, shared)`: builds shared library and fails on exported symbol baseline differences.
