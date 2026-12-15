#!/usr/bin/env bash
# Verify installation and independent C/C++ consumers (spec §13.3).
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="build-install"
install_dir="install"
shared="OFF"
compiler=""

usage() {
  cat <<'EOF'
Usage: scripts/install-consumer-smoke.sh [options]

Options:
  --build-dir DIR     Build directory (default: build-install)
  --install-dir DIR   Installation prefix (default: install)
  --shared ON|OFF     Build shared (ON) or static (OFF) library
  --compiler CC       C compiler to pass to CMake (optional)
  -h, --help          Show this help
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build-dir) build_dir="${2:-}"; shift 2 ;;
    --install-dir) install_dir="${2:-}"; shift 2 ;;
    --shared) shared="${2:-}"; shift 2 ;;
    --compiler) compiler="${2:-}"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
  esac
done

if [[ "$shared" != "ON" && "$shared" != "OFF" ]]; then
  echo "--shared must be ON or OFF" >&2
  exit 2
fi

mkdir -p "$install_dir"
install_abs="$(cd "$install_dir" && pwd)"

cmake_args=(
  -S "$repo_root"
  -B "$build_dir"
  -DCMAKE_BUILD_TYPE=Release
  -DBUILD_SHARED_LIBS="$shared"
  -DLOGCORE_BUILD_TESTS=OFF
  -DLOGCORE_ENABLE_STRICT_WARNINGS=ON
  -DLOGCORE_WARNINGS_AS_ERRORS=ON
  -DCMAKE_INSTALL_PREFIX="$install_abs"
)
if [[ -n "$compiler" ]]; then
  cmake_args+=("-DCMAKE_C_COMPILER=$compiler")
fi

cmake "${cmake_args[@]}"
cmake --build "$build_dir" --config Release --parallel
cmake --install "$build_dir" --config Release

if [[ ! -f "$install_abs/include/logcore/logger.h" ]]; then
  echo "Installed public header missing: $install_abs/include/logcore/logger.h" >&2
  exit 1
fi
config="$(find "$install_abs" -name LogCoreConfig.cmake -print -quit)"
if [[ -z "$config" ]]; then
  echo "Installed LogCoreConfig.cmake not found" >&2
  exit 1
fi
targets="$(find "$install_abs" -name LogCoreTargets.cmake -print -quit)"
if [[ -z "$targets" ]]; then
  echo "Installed LogCoreTargets.cmake not found" >&2
  exit 1
fi

for libdir in lib lib64; do
  if [[ -d "$install_abs/$libdir" ]]; then
    export LD_LIBRARY_PATH="$install_abs/$libdir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    export DYLD_LIBRARY_PATH="$install_abs/$libdir${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
  fi
done
if [[ -d "$install_abs/bin" ]]; then
  export PATH="$install_abs/bin:$PATH"
fi

consumer_root="$build_dir/consumer-src"
mkdir -p "$consumer_root"

for example in c-basic cpp-basic; do
  source_dir="$consumer_root/$example"
  consumer_build="$build_dir/consumer-$example"
  rm -rf "$source_dir" "$consumer_build"
  cp -R "$repo_root/examples/$example" "$source_dir"

  cmake -S "$source_dir" -B "$consumer_build" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$install_abs"
  cmake --build "$consumer_build" --config Release --parallel

  executable_name="logcore_${example//-/_}"
  executable=""
  for candidate in \
    "$consumer_build/Release/$executable_name.exe" \
    "$consumer_build/$executable_name.exe" \
    "$consumer_build/Release/$executable_name" \
    "$consumer_build/$executable_name"; do
    if [[ -f "$candidate" ]]; then
      executable="$candidate"
      break
    fi
  done
  if [[ -z "$executable" ]]; then
    echo "Consumer executable not found for $example" >&2
    exit 1
  fi

  "$executable"
  echo "Install consumer OK: $example (shared=$shared)"
done
