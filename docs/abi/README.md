# ABI compatibility (RNF-020)

## Scope

- **Supported full lane (abidiff/libabigail):** Linux x86_64, GCC, shared library (`liblogcore.so`), compared with `abidiff`/`abidw`.
- **Supported symbol-export lanes (automated):**
  - macOS arm64, AppleClang, shared library (`liblogcore.dylib`), compared by exported symbol list (`nm -gU`).
  - Windows x86_64, MSVC, shared library (`logcore.dll`), compared by exported symbol list (PE export table / `dumpbin`).
  These catch exported symbol add/remove changes, but **not** type/layout ABI changes (libabigail is not available on these runners).
- **Limitations (documented):** macOS/Windows lanes are symbol-level only. Full type/layout ABI checking remains on the Linux libabigail lane.

## Baselines

- Linux abidiff baselines live in `abi/` and are named by platform/arch/toolchain/major line, e.g. `abi/linux-x86_64-gcc.major1.xml`.
- macOS symbol baselines live in `abi/` as `abi/macos_arm64-appleclang.major1.symbols.txt`.
- Windows symbol baselines live in `abi/` as `abi/windows_x86_64-msvc.major1.symbols.txt`.
- Baselines represent the **last approved release of the same MAJOR line** (spec RNF-020).
- `major0` baselines are kept as historical 0.x reference; CI checks the active `major1` line.
- The `major1` baseline is seeded from the approved pre-1.0 state and becomes the 1.0.0 ABI reference at release. Baseline updates must not be used to hide incompatibilities.

## Commands

Linux (full ABI, requires `abigail-tools`):

```bash
bash scripts/abi-check.sh --generate-baseline --compiler gcc --baseline abi/linux-x86_64-gcc.major1.xml
bash scripts/abi-check.sh --check --compiler gcc --baseline abi/linux-x86_64-gcc.major1.xml
```

macOS (exported symbols):

```bash
bash scripts/abi-symbols-check.sh --generate --baseline abi/macos_arm64-appleclang.major1.symbols.txt --build-dir build-abi --compiler clang
bash scripts/abi-symbols-check.sh --check --baseline abi/macos_arm64-appleclang.major1.symbols.txt --build-dir build-abi
```

Windows (exported symbols):

```bash
bash scripts/abi-symbols-check.sh --generate --baseline abi/windows_x86_64-msvc.major1.symbols.txt --build-dir build-abi
bash scripts/abi-symbols-check.sh --check --baseline abi/windows_x86_64-msvc.major1.symbols.txt --build-dir build-abi
```

## CI

- `abi (linux-gcc, shared)`: builds shared library and fails on incompatible ABI changes (libabigail bit 1).
- `abi-symbols (macos-appleclang, shared)`: builds shared library and fails on exported symbol baseline differences.
- `abi-symbols (windows-msvc, shared)`: builds shared library and fails on exported symbol baseline differences.
- `abi-compat (linux-gcc/macos-appleclang/windows-msvc, shared)`: compiles a consumer against reference public headers (`v0.2.0`) and links/runs it against the candidate shared library (RNF-020 bin-compat smoke).
