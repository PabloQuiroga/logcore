#!/usr/bin/env bash
#
# Reproduce locally the build/test matrix from .github/workflows/ci.yml.
#
# - macOS: AppleClang on the host.
# - Linux: GCC and Clang inside a Docker container (ubuntu:24.04).
# - Windows/MSVC: not reproducible on macOS; validated by CI or a Windows VM.
#
# Optional: runs actionlint on the workflow when it is installed.

set -uo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$repo_root" || exit 1

platform="all"
build_type_option="both"
shared_option="both"
jobs="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)"
docker_image="ubuntu:24.04"
verbose=0
sanitizers="none"

usage() {
  cat <<'EOF'
Usage: scripts/ci-local.sh [options]

Reproduce locally the build/test matrix from .github/workflows/ci.yml.

Platforms:
  macos   AppleClang on the host (requires macOS)
  linux   GCC and Clang inside Docker (ubuntu:24.04)
  all     macOS plus Linux when Docker is available (default)

Options:
  --platform PLATFORM   macos, linux or all (default: all)
  --build-type TYPE     Release, Debug or both (default: both)
  --shared VALUE        OFF, ON or both (default: both)
  --jobs N              Parallel build jobs (default: CPU count)
  --image IMAGE         Docker image for Linux (default: ubuntu:24.04)
  --sanitizers VALUE    none, asan-ubsan or tsan (default: none)
  --verbose             Show configure and build output (macOS host runs)
  -h, --help            Show this help

Windows/MSVC cannot be reproduced on macOS. It is validated by CI or a Windows VM.
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --platform)
      platform="${2:-}"
      shift 2
      ;;
    --build-type)
      build_type_option="${2:-}"
      shift 2
      ;;
    --shared)
      shared_option="${2:-}"
      shift 2
      ;;
    --jobs)
      jobs="${2:-}"
      shift 2
      ;;
    --image)
      docker_image="${2:-}"
      shift 2
      ;;
    --sanitizers)
      sanitizers="${2:-}"
      shift 2
      ;;
    --verbose)
      verbose=1
      shift
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Unknown option: $1" >&2
      usage >&2
      exit 2
      ;;
  esac
done

case "$platform" in
  macos|linux|all) ;;
  *)
    echo "Invalid --platform: $platform" >&2
    exit 2
    ;;
esac

case "$build_type_option" in
  Release|Debug|both) ;;
  *)
    echo "Invalid --build-type: $build_type_option" >&2
    exit 2
    ;;
esac

case "$shared_option" in
  OFF|ON|both) ;;
  *)
    echo "Invalid --shared: $shared_option" >&2
    exit 2
    ;;
esac

if ! [[ "$jobs" =~ ^[1-9][0-9]*$ ]]; then
  echo "Invalid --jobs: $jobs" >&2
  exit 2
fi

case "$sanitizers" in
  none)
    cmake_sanitizers=""
    ;;
  asan-ubsan)
    cmake_sanitizers="address;undefined"
    ;;
  tsan)
    cmake_sanitizers="thread"
    ;;
  *)
    echo "Invalid --sanitizers: $sanitizers (use none, asan-ubsan or tsan)" >&2
    exit 2
    ;;
esac

export ASAN_OPTIONS="halt_on_error=1:abort_on_error=1:print_stacktrace=1"
export UBSAN_OPTIONS="halt_on_error=1:abort_on_error=1:print_stacktrace=1"
export TSAN_OPTIONS="halt_on_error=1:history_size=7"

if [[ "$build_type_option" == "both" ]]; then
  build_types=(Release Debug)
else
  build_types=("$build_type_option")
fi

if [[ "$shared_option" == "both" ]]; then
  shared_values=(OFF ON)
else
  shared_values=("$shared_option")
fi

failures=0
executed=0
log_dir="$(mktemp -d "${TMPDIR:-/tmp}/logcore-ci-local.XXXXXX")"

cleanup() {
  if (( failures > 0 )) && compgen -G "$log_dir/*.log" >/dev/null; then
    echo "Logs kept at: $log_dir"
  else
    rm -rf -- "$log_dir"
  fi
}
trap cleanup EXIT

skip_platform() {
  echo "SKIP: $*"
  if [[ "$platform" != "all" ]]; then
    failures=$((failures + 1))
  fi
}

run_actionlint() {
  if ! command -v actionlint >/dev/null 2>&1; then
    echo "== actionlint: not installed, skipping static validation =="
    return
  fi

  echo "== actionlint =="
  if actionlint "$repo_root/.github/workflows/ci.yml"; then
    echo "   PASS"
  else
    echo "   FAIL"
    failures=$((failures + 1))
  fi
}

run_native_pipeline() {
  local build_dir="$1"
  local build_type="$2"
  local shared="$3"
  local compiler="$4"

  local cmake_args=(
    -S "$repo_root" -B "$build_dir"
    -DCMAKE_BUILD_TYPE="$build_type"
    -DBUILD_SHARED_LIBS="$shared"
    -DLOGCORE_BUILD_TESTS=ON
    -DLOGCORE_ENABLE_STRICT_WARNINGS=ON
    -DLOGCORE_WARNINGS_AS_ERRORS=ON
    -DCMAKE_C_COMPILER="$compiler"
  )
  if [[ -n "$cmake_sanitizers" ]]; then
    cmake_args+=("-DLOGCORE_SANITIZERS=${cmake_sanitizers}")
  fi

  cmake "${cmake_args[@]}" || return
  cmake --build "$build_dir" --config "$build_type" --parallel "$jobs" || return
  ctest --test-dir "$build_dir" -C "$build_type" --output-on-failure
}

run_macos_combo() {
  local build_type="$1"
  local shared="$2"
  local build_dir log status
  build_dir="$(mktemp -d "${TMPDIR:-/tmp}/logcore-build.XXXXXX")"
  log="$log_dir/macos-appleclang-${build_type}-${shared}.log"

  echo "== macos-appleclang: ${build_type}, shared=${shared} =="
  if (( verbose )); then
    run_native_pipeline "$build_dir" "$build_type" "$shared" clang 2>&1 | tee "$log"
    status=${PIPESTATUS[0]}
  else
    run_native_pipeline "$build_dir" "$build_type" "$shared" clang >"$log" 2>&1
    status=$?
  fi

  if (( status == 0 )); then
    echo "   PASS"
    executed=$((executed + 1))
  else
    echo "   FAIL"
    tail -n 40 "$log"
    failures=$((failures + 1))
  fi

  rm -rf -- "$build_dir"
}

run_macos_matrix() {
  if [[ "$(uname -s)" != "Darwin" ]]; then
    skip_platform "macOS matrix requires macOS"
    return
  fi

  local build_type shared
  for build_type in "${build_types[@]}"; do
    for shared in "${shared_values[@]}"; do
      run_macos_combo "$build_type" "$shared"
    done
  done
}

run_linux_matrix() {
  if ! command -v docker >/dev/null 2>&1; then
    skip_platform "Linux matrix requires Docker"
    return
  fi

  local docker_config_dir docker_config_file creds_store docker_host
  docker_config_dir="${DOCKER_CONFIG:-$HOME/.docker}"
  docker_config_file="$docker_config_dir/config.json"

  if [[ -z "${DOCKER_CONFIG:-}" && -f "$docker_config_file" ]]; then
    creds_store="$(sed -n 's/.*"credsStore"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$docker_config_file" | head -n1)"
    if [[ -n "$creds_store" ]] && ! command -v "docker-credential-$creds_store" >/dev/null 2>&1; then
      docker_host="$(docker context inspect --format '{{.Endpoints.docker.Host}}' 2>/dev/null || true)"
      if [[ -n "$docker_host" ]]; then
        export DOCKER_CONFIG="$log_dir/docker-config"
        export DOCKER_HOST="$docker_host"
        mkdir -p "$DOCKER_CONFIG"
        printf '{}\n' > "$DOCKER_CONFIG/config.json"
        echo "NOTE: Docker credential helper '$creds_store' is not installed."
        echo "      Using a temporary unauthenticated config for public images."
      fi
    fi
  fi

  if ! docker info >/dev/null 2>&1; then
    skip_platform "Docker daemon is not running (try: colima start)"
    return
  fi

  local build_types_env shared_values_env log status
  build_types_env="${build_types[*]}"
  shared_values_env="${shared_values[*]}"
  log="$log_dir/linux.log"

  local container_script
  container_script="$(cat <<'EOF'
set -u

export DEBIAN_FRONTEND=noninteractive
export ASAN_OPTIONS="${ASAN_OPTIONS:-halt_on_error=1:abort_on_error=1:print_stacktrace=1}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-halt_on_error=1:abort_on_error=1:print_stacktrace=1}"
export TSAN_OPTIONS="${TSAN_OPTIONS:-halt_on_error=1:history_size=7}"

install_log=/tmp/logcore-apt.log
if ! apt-get update -qq >"$install_log" 2>&1 || ! apt-get install -y -qq --no-install-recommends cmake clang build-essential >>"$install_log" 2>&1; then
  echo "FAIL: could not install cmake/clang/build-essential in the container" >&2
  tail -n 40 "$install_log" >&2
  exit 1
fi

failed=0
for compiler in gcc clang; do
  for build_type in $BUILD_TYPES; do
    for shared in $SHARED_VALUES; do
      echo "== linux-${compiler}: ${build_type}, shared=${shared}, sanitizers=${SANITIZERS:-none} =="
      log="/tmp/logcore-${compiler}-${build_type}-${shared}.log"
      rm -rf /tmp/logcore-build

      cmake_args=(
        -S /src -B /tmp/logcore-build
        -DCMAKE_BUILD_TYPE="$build_type"
        -DBUILD_SHARED_LIBS="$shared"
        -DLOGCORE_BUILD_TESTS=ON
        -DLOGCORE_ENABLE_STRICT_WARNINGS=ON
        -DLOGCORE_WARNINGS_AS_ERRORS=ON
        -DCMAKE_C_COMPILER="$compiler"
      )
      if [[ -n "${SANITIZERS:-}" ]]; then
        cmake_args+=("-DLOGCORE_SANITIZERS=${SANITIZERS}")
      fi

      if (
        cmake "${cmake_args[@]}" >"$log" 2>&1 &&
        cmake --build /tmp/logcore-build --config "$build_type" --parallel "$JOBS" >>"$log" 2>&1 &&
        ctest --test-dir /tmp/logcore-build -C "$build_type" --output-on-failure >>"$log" 2>&1
      ); then
        echo "   PASS"
      else
        echo "   FAIL"
        tail -n 40 "$log"
        failed=1
      fi
    done
  done
done

exit "$failed"
EOF
)"

  echo "== Linux via Docker: $docker_image =="
  echo "   (first run installs cmake/clang/build-essential inside the container)"
  docker run --rm     -e BUILD_TYPES="$build_types_env"     -e SHARED_VALUES="$shared_values_env"     -e JOBS="$jobs"     -e SANITIZERS="$cmake_sanitizers"     -e ASAN_OPTIONS="$ASAN_OPTIONS"     -e UBSAN_OPTIONS="$UBSAN_OPTIONS"     -e TSAN_OPTIONS="$TSAN_OPTIONS"     -v "$repo_root:/src:ro"     "$docker_image"     bash -lc "$container_script" 2>&1 | tee "$log"
  status=${PIPESTATUS[0]}

  if (( status != 0 )); then
    failures=$((failures + 1))
  else
    executed=$((executed + 2 * ${#build_types[@]} * ${#shared_values[@]}))
  fi
}

run_actionlint

if [[ "$platform" == "macos" || "$platform" == "all" ]]; then
  run_macos_matrix
fi

if [[ "$platform" == "linux" || "$platform" == "all" ]]; then
  run_linux_matrix
fi

echo
if (( failures == 0 )); then
  echo "OK: ${executed} platform matrix run(s) passed."
  exit 0
fi

echo "FAIL: ${failures} matrix run(s) or requested platform(s) failed."
exit 1
