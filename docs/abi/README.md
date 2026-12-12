# ABI compatibility (RNF-020)

## Scope

- **Supported lane (initial):** Linux x86_64, GCC, shared library (`liblogcore.so`), compared with `abidiff`/`abidw` (libabigail).
- **Limitations (documented):** macOS and Windows lanes are not yet verified in CI (tooling/baseline per platform/toolchain pending). This does not weaken the spec requirement; it records current coverage.

## Baseline

- Baseline files live in `abi/` and are named by platform/arch/toolchain/major line, e.g. `abi/linux-x86_64-gcc.major0.xml`.
- The baseline represents the **last approved release of the same MAJOR line** (spec RNF-020). 
- For the current pre-release 0.x line (no published release yet), the initial baseline is seeded from the current approved `develop` state and may be refreshed only as part of an approved release process. Baseline updates must not be used to hide incompatibilities.

## Commands

Generate/update baseline (requires `abigail-tools`, `cmake`, C compiler):

```bash
bash scripts/abi-check.sh --generate-baseline --compiler gcc --baseline abi/linux-x86_64-gcc.major0.xml
```

Check current build against baseline:

```bash
bash scripts/abi-check.sh --check --compiler gcc --baseline abi/linux-x86_64-gcc.major0.xml
```

## CI

GitHub Actions job `abi (linux-gcc, shared)` builds the shared library and fails on incompatible ABI changes (libabigail bit 1).
