#!/usr/bin/env python3
"""Unit tests for release manifest and SBOM generators (spec §14.3/§20.2)."""

import hashlib
import json
import os
import sys
import tempfile
import unittest

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(REPO_ROOT, "scripts"))

import generate_build_manifest as gbm  # noqa: E402
import generate_release_manifest as grm  # noqa: E402
import generate_sbom as gs  # noqa: E402


class BuildManifestTests(unittest.TestCase):
    def test_build_manifest_normalizes_tag_and_shared(self) -> None:
        manifest = gbm.build_manifest(
            tag="v1.0.0",
            platform="linux-gcc",
            architecture="x86_64",
            compiler="gcc",
            shared="ON",
            artifact="logcore-v1.0.0-linux-gcc-Release-shared-ON",
        )
        self.assertEqual(manifest["schema_version"], 1)
        self.assertEqual(manifest["version"], "1.0.0")
        self.assertEqual(manifest["tag"], "v1.0.0")
        self.assertEqual(manifest["platform"], "linux-gcc")
        self.assertEqual(manifest["architecture"], "x86_64")
        self.assertEqual(manifest["compiler"], "gcc")
        self.assertEqual(manifest["configuration"], "Release")
        self.assertTrue(manifest["shared"])
        self.assertEqual(
            manifest["artifact"],
            "logcore-v1.0.0-linux-gcc-Release-shared-ON",
        )

    def test_build_manifest_rejects_unknown_shared_value(self) -> None:
        with self.assertRaises(ValueError):
            gbm.build_manifest(
                tag="v1.0.0",
                platform="linux-gcc",
                architecture="x86_64",
                compiler="gcc",
                shared="MAYBE",
                artifact="unused",
            )


class ReleaseManifestTests(unittest.TestCase):
    def _write_side_manifest(self, dist: str, artifact: str, platform: str, compiler: str) -> None:
        manifest = gbm.build_manifest(
            tag="v1.0.0",
            platform=platform,
            architecture="x86_64",
            compiler=compiler,
            shared="OFF",
            artifact=artifact,
        )
        with open(os.path.join(dist, f"{artifact}.manifest.json"), "w", encoding="utf-8") as handle:
            json.dump(manifest, handle)

    def test_release_manifest_includes_sha256_and_metadata(self) -> None:
        with tempfile.TemporaryDirectory() as dist:
            artifact = "logcore-v1.0.0-linux-gcc-Release-shared-OFF"
            package = os.path.join(dist, f"{artifact}.tar.gz")
            payload = b"fake package content"
            with open(package, "wb") as handle:
                handle.write(payload)
            self._write_side_manifest(dist, artifact, "linux-gcc", "gcc")

            manifest = grm.build_manifest(tag="v1.0.0", dist_dir=dist)

        self.assertEqual(manifest["version"], "1.0.0")
        self.assertEqual(manifest["tag"], "v1.0.0")
        self.assertEqual(len(manifest["artifacts"]), 1)
        entry = manifest["artifacts"][0]
        self.assertEqual(entry["file"], f"{artifact}.tar.gz")
        self.assertEqual(entry["platform"], "linux-gcc")
        self.assertEqual(entry["architecture"], "x86_64")
        self.assertEqual(entry["compiler"], "gcc")
        self.assertFalse(entry["shared"])
        self.assertEqual(entry["size_bytes"], len(payload))
        self.assertEqual(entry["sha256"], hashlib.sha256(payload).hexdigest())

    def test_release_manifest_fails_when_package_is_missing(self) -> None:
        with tempfile.TemporaryDirectory() as dist:
            artifact = "logcore-v1.0.0-macos-appleclang-Release-shared-ON"
            self._write_side_manifest(dist, artifact, "macos-appleclang", "appleclang")
            with self.assertRaises(FileNotFoundError):
                grm.build_manifest(tag="v1.0.0", dist_dir=dist)


class ReleaseWorkflowTests(unittest.TestCase):
    def test_workflow_generates_manifest_copy_sbom_and_checksums(self) -> None:
        path = os.path.join(REPO_ROOT, ".github", "workflows", "release.yml")
        with open(path, "r", encoding="utf-8") as handle:
            text = handle.read()

        self.assertIn("generate_build_manifest.py", text)
        self.assertIn("--output stage/release-manifest.json", text)
        self.assertIn('--side-output "dist/', text)
        self.assertIn("generate_release_manifest.py", text)
        self.assertIn("generate_sbom.py", text)
        self.assertIn("sha256sum * > SHA256SUMS.txt", text)


class SbomTests(unittest.TestCase):
    def test_sbom_describes_logcore_and_inventory_component(self) -> None:
        inventory = os.path.join(REPO_ROOT, "docs", "third-party-inventory.md")
        document = gs.build_sbom(
            tag="v1.0.0",
            inventory_path=inventory,
            created="2026-12-15T00:00:00Z",
        )

        self.assertEqual(document["spdxVersion"], "SPDX-2.3")
        self.assertEqual(document["dataLicense"], "CC0-1.0")
        self.assertEqual(document["SPDXID"], "SPDXRef-DOCUMENT")
        self.assertEqual(document["name"], "logcore-1.0.0")
        self.assertEqual(document["creationInfo"]["created"], "2026-12-15T00:00:00Z")

        packages = {package["name"]: package for package in document["packages"]}
        self.assertIn("LogCore", packages)
        self.assertEqual(packages["LogCore"]["versionInfo"], "1.0.0")
        self.assertEqual(packages["LogCore"]["licenseDeclared"], "MIT")

        self.assertIn("Unity", packages)
        self.assertEqual(packages["Unity"]["versionInfo"], "v2.7.0")
        self.assertEqual(packages["Unity"]["licenseDeclared"], "MIT")
        self.assertIn("https://github.com/ThrowTheSwitch/Unity", packages["Unity"]["downloadLocation"])

        relationships = document["relationships"]
        self.assertTrue(any(
            rel["relationshipType"] == "DESCRIBES"
            and rel["relatedSpdxElement"] == "SPDXRef-Package-logcore"
            for rel in relationships
        ))
        self.assertTrue(any(
            rel["relationshipType"] == "DEPENDS_ON"
            and rel["relatedSpdxElement"] != "SPDXRef-Package-logcore"
            for rel in relationships
        ))


if __name__ == "__main__":
    unittest.main()
