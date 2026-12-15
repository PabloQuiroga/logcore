#!/usr/bin/env python3
"""Report which public LogCore API functions were executed by tests (RNF-011).

Reads an lcov-style ``coverage.filtered.info`` report and compares function
hits (``FNA`` in lcov 2.x, ``FNDA`` in lcov 1.x) against the public
``LOGCORE_API`` declarations under ``include/logcore/``. The check is
informational: it exits 0 and prints an ``INCOMPLETE`` marker when a public
function was not executed, so CI can surface the gap without gating on a
coverage percentage (spec RNF-011 / RNF-018). ``--require-function-data``
turns a report without hit records into an explicit error.
"""

from __future__ import annotations

import argparse
import os
import re
from typing import Dict, Iterable, List

# lcov 1.x: FNDA:<hits>,<name>; lcov 2.x: FNA:<index>,<hits>,<name>.
FN_RE = re.compile(r"^FN:\d+,(.+)$")
FNDA_RE = re.compile(r"^FNDA:(\d+),(.+)$")
FNA_RE = re.compile(r"^FNA:\d+,(\d+),(.+)$")
API_RE = re.compile(r"\bLOGCORE_API\b[^;{]*?\b(logcore_[A-Za-z0-9_]+)\s*\(")


def parse_lcov_functions(path: str) -> Dict[str, int]:
    """Return a mapping of function name to hit count from an lcov file.

    Supports both lcov 1.x (``FNDA:<hits>,<name>``) and lcov 2.x
    (``FNA:<index>,<hits>,<name>``) tracefile formats.
    """
    hits: Dict[str, int] = {}
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        for line in handle:
            line = line.rstrip("\r\n")
            match = FNDA_RE.match(line)
            if match:
                count, name = match.groups()
            else:
                match = FNA_RE.match(line)
                if not match:
                    continue
                count, name = match.groups()
            hits[name] = hits.get(name, 0) + int(count)
    return hits


def has_function_data(path: str) -> bool:
    """Return True when the lcov report contains function hit records.

    Accepts lcov 1.x ``FNDA`` and lcov 2.x ``FNA``. A report with only line
    data must not be silently reported as 0/N functions executed (RNF-011 fix).
    """
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        for line in handle:
            stripped = line.rstrip("\r\n")
            if FNDA_RE.match(stripped) or FNA_RE.match(stripped):
                return True
    return False


def parse_public_api(headers_dir: str) -> List[str]:
    """Extract public ``logcore_*`` function names from ``LOGCORE_API`` headers."""
    functions: List[str] = []
    seen = set()
    for root, _dirs, files in os.walk(headers_dir):
        for filename in sorted(files):
            if not filename.endswith(".h"):
                continue
            path = os.path.join(root, filename)
            with open(path, "r", encoding="utf-8", errors="replace") as handle:
                text = handle.read()
            for match in API_RE.finditer(text):
                name = match.group(1)
                if name not in seen:
                    seen.add(name)
                    functions.append(name)
    return functions


def build_report(info_path: str, public_functions: Iterable[str]) -> Dict[str, object]:
    """Build a report of executed/missing public API functions."""
    hits = parse_lcov_functions(info_path)
    names = list(dict.fromkeys(public_functions))
    missing = [name for name in names if hits.get(name, 0) <= 0]
    executed = len(names) - len(missing)
    return {
        "total": len(names),
        "executed": executed,
        "missing": missing,
        "complete": not missing,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "info",
        nargs="?",
        default="build/coverage/coverage.filtered.info",
        help="lcov-style coverage report (default: build/coverage/coverage.filtered.info)",
    )
    parser.add_argument(
        "--headers",
        default="include/logcore",
        help="directory with public headers (default: include/logcore)",
    )
    parser.add_argument(
        "--strict",
        action="store_true",
        help="exit 1 if any public function was not executed (default: informational only)",
    )
    parser.add_argument(
        "--require-function-data",
        action="store_true",
        help="exit 2 if the report has no FNA/FNDA records (CI guard against empty function data)",
    )
    args = parser.parse_args()

    if not os.path.isfile(args.info):
        print(f"coverage report not found: {args.info}")
        return 2
    if not os.path.isdir(args.headers):
        print(f"public headers directory not found: {args.headers}")
        return 2
    if args.require_function_data and not has_function_data(args.info):
        print(
            f"coverage report has no function data: {args.info}\n"
            "Expected FNA (lcov 2.x) or FNDA (lcov 1.x) records."
        )
        return 2

    public_functions = parse_public_api(args.headers)
    report = build_report(args.info, public_functions)
    total = int(report["total"])
    executed = int(report["executed"])
    missing = list(report["missing"])

    percent = (100.0 * executed / total) if total else 100.0
    print(f"Public API coverage: {executed}/{total} functions executed ({percent:.1f}%)")
    if missing:
        print("Not executed: " + ", ".join(missing))
        print("STATUS: INCOMPLETE")
        return 1 if args.strict else 0
    print("STATUS: COMPLETE")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
