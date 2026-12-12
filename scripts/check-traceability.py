#!/usr/bin/env python3
"""Minimal traceability consistency check (docs/specification.md §12.4)."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TRACE = ROOT / "docs" / "traceability.md"
ADR_DIR = ROOT / "docs" / "adr"

REQ_RE = re.compile(r"^(RF|RNF)-\d{3}$")
ROW_RE = re.compile(r"^\|([^|].*)\|$")
BACKTICK_RE = re.compile(r"`([^`]+)`")
MD_LINK_RE = re.compile(r"\[[^\]]+\]\(([^)]+)\)")
TEST_PATH_RE = re.compile(r"(tests/[\w./*\-]+\.(?:cpp|c|h|md|sh)|tests/[\w./*\-]+)")


def fail(msgs: list[str], msg: str) -> None:
    msgs.append(msg)


def norm(cell: str) -> str:
    return cell.strip()


def is_implemented(status: str) -> bool:
    s = status.lower()
    return any(k in s for k in ("implementada", "cubierto", "verificada"))


def path_exists(ref: str) -> bool:
    ref = ref.strip()
    if not ref or ref.startswith("http"):
        return True
    # ignore descriptive non-path refs
    if "/" not in ref and "." not in ref:
        return True
    # strip anchor
    ref = ref.split("#", 1)[0]
    if any(ch in ref for ch in "*?[]"):
        return any(ROOT.glob(ref))
    p = (ROOT / ref)
    return p.exists()


def extract_paths(text: str) -> list[str]:
    paths = []
    for m in BACKTICK_RE.finditer(text):
        token = m.group(1).strip()
        # split common combined refs
        for part in re.split(r"[\s,]+", token):
            part = part.strip().strip("()")
            if not part:
                continue
            if "/" in part or re.search(r"\.[a-zA-Z0-9]+$", part):
                # expand shorthand foo.h/.c
                m2 = re.match(r"^(.*)\.h/\.c$", part)
                if m2:
                    paths.append(m2.group(1) + ".h")
                    paths.append(m2.group(1) + ".c")
                else:
                    paths.append(part)
    return paths


def extract_test_paths(text: str) -> list[str]:
    paths = []
    for p in extract_paths(text):
        if p.startswith("tests/"):
            paths.append(p)
    # also catch plain test paths not in backticks
    for m in TEST_PATH_RE.finditer(text):
        p = m.group(1).strip().rstrip(".,)")
        if p.startswith("tests/"):
            paths.append(p)
    # de-dup preserve order
    seen = set()
    out = []
    for p in paths:
        if p not in seen:
            seen.add(p)
            out.append(p)
    return out


def parse_table(md: str) -> list[dict[str, str]]:
    lines = md.splitlines()
    rows = []
    headers = None
    for line in lines:
        if not line.startswith("|"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if headers is None:
            headers = cells
            continue
        if all(set(c) <= {"-", ":"} for c in cells):
            continue
        if len(cells) != len(headers):
            # pad/trim defensively
            if len(cells) < len(headers):
                cells += [""] * (len(headers) - len(cells))
            else:
                cells = cells[: len(headers)]
        rows.append(dict(zip(headers, cells)))
    return rows


def main() -> int:
    msgs: list[str] = []
    if not TRACE.exists():
        print(f"ERROR: missing {TRACE}")
        return 1
    rows = parse_table(TRACE.read_text(encoding="utf-8"))
    if not rows:
        fail(msgs, "traceability table has no data rows")

    seen: dict[str, int] = {}
    req_ids: set[str] = set()
    for i, row in enumerate(rows, start=1):
        rid = norm(row.get("Req ID", ""))
        if not REQ_RE.match(rid):
            fail(msgs, f"row {i}: invalid Req ID '{rid}'")
            continue
        if rid in seen:
            fail(msgs, f"duplicate Req ID '{rid}' (rows {seen[rid]} and {i})")
        seen[rid] = i
        req_ids.add(rid)

    # known ADR IDs from files
    adr_files = {p.name for p in ADR_DIR.glob("[0-9][0-9][0-9][0-9]-*.md")}
    adr_ids = set()
    for name in adr_files:
        m = re.match(r"(\d{4})-", name)
        if m:
            adr_ids.add(f"ADR-{m.group(1)}")

    referenced_test_files: set[str] = set()

    for i, row in enumerate(rows, start=1):
        rid = norm(row.get("Req ID", ""))
        design = norm(row.get("Diseño", ""))
        adr = norm(row.get("ADR", ""))
        comps = norm(row.get("Componentes", ""))
        tests = norm(row.get("Tests", ""))
        status = norm(row.get("Estado", ""))
        evidence = norm(row.get("Evidencia CI", ""))
        notes = norm(row.get("Notas", ""))

        # Design refs
        for m in MD_LINK_RE.finditer(design):
            ref = m.group(1).strip()
            if ref and not ref.startswith("http"):
                target = (TRACE.parent / ref).resolve()
                if not target.exists():
                    fail(msgs, f"{rid}: missing design reference '{ref}'")

        # ADR refs
        for m in MD_LINK_RE.finditer(adr):
            ref = m.group(1).strip()
            target = (TRACE.parent / ref).resolve()
            if not target.exists():
                fail(msgs, f"{rid}: missing ADR reference '{ref}'")
        for m in re.finditer(r"ADR-(\d{4})", adr):
            aid = f"ADR-{m.group(1)}"
            if aid not in adr_ids:
                fail(msgs, f"{rid}: references unknown {aid}")

        # Component refs
        for p in extract_paths(comps):
            if p.startswith("tests/"):
                # component column shouldn't point to tests, but tolerate
                pass
            if not path_exists(p):
                fail(msgs, f"{rid}: missing component reference '{p}'")

        # Test refs
        test_paths = extract_test_paths(tests)
        for p in test_paths:
            referenced_test_files.add(p)
            if not path_exists(p):
                fail(msgs, f"{rid}: missing test reference '{p}'")

        if not tests and not notes:
            fail(msgs, f"{rid}: no tests and no justification/notes")

        if is_implemented(status):
            if not evidence or evidence.lower() == "pendiente":
                fail(msgs, f"{rid}: implemented/covered/verified but missing CI evidence")

    # Tests without requirement association (conservative)
    test_files = []
    for base in [ROOT / "tests" / "unit", ROOT / "tests" / "smoke", ROOT / "tests" / "bench"]:
        if base.exists():
            for p in base.rglob("*"):
                if p.is_file() and p.suffix in {".c", ".cpp"}:
                    test_files.append(p)
    for p in test_files:
        rel = p.relative_to(ROOT).as_posix()
        text = p.read_text(encoding="utf-8", errors="ignore")
        if "TRACEABILITY: exempt" in text:
            continue
        if rel in referenced_test_files:
            continue
        # allow if mentioned by basename in table (already captured) or if requirement id appears in file
        if any(rid in text for rid in req_ids):
            # has req id but not referenced in table -> flag
            fail(msgs, f"test '{rel}' mentions requirement IDs but is not referenced in docs/traceability.md")
            continue
        # also allow CMake-only association via labels? be conservative: require reference or exemption
        fail(msgs, f"test '{rel}' has no requirement association/reference in traceability (add row reference or TRACEABILITY: exempt)")

    # dangling ADR refs in markdown docs? (light check)
    # Also detect references to RF/RNF IDs in traceability-like tables? not needed.

    if msgs:
        print("Traceability check failed:")
        for m in msgs:
            print(f"- {m}")
        return 1
    print(f"Traceability check OK ({len(rows)} requirements).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
