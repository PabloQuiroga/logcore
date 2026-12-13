#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
clang_format_bin="${CLANG_FORMAT:-clang-format}"

if ! command -v "$clang_format_bin" >/dev/null 2>&1; then
  echo "clang-format not found: $clang_format_bin" >&2
  echo "Set CLANG_FORMAT to the clang-format binary path." >&2
  exit 2
fi

cd "$repo_root"

files=()
while IFS= read -r f; do
  files+=("$f")
done < <(
  find include src tests/unit tests/smoke tests/bench examples \
    -type f \( -name '*.c' -o -name '*.h' -o -name '*.cpp' \) \
    | sort
)

if [[ ${#files[@]} -eq 0 ]]; then
  echo "No source files found for format check." >&2
  exit 2
fi

echo "== clang-format check (${#files[@]} files) =="
"$clang_format_bin" --version

failed=0
for f in "${files[@]}"; do
  if ! "$clang_format_bin" --dry-run --Werror "$f"; then
    failed=1
  fi
done

if [[ "$failed" -ne 0 ]]; then
  echo "Format check FAILED." >&2
  exit 1
fi

echo "Format check OK."
