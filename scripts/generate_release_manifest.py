#!/usr/bin/env python3
"""Aggregate per-artifact manifests into the release manifest (spec §14.3)."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
from typing import Dict, List

TAG_RE = re.compile(r"^v(\d+\.\d+\.\d+)$")
METADATA_FIELDS = (
    "artifact",
    "version",
    "tag",
    "platform",
    "architecture",
    "compiler",
    "configuration",
    "shared",
)


def _sha256(path: str) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def _artifact_name(file_name: str) -> str:
    if file_name.endswith(".tar.gz"):
        return file_name[: -len(".tar.gz")]
    if file_name.endswith(".zip"):
        return file_name[: -len(".zip")]
    return ""


def build_manifest(*, tag: str, dist_dir: str) -> Dict[str, object]:
    """Build the aggregate manifest from the package and side-manifest files."""
    match = TAG_RE.match(tag)
    if not match:
        raise ValueError(f"invalid release tag: {tag}")

    artifacts: List[Dict[str, object]] = []
    for file_name in sorted(os.listdir(dist_dir)):
        artifact = _artifact_name(file_name)
        if not artifact:
            continue
        package = os.path.join(dist_dir, file_name)
        if not os.path.isfile(package):
            continue
        side_manifest = os.path.join(dist_dir, f"{artifact}.manifest.json")
        if not os.path.isfile(side_manifest):
            raise FileNotFoundError(f"missing build manifest for {file_name}: {side_manifest}")
        with open(side_manifest, "r", encoding="utf-8") as handle:
            side = json.load(handle)

        entry: Dict[str, object] = {field: side.get(field) for field in METADATA_FIELDS}
        entry["file"] = file_name
        entry["size_bytes"] = os.path.getsize(package)
        entry["sha256"] = _sha256(package)
        artifacts.append(entry)

    if not artifacts:
        raise FileNotFoundError(f"no release packages found in {dist_dir}")

    return {
        "schema_version": 1,
        "version": match.group(1),
        "tag": tag,
        "checksums_file": "SHA256SUMS.txt",
        "artifacts": artifacts,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag", required=True, help="release tag, e.g. v1.0.0")
    parser.add_argument("--dist-dir", required=True, help="directory with downloaded packages")
    parser.add_argument("--output", required=True, help="aggregate manifest output path")
    args = parser.parse_args()

    try:
        manifest = build_manifest(tag=args.tag, dist_dir=args.dist_dir)
    except (ValueError, FileNotFoundError, json.JSONDecodeError) as error:
        print(error)
        return 2

    parent = os.path.dirname(args.output)
    if parent:
        os.makedirs(parent, exist_ok=True)
    with open(args.output, "w", encoding="utf-8") as handle:
        json.dump(manifest, handle, indent=2, sort_keys=True)
        handle.write("\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
