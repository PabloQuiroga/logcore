#!/usr/bin/env bash
set -euo pipefail

# Symbol-export ABI baseline check (macOS/Windows lanes).
# Complements the full abidiff lane (Linux) used by abi-check.sh.
# This checks exported public symbols (add/remove), not type/layout ABI.

usage() {
  cat <<'USAGE'
Usage: scripts/abi-symbols-check.sh [options]

Options:
  --generate                  Generate/update baseline from built shared library
  --check                     Check current shared library against baseline (default)
  --baseline <path>           Baseline file (required)
  --library <path>            Shared library path (.dylib/.so/.dll). If omitted, auto-detect in build dir.
  --build-dir <dir>           Build directory (default: build-abi-symbols)
  --compiler <cc>             C compiler for build when building (default: clang)
  --nm <tool>                 nm tool to use (default: nm)
  -h, --help                  Show help
USAGE
}

mode="check"
baseline=""
library=""
build_dir="build-abi-symbols"
compiler="clang"
nm_tool="nm"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --generate) mode="generate"; shift ;;
    --check) mode="check"; shift ;;
    --baseline) baseline="$2"; shift 2 ;;
    --library) library="$2"; shift 2 ;;
    --build-dir) build_dir="$2"; shift 2 ;;
    --compiler) compiler="$2"; shift 2 ;;
    --nm) nm_tool="$2"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown arg: $1" >&2; usage; exit 2 ;;
  esac
done

if [[ -z "$baseline" ]]; then
  echo "--baseline is required" >&2
  exit 2
fi

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

find_library() {
  local dir="$1"
  local cand
  for cand in \
    "$dir"/liblogcore.dylib \
    "$dir"/bin/liblogcore.dylib \
    "$dir"/liblogcore.so \
    "$dir"/bin/liblogcore.so \
    "$dir"/bin/Release/logcore.dll \
    "$dir"/bin/Debug/logcore.dll \
    "$dir"/Release/logcore.dll \
    "$dir"/Debug/logcore.dll \
    "$dir"/liblogcore*.dylib \
    "$dir"/liblogcore.so.*; do
    if [[ -f "$cand" ]]; then
      echo "$cand"
      return 0
    fi
  done
  return 1
}

extract_symbols_macos() {
  local lib="$1"
  "$nm_tool" -gU "$lib" | awk '{print $NF}' | sed 's/^_//' | grep '^logcore_' | LC_ALL=C sort -u
}

extract_symbols_linux() {
  local lib="$1"
  "$nm_tool" -D --defined-only -g "$lib" | awk '{print $NF}' | grep '^logcore_' | LC_ALL=C sort -u
}

extract_symbols_windows_dumpbin() {
  local lib="$1"
  # dumpbin /EXPORTS output: ordinal hint RVA name
  dumpbin //EXPORTS "$lib" | awk '/^[[:space:]]*[0-9]+[[:space:]]+[0-9A-Fa-f]+[[:space:]]+[0-9A-Fa-f]+[[:space:]]+logcore_/{print $4} /^ *[0-9]+ +[0-9A-Fa-f]+ +logcore_/{print $3}' | LC_ALL=C sort -u
}

extract_symbols_windows_pe() {
  local lib="$1"
  echo "[abi-symbols] using PE export parser" >&2
  local py=""
  if command -v python >/dev/null 2>&1; then
    py="python"
  elif command -v python3 >/dev/null 2>&1; then
    py="python3"
  else
    echo "python not found for PE export parsing" >&2
    exit 2
  fi
  "$py" "$repo_root/scripts/abi_extract_pe_exports.py" "$lib"
}

extract_symbols() {
  local lib="$1"
  case "$lib" in
    *.dylib) extract_symbols_macos "$lib" ;;
    *.so|*.so.*) extract_symbols_linux "$lib" ;;
    *.dll)
      if command -v dumpbin >/dev/null 2>&1; then
        extract_symbols_windows_dumpbin "$lib"
      elif command -v llvm-nm >/dev/null 2>&1; then
        local nm_syms
        nm_syms="$(llvm-nm -g --defined-only "$lib" 2>/dev/null | awk '{print $NF}' | sed 's/^_//' | awk '/^logcore_/{print}' | LC_ALL=C sort -u || true)"
        if [[ -n "$nm_syms" ]]; then
          printf '%s\n' "$nm_syms"
        else
          extract_symbols_windows_pe "$lib" | LC_ALL=C sort -u
        fi
      else
        extract_symbols_windows_pe "$lib" | LC_ALL=C sort -u
      fi
      ;;
    *) echo "Unsupported library format: $lib" >&2; exit 2 ;;
  esac
}

build_library() {
  mkdir -p "$(dirname "$build_dir")" 2>/dev/null || true
  cmake -S "$repo_root" -B "$build_dir" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SHARED_LIBS=ON \
    -DLOGCORE_BUILD_TESTS=OFF \
    -DLOGCORE_ENABLE_STRICT_WARNINGS=ON \
    -DLOGCORE_WARNINGS_AS_ERRORS=ON \
    -DCMAKE_C_COMPILER="$compiler" >/dev/null
  cmake --build "$build_dir" --config Release --parallel >/dev/null
}

if [[ -z "$library" ]]; then
  if [[ ! -d "$build_dir" ]]; then
    build_library
  fi
  library="$(find_library "$build_dir" || true)"
fi

if [[ -z "$library" || ! -f "$library" ]]; then
  echo "Shared library not found. Provide --library or a valid --build-dir." >&2
  exit 2
fi

tmp="$(mktemp "${TMPDIR:-/tmp}/logcore-abi-symbols.XXXXXX")"
base_tmp="$(mktemp "${TMPDIR:-/tmp}/logcore-abi-baseline.XXXXXX")"
trap 'rm -f "$tmp" "$base_tmp"' EXIT
extract_symbols "$library" | tr -d '\r' | LC_ALL=C sort -u > "$tmp"

if [[ ! -s "$tmp" ]]; then
  echo "No exported logcore_* symbols found in $library" >&2
  exit 2
fi

case "$mode" in
  generate)
    mkdir -p "$(dirname "$baseline")"
    cp "$tmp" "$baseline"
    echo "Generated symbols baseline: $baseline"
    echo "Library: $library"
    wc -l < "$baseline" | tr -d ' ' | xargs -I{} echo "Symbols: {}"
    ;;
  check)
    if [[ ! -f "$baseline" ]]; then
      echo "Baseline not found: $baseline" >&2
      echo "Generate it with --generate." >&2
      exit 2
    fi
    tr -d '\r' < "$baseline" | LC_ALL=C sort -u > "$base_tmp"
    echo "== ABI symbols check =="
    echo "Library:  $library"
    echo "Baseline: $baseline"
    if diff -u "$base_tmp" "$tmp"; then
      echo "ABI symbols check OK."
    else
      echo "" >&2
      echo "ABI symbols check FAILED: exported symbol set differs from baseline." >&2
      echo "If this is an intentional ABI change for an approved MAJOR release, regenerate the baseline." >&2
      exit 1
    fi
    ;;
esac
