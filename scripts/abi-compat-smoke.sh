#!/usr/bin/env bash
# RNF-020: binary-compat smoke (reference headers + candidate shared library).
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
reference_ref="v0.2.0"
build_dir="build-abi-compat"
compiler="${CC:-}"
shared="ON"

usage() {
  cat <<'EOF'
Usage: scripts/abi-compat-smoke.sh [options]

Options:
  --reference-ref REF   Git ref/tag for reference public headers (default: v0.2.0)
  --build-dir DIR       Build directory (default: build-abi-compat)
  --compiler CC         C compiler (optional)
  --shared ON|OFF       Candidate library type (default: ON)
  -h, --help            Show this help
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --reference-ref) reference_ref="${2:-}"; shift 2 ;;
    --build-dir) build_dir="${2:-}"; shift 2 ;;
    --compiler) compiler="${2:-}"; shift 2 ;;
    --shared) shared="${2:-}"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done

if [[ "$shared" != "ON" ]]; then
  echo "This check validates shared-library ABI; use --shared ON" >&2
  exit 2
fi

mkdir -p "$build_dir"
build_dir="$(cd "$build_dir" && pwd)"

cmake_args=(
  -S "$repo_root"
  -B "$build_dir"
  -DCMAKE_BUILD_TYPE=Release
  -DBUILD_SHARED_LIBS=ON
  -DLOGCORE_BUILD_TESTS=OFF
  -DLOGCORE_ENABLE_STRICT_WARNINGS=ON
  -DLOGCORE_WARNINGS_AS_ERRORS=ON
)
if [[ -n "$compiler" ]]; then
  cmake_args+=("-DCMAKE_C_COMPILER=$compiler")
fi
cmake "${cmake_args[@]}"
cmake --build "$build_dir" --config Release --parallel

# Export reference headers (public API surface at the reference release).
ref_root="$build_dir/reference"
rm -rf "$ref_root"
mkdir -p "$ref_root"
git -C "$repo_root" fetch --tags --quiet origin >/dev/null 2>&1 || true
if ! git -C "$repo_root" rev-parse --verify "${reference_ref}^{commit}" >/dev/null 2>&1; then
  git -C "$repo_root" fetch --tags --quiet >/dev/null 2>&1 || true
fi
git -C "$repo_root" archive "$reference_ref" -- include/logcore | tar -x -C "$ref_root"

ref_include="$ref_root/include"
if [[ ! -f "$ref_include/logcore/logger.h" ]]; then
  echo "Reference headers not found for $reference_ref" >&2
  ls -la "$ref_root" >&2 || true
  exit 1
fi

# Locate candidate shared library/import library.
candidate_lib=""
candidate_runtime_dir=""
case "$(uname -s 2>/dev/null || echo Windows)" in
  Darwin)
    candidate_lib="$build_dir/liblogcore.dylib"
    candidate_runtime_dir="$build_dir"
    ;;
  Linux)
    for cand in "$build_dir/liblogcore.so" "$build_dir"/liblogcore.so.*; do
      if [[ -e "$cand" ]]; then candidate_lib="$cand"; break; fi
    done
    candidate_runtime_dir="$build_dir"
    ;;
  MINGW*|MSYS*|CYGWIN*|Windows_NT)
    for cand in "$build_dir/Release/logcore.lib" "$build_dir/Debug/logcore.lib" "$build_dir/liblogcore.dll.a"; do
      if [[ -f "$cand" ]]; then candidate_lib="$cand"; break; fi
    done
    for cand in "$build_dir/Release" "$build_dir/Debug" "$build_dir/bin/Release" "$build_dir/bin"; do
      if [[ -f "$cand/logcore.dll" ]]; then candidate_runtime_dir="$cand"; break; fi
    done
    ;;
esac
if [[ -z "$candidate_lib" || ! -f "$candidate_lib" ]]; then
  echo "Candidate shared library not found in $build_dir" >&2
  exit 1
fi

consumer_src="$build_dir/consumer-ref"
consumer_build="$build_dir/consumer-build"
rm -rf "$consumer_src" "$consumer_build"
mkdir -p "$consumer_src"

cat > "$consumer_src/main.c" <<'C'
#include <logcore/logger.h>
#include <stddef.h>

int main(void) {
    Logger *logger = NULL;
    LogStatus status = logcore_logger_create(&logger);
    if (status != LOG_STATUS_OK || logger == NULL) {
        return 1;
    }
    status = logcore_logger_set_name(logger, "abi-compat");
    if (status != LOG_STATUS_OK) {
        logcore_logger_destroy(&logger);
        return 2;
    }
    status = logcore_logger_set_level(logger, LOG_LEVEL_INFO);
    if (status != LOG_STATUS_OK) {
        logcore_logger_destroy(&logger);
        return 3;
    }

    /* Compile against reference headers; link/run against candidate library. */
    {
        LogResult result = LOG_RESULT_NOT_EXECUTED;
        status = logcore_logger_log(logger, LOG_LEVEL_INFO, &result, NULL, "abi-compat: %s", "ok");
        if (status != LOG_STATUS_OK) {
            logcore_logger_destroy(&logger);
            return 4;
        }
    }

    logcore_logger_destroy(&logger);
    return 0;
}
C

cat > "$consumer_src/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(logcore_abi_compat_consumer LANGUAGES C)
add_executable(logcore_abi_compat_consumer main.c)
target_include_directories(logcore_abi_compat_consumer PRIVATE "${LOGCORE_REFERENCE_INCLUDE}")
target_link_libraries(logcore_abi_compat_consumer PRIVATE "${LOGCORE_CANDIDATE_LIBRARY}")
set_target_properties(logcore_abi_compat_consumer PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
CMAKE

cmake -S "$consumer_src" -B "$consumer_build" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLOGCORE_REFERENCE_INCLUDE="$ref_include" \
  -DLOGCORE_CANDIDATE_LIBRARY="$candidate_lib"
cmake --build "$consumer_build" --config Release --parallel

exe=""
for cand in \
  "$consumer_build/Release/logcore_abi_compat_consumer.exe" \
  "$consumer_build/logcore_abi_compat_consumer.exe" \
  "$consumer_build/logcore_abi_compat_consumer" \
  "$consumer_build/Release/logcore_abi_compat_consumer"; do
  if [[ -f "$cand" ]]; then exe="$cand"; break; fi
done
if [[ -z "$exe" ]]; then
  echo "compat consumer executable not found" >&2
  exit 1
fi

if [[ -n "$candidate_runtime_dir" ]]; then
  export LD_LIBRARY_PATH="$candidate_runtime_dir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  export DYLD_LIBRARY_PATH="$candidate_runtime_dir${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
  export PATH="$candidate_runtime_dir:$PATH"
fi

"$exe"
echo "ABI compat smoke OK (reference headers: $reference_ref, candidate: $candidate_lib)"
