#!/usr/bin/env python3
"""Generate the per-artifact build manifest for a LogCore release (§14.3)."""

from __future__ import annotations

import argparse
import json
import os
import re
from typing import Dict

TAG_RE = re.compile(r"^v(\d+\.\d+\.\d+)$")


def build_manifest(
    *,
    tag: str,
    platform: str,
    architecture: str,
    compiler: str,
    shared: str,
    artifact: str,
) -> Dict[str, object]:
    """Return a normalized manifest describing one release artifact."""
    match = TAG_RE.match(tag)
    if not match:
        raise ValueError(f"invalid release tag: {tag}")
    if shared not in ("ON", "OFF"):
        raise ValueError(f"shared must be ON or OFF, got: {shared}")

    return {
        "schema_version": 1,
        "version": match.group(1),
        "tag": tag,
        "platform": platform,
        "architecture": architecture,
        "compiler": compiler,
        "configuration": "Release",
        "shared": shared == "ON",
        "artifact": artifact,
    }


def write_manifest(manifest: Dict[str, object], *paths: str) -> None:
    """Write the same manifest to one or more paths."""
    content = json.dumps(manifest, indent=2, sort_keys=True) + "\n"
    for path in paths:
        parent = os.path.dirname(path)
        if parent:
            os.makedirs(parent, exist_ok=True)
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(content)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag", required=True, help="release tag, e.g. v1.0.0")
    parser.add_argument("--platform", required=True, help="platform name, e.g. linux-gcc")
    parser.add_argument("--architecture", required=True, help="target architecture, e.g. x86_64")
    parser.add_argument("--compiler", required=True, help="compiler, e.g. gcc")
    parser.add_argument("--shared", required=True, choices=("ON", "OFF"))
    parser.add_argument("--artifact", required=True, help="package name without extension")
    parser.add_argument("--output", required=True, help="manifest copy for the package")
    parser.add_argument("--side-output", help="manifest copy for release aggregation")
    args = parser.parse_args()

    try:
        manifest = build_manifest(
            tag=args.tag,
            platform=args.platform,
            architecture=args.architecture,
            compiler=args.compiler,
            shared=args.shared,
            artifact=args.artifact,
        )
    except ValueError as error:
        print(error)
        return 2

    outputs = [args.output]
    if args.side_output:
        outputs.append(args.side_output)
    write_manifest(manifest, *outputs)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
