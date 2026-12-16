#!/usr/bin/env python3
"""Guards for the RNF-020 reference/candidate binary-compat smoke."""

import os
import unittest

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))


class AbiCompatSmokeTests(unittest.TestCase):
    def test_script_exists_and_uses_reference_headers(self) -> None:
        path = os.path.join(REPO_ROOT, "scripts", "abi-compat-smoke.sh")
        with open(path, "r", encoding="utf-8") as handle:
            text = handle.read()
        self.assertIn("--reference-ref", text)
        self.assertIn("git -C", text)
        self.assertIn("include/logcore", text)
        self.assertIn("LOGCORE_REFERENCE_INCLUDE", text)
        self.assertIn("LOGCORE_CANDIDATE_LIBRARY", text)

    def test_ci_has_abi_compat_job(self) -> None:
        path = os.path.join(REPO_ROOT, ".github", "workflows", "ci.yml")
        with open(path, "r", encoding="utf-8") as handle:
            text = handle.read()
        self.assertIn("abi-compat", text)
        self.assertIn("abi-compat-smoke.sh", text)
        self.assertIn("--reference-ref v0.2.0", text)


if __name__ == "__main__":
    unittest.main()
