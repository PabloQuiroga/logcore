#!/usr/bin/env bash
#
# RNF-020: ABI baseline generation/check for shared liblogcore (Linux/GCC lane).
# Requires: cmake, a C compiler, abidw, abidiff (libabigail).

set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root" || exit 1

mode=""
build_dir="build-abi"
baseline="abi/linux-x86_64-gcc.major0.xml"
compiler="${CC:-gcc}"

usage() {
  cat <<'EOF'
Usage: scripts/abi-check.sh --generate-baseline|--check [options]

Options:
  --generate-baseline   Generate/update ABI baseline dump
  --check               Compare current shared build ABI against baseline
  --build-dir DIR       Build directory (default: build-abi)
  --baseline FILE       Baseline file (default: abi/linux-x86_64-gcc.major0.xml)
  --compiler COMPILER   C compiler (default: $CC or gcc)
  -h, --help            Show this help
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --generate-baseline) mode="generate"; shift ;;
    --check) mode="check"; shift ;;
    --build-dir) build_dir="${2:-}"; shift 2 ;;
    --baseline) baseline="${2:-}"; shift 2 ;;
    --compiler) compiler="${2:-}"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done

if [[ -z "$mode" ]]; then
  echo "Missing mode: --generate-baseline or --check" >&2
  usage >&2
  exit 2
fi

for tool in abidw abidiff cmake "$compiler"; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Required tool not found: $tool" >&2
    exit 2
  fi
done

mkdir -p "$(dirname "$baseline")"

cmake -S "$repo_root" -B "$build_dir" \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DBUILD_SHARED_LIBS=ON \
  -DLOGCORE_BUILD_TESTS=OFF \
  -DLOGCORE_ENABLE_STRICT_WARNINGS=ON \
  -DLOGCORE_WARNINGS_AS_ERRORS=ON \
  -DCMAKE_C_COMPILER="$compiler"
cmake --build "$build_dir" --config Release --parallel

# Find shared library
so=""
for cand in "$build_dir/liblogcore.so" "$build_dir"/liblogcore.so.* "$build_dir/bin/liblogcore.so"; do
  if [[ -f "$cand" && ! -L "$cand" ]]; then
    so="$cand"
    break
  fi
done
if [[ -z "$so" ]]; then
  # accept symlink if no regular file found
  for cand in "$build_dir/liblogcore.so" "$build_dir"/liblogcore.so.* "$build_dir/bin/liblogcore.so"; do
    if [[ -e "$cand" ]]; then
      so="$cand"
      break
    fi
  done
fi
if [[ -z "$so" ]]; then
  echo "Shared library not found in $build_dir" >&2
  exit 1
fi

dump="$build_dir/logcore.abi.xml"
# Dump ABI from the shared object (DWARF). Build uses RelWithDebInfo/Release+debug.
abidw --no-corpus-path --out-file "$dump" "$so"

# Normalize environment-specific paths for stable baselines.
sed -i.bak "s|${repo_root}/||g; s|${repo_root}||g; s|comp-dir-path='[^']*'|comp-dir-path='.'|g" "$dump"
rm -f "${dump}.bak"

if [[ "$mode" == "generate" ]]; then
  cp "$dump" "$baseline"
  echo "ABI baseline generated: $baseline"
  exit 0
fi

if [[ ! -f "$baseline" ]]; then
  echo "Baseline not found: $baseline" >&2
  echo "Generate it with: scripts/abi-check.sh --generate-baseline" >&2
  exit 1
fi

echo "Checking ABI against $baseline"
set +e
abidiff "$baseline" "$dump"
rc=$?
set -e
# libabigail bitmask: 1=incompatible, 2=compatible, 4=harmless, 8=soname
if (( rc & 1 )); then
  echo "ABI check: INCOMPATIBLE ABI change detected" >&2
  exit 1
fi
if (( rc != 0 )); then
  echo "ABI check: compatible/harmless changes detected (rc=$rc)" >&2
else
  echo "ABI check: OK (no changes)"
fi
exit 0
