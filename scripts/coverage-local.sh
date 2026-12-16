#!/usr/bin/env bash
#
# Build, run tests and generate a LogCore-owned coverage report (RNF-018).
# Uses gcov-style instrumentation (--coverage). Excludes third_party and tests.

set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root" || exit 1

compiler="auto"
build_dir="build-coverage"
build_type="Debug"

usage() {
  cat <<'EOF'
Usage: scripts/coverage-local.sh [options]

Options:
  --compiler COMPILER   gcc, clang or auto (default: auto)
  --build-dir DIR       Build directory (default: build-coverage)
  --build-type TYPE     Build type (default: Debug)
  -h, --help            Show this help
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --compiler) compiler="${2:-}"; shift 2 ;;
    --build-dir) build_dir="${2:-}"; shift 2 ;;
    --build-type) build_type="${2:-}"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done

if [[ "$compiler" == "auto" ]]; then
  if command -v clang >/dev/null 2>&1; then
    compiler="clang"
  else
    compiler="gcc"
  fi
fi

case "$compiler" in
  gcc|clang) ;;
  *) echo "Invalid --compiler: $compiler" >&2; exit 2 ;;
esac

if ! command -v "$compiler" >/dev/null 2>&1; then
  echo "Compiler not found: $compiler" >&2
  exit 2
fi

echo "== coverage: compiler=$compiler build_dir=$build_dir =="
cmake -S "$repo_root" -B "$build_dir" \
  -DCMAKE_BUILD_TYPE="$build_type" \
  -DBUILD_SHARED_LIBS=OFF \
  -DLOGCORE_BUILD_TESTS=ON \
  -DLOGCORE_ENABLE_COVERAGE=ON \
  -DLOGCORE_ENABLE_STRICT_WARNINGS=ON \
  -DLOGCORE_WARNINGS_AS_ERRORS=ON \
  -DCMAKE_C_COMPILER="$compiler"
cmake --build "$build_dir" --config "$build_type" --parallel
ctest --test-dir "$build_dir" -C "$build_type" --output-on-failure

mkdir -p "$build_dir/coverage"

if command -v lcov >/dev/null 2>&1; then
  if [[ "$compiler" == "clang" ]]; then
    llvm_cov_bin=""
    if command -v llvm-cov >/dev/null 2>&1; then
      llvm_cov_bin="$(command -v llvm-cov)"
    elif command -v xcrun >/dev/null 2>&1 && xcrun --find llvm-cov >/dev/null 2>&1; then
      llvm_cov_bin="$(xcrun --find llvm-cov)"
    elif command -v llvm-cov-18 >/dev/null 2>&1; then
      llvm_cov_bin="$(command -v llvm-cov-18)"
    fi
    if [[ -z "$llvm_cov_bin" ]]; then
      echo "llvm-cov not found for clang coverage capture" >&2
      exit 1
    fi
    tmp_gcov="$build_dir/coverage/llvm-gcov.sh"
    cat > "$tmp_gcov" <<WRAP
#!/usr/bin/env bash
exec "$llvm_cov_bin" gcov "$@"
WRAP
    chmod +x "$tmp_gcov"
    lcov --directory "$build_dir" --capture --output-file "$build_dir/coverage/coverage.info" --gcov-tool "$tmp_gcov" --ignore-errors inconsistent,source,negative,gcov
  else
    lcov --directory "$build_dir" --capture --output-file "$build_dir/coverage/coverage.info" --ignore-errors inconsistent,source,negative,gcov
  fi

  lcov --remove "$build_dir/coverage/coverage.info" \
    '*/tests/*' '*/third_party/*' '/usr/*' \
    --output-file "$build_dir/coverage/coverage.filtered.info" --ignore-errors unused,inconsistent,source,negative,gcov
  lcov --list "$build_dir/coverage/coverage.filtered.info" --ignore-errors inconsistent,source,negative,gcov | tee "$build_dir/coverage/summary.txt"
  python3 scripts/public_api_coverage.py "$build_dir/coverage/coverage.filtered.info" --require-function-data
  echo "Coverage report: $build_dir/coverage/coverage.filtered.info"
  exit 0
fi

echo "lcov not found; generating basic gcov summary" >&2
gcov_cmd="gcov"
if [[ "$compiler" == "clang" ]]; then
  if command -v llvm-cov >/dev/null 2>&1; then
    gcov_cmd="llvm-cov gcov"
  elif command -v xcrun >/dev/null 2>&1; then
    gcov_cmd="xcrun llvm-cov gcov"
  fi
fi

# Basic fallback: report gcov for src/ objects only.
: > "$build_dir/coverage/summary.txt"
find "$build_dir" -path '*/src/*' -name '*.gcno' -print0 | while IFS= read -r -d '' gcno; do
  (cd "$(dirname "$gcno")" && $gcov_cmd -o . "$(basename "$gcno")" >/dev/null 2>&1 || true)
done
echo "Generated .gcov files under build dir (no lcov summary). Install lcov for filtered report." | tee -a "$build_dir/coverage/summary.txt"
