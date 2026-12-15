#!/usr/bin/env python3
"""Generate an SPDX 2.3 SBOM from the third-party inventory (spec §14.3/§18.2)."""

from __future__ import annotations

import argparse
import json
import os
import re
from datetime import datetime, timezone
from typing import Dict, List

TAG_RE = re.compile(r"^v(\d+\.\d+\.\d+)$")
LINK_RE = re.compile(r"\]\((https?://[^)]+)\)")
DOCUMENT_ID = "SPDXRef-DOCUMENT"
LOGCORE_ID = "SPDXRef-Package-logcore"


def _slug(name: str) -> str:
    return re.sub(r"[^A-Za-z0-9]+", "-", name).strip("-").lower()


def _parse_inventory(path: str) -> List[Dict[str, str]]:
    """Read the Markdown inventory table; no third-party parser is needed."""
    components: List[Dict[str, str]] = []
    with open(path, "r", encoding="utf-8") as handle:
        for line in handle:
            stripped = line.strip()
            if not stripped.startswith("|"):
                continue
            cells = [cell.strip() for cell in stripped.strip("|").split("|")]
            if len(cells) < 5:
                continue
            name = cells[0]
            if not name or name == "Nombre" or re.fullmatch(r"[-: ]+", name):
                continue
            link = LINK_RE.search(cells[4])
            components.append(
                {
                    "name": name,
                    "version": cells[1],
                    "license": cells[2],
                    "purpose": cells[3],
                    "download": link.group(1) if link else "NOASSERTION",
                }
            )
    return components


def _package(
    *,
    name: str,
    spdx_id: str,
    version: str,
    license_id: str,
    download: str,
    description: str,
) -> Dict[str, object]:
    return {
        "name": name,
        "SPDXID": spdx_id,
        "versionInfo": version,
        "downloadLocation": download,
        "filesAnalyzed": False,
        "licenseConcluded": license_id,
        "licenseDeclared": license_id,
        "copyrightText": "NOASSERTION",
        "supplier": "NOASSERTION",
        "description": description,
    }


def build_sbom(*, tag: str, inventory_path: str, created: str) -> Dict[str, object]:
    """Return a deterministic SPDX 2.3 JSON document for a release tag."""
    match = TAG_RE.match(tag)
    if not match:
        raise ValueError(f"invalid release tag: {tag}")
    version = match.group(1)

    packages: List[Dict[str, object]] = [
        _package(
            name="LogCore",
            spdx_id=LOGCORE_ID,
            version=version,
            license_id="MIT",
            download="https://github.com/PabloQuiroga/logcore",
            description="Structured logging library for C17",
        )
    ]
    relationships: List[Dict[str, str]] = [
        {
            "spdxElementId": DOCUMENT_ID,
            "relationshipType": "DESCRIBES",
            "relatedSpdxElement": LOGCORE_ID,
        }
    ]

    for component in _parse_inventory(inventory_path):
        component_id = f"SPDXRef-Package-{_slug(component['name'])}"
        packages.append(
            _package(
                name=component["name"],
                spdx_id=component_id,
                version=component["version"],
                license_id=component["license"],
                download=component["download"],
                description=component["purpose"],
            )
        )
        relationships.append(
            {
                "spdxElementId": LOGCORE_ID,
                "relationshipType": "DEPENDS_ON",
                "relatedSpdxElement": component_id,
            }
        )

    return {
        "spdxVersion": "SPDX-2.3",
        "dataLicense": "CC0-1.0",
        "SPDXID": DOCUMENT_ID,
        "name": f"logcore-{version}",
        "documentNamespace": (
            f"https://github.com/PabloQuiroga/logcore/spdxdocs/logcore-{version}-{tag}"
        ),
        "creationInfo": {
            "created": created,
            "creators": [
                "Tool: LogCore release metadata generator",
                "Organization: LogCore",
            ],
            "licenseListVersion": "3.25",
        },
        "packages": packages,
        "relationships": relationships,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag", required=True, help="release tag, e.g. v1.0.0")
    parser.add_argument(
        "--inventory",
        default=os.path.join("docs", "third-party-inventory.md"),
        help="path to the third-party inventory Markdown table",
    )
    parser.add_argument("--output", required=True, help="SPDX JSON output path")
    parser.add_argument("--created", help="ISO-8601 timestamp (defaults to now)")
    args = parser.parse_args()

    created = args.created or datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    try:
        document = build_sbom(
            tag=args.tag,
            inventory_path=args.inventory,
            created=created,
        )
    except (ValueError, OSError) as error:
        print(error)
        return 2

    parent = os.path.dirname(args.output)
    if parent:
        os.makedirs(parent, exist_ok=True)
    with open(args.output, "w", encoding="utf-8") as handle:
        json.dump(document, handle, indent=2, sort_keys=True)
        handle.write("\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
