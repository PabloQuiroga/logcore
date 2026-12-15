#!/usr/bin/env python3
"""Unit tests for scripts/public_api_coverage.py (RNF-011)."""

import os
import sys
import tempfile
import unittest

REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
sys.path.insert(0, os.path.join(REPO_ROOT, "scripts"))

import public_api_coverage as pac  # noqa: E402


class PublicApiCoverageTests(unittest.TestCase):
    def _write_info(self, directory: str, content: str) -> str:
        path = os.path.join(directory, "coverage.info")
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(content)
        return path

    def test_parse_functions_extracts_names_and_hit_counts(self) -> None:
        info = "\n".join([
            "TN:",
            "SF:/repo/src/core/logcore_logger.c",
            "FN:10,logcore_logger_create",
            "FNDA:3,logcore_logger_create",
            "FN:20,logcore_logger_destroy",
            "FNDA:0,logcore_logger_destroy",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            functions = pac.parse_lcov_functions(path)

        self.assertEqual(
            functions,
            {"logcore_logger_create": 3, "logcore_logger_destroy": 0},
        )

    def test_parse_ignores_unrelated_fn_records(self) -> None:
        info = "\n".join([
            "SF:/repo/src/internal/helper.c",
            "FN:5,static_helper",
            "FNDA:1,static_helper",
            "FN:9,logcore_sink_get_id",
            "FNDA:2,logcore_sink_get_id",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            functions = pac.parse_lcov_functions(path)

        self.assertEqual(functions, {"static_helper": 1, "logcore_sink_get_id": 2})

    def test_public_api_coverage_reports_missing_public_functions(self) -> None:
        info = "\n".join([
            "SF:/repo/src/core/logcore_logger.c",
            "FN:10,logcore_logger_create",
            "FNDA:3,logcore_logger_create",
            "FN:20,logcore_logger_destroy",
            "FNDA:0,logcore_logger_destroy",
            "FN:30,internal_only",
            "FNDA:0,internal_only",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            report = pac.build_report(
                path,
                public_functions=["logcore_logger_create", "logcore_logger_destroy", "logcore_missing"],
            )

        self.assertEqual(report["total"], 3)
        self.assertEqual(report["executed"], 1)
        self.assertEqual(report["missing"], ["logcore_logger_destroy", "logcore_missing"])
        self.assertFalse(report["complete"])

    def test_public_api_coverage_complete_when_all_public_functions_hit(self) -> None:
        info = "\n".join([
            "SF:/repo/src/core/logcore_logger.c",
            "FN:10,logcore_logger_create",
            "FNDA:3,logcore_logger_create",
            "FN:20,logcore_logger_destroy",
            "FNDA:1,logcore_logger_destroy",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            report = pac.build_report(
                path,
                public_functions=["logcore_logger_create", "logcore_logger_destroy"],
            )

        self.assertEqual(report["total"], 2)
        self.assertEqual(report["executed"], 2)
        self.assertEqual(report["missing"], [])
        self.assertTrue(report["complete"])

    def test_parse_public_api_declarations_from_headers(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            headers = os.path.join(directory, "include", "logcore")
            os.makedirs(headers, exist_ok=True)
            with open(os.path.join(headers, "logger.h"), "w", encoding="utf-8") as handle:
                handle.write(
                    "LOGCORE_API LogStatus logcore_logger_create(Logger **out_logger);\n"
                    "LOGCORE_API LogStatus logcore_logger_set_level(\n"
                    "    Logger *logger, LogLevel level);\n"
                )
            functions = pac.parse_public_api(headers)

        self.assertEqual(
            functions,
            ["logcore_logger_create", "logcore_logger_set_level"],
        )


if __name__ == "__main__":
    unittest.main()
