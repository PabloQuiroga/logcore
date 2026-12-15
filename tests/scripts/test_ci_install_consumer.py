#!/usr/bin/env python3
"""Guards for the CI install + independent consumer smoke job (spec §13.3)."""

import os
import re
import sys
import unittest

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(REPO_ROOT, "scripts"))


class InstallConsumerWorkflowTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        path = os.path.join(REPO_ROOT, ".github", "workflows", "ci.yml")
        with open(path, "r", encoding="utf-8") as handle:
            cls.text = handle.read()
        match = re.search(
            r"^  install-consumer:\n(.*?)(?=^  [A-Za-z0-9_-]+:\n|\Z)",
            cls.text,
            re.MULTILINE | re.DOTALL,
        )
        cls.section = match.group(1) if match else ""

    def test_job_covers_full_platform_and_shared_matrix(self) -> None:
        self.assertTrue(self.section, "install-consumer job is missing")
        for platform in ("macos-appleclang", "linux-gcc", "linux-clang", "windows-msvc"):
            self.assertIn(platform, self.section)
        self.assertIn("shared: [OFF, ON]", self.section)

    def test_job_installs_and_builds_both_independent_consumers(self) -> None:
        self.assertIn("install-consumer-smoke.sh", self.section)
        self.assertIn("--shared", self.section)
        self.assertIn("--install-dir", self.section)

    def test_examples_use_installed_package_target(self) -> None:
        for example in ("c-basic", "cpp-basic"):
            path = os.path.join(REPO_ROOT, "examples", example, "CMakeLists.txt")
            with open(path, "r", encoding="utf-8") as handle:
                text = handle.read()
            self.assertIn("find_package(LogCore CONFIG REQUIRED)", text)
            self.assertIn("LogCore::LogCore", text)


class InstallConsumerScriptTests(unittest.TestCase):
    def test_script_checks_headers_config_and_runtime_exports(self) -> None:
        path = os.path.join(REPO_ROOT, "scripts", "install-consumer-smoke.sh")
        with open(path, "r", encoding="utf-8") as handle:
            text = handle.read()
        self.assertIn("include/logcore/logger.h", text)
        self.assertIn("LogCoreConfig.cmake", text)
        self.assertIn("LD_LIBRARY_PATH", text)
        self.assertIn("DYLD_LIBRARY_PATH", text)
        self.assertIn("for example in c-basic cpp-basic", text)
        self.assertIn('cp -R "$repo_root/examples/$example"', text)


if __name__ == "__main__":
    unittest.main()
