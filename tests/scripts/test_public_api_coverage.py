#!/usr/bin/env python3
"""Unit tests for scripts/public_api_coverage.py (RNF-011)."""

import io
import os
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from unittest.mock import patch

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

    def test_parse_functions_extracts_lcov2_fna_hits(self) -> None:
        # lcov 2.x uses FNA:<index>,<hits>,<name> instead of FNDA:<hits>,<name>.
        info = "\n".join([
            "SF:/home/runner/work/logcore/logcore/src/core/logcore_core.c",
            "FNL:0,103,133",
            "FNA:0,2136,logcore_logger_create",
            "FNL:1,135,192",
            "FNA:1,0,logcore_logger_destroy",
            "FNF:2",
            "FNH:1",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            functions = pac.parse_lcov_functions(path)

        self.assertEqual(
            functions,
            {"logcore_logger_create": 2136, "logcore_logger_destroy": 0},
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

    def test_has_function_data_detects_fnda_records(self) -> None:
        info = "\n".join([
            "SF:/repo/src/core/logcore_core.c",
            "FN:10,logcore_logger_create",
            "FNDA:3,logcore_logger_create",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            self.assertTrue(pac.has_function_data(path))

    def test_has_function_data_detects_lcov2_fna_records(self) -> None:
        info = "\n".join([
            "SF:/home/runner/work/logcore/logcore/src/core/logcore_core.c",
            "FNA:0,2136,logcore_logger_create",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            self.assertTrue(pac.has_function_data(path))

    def test_has_function_data_false_without_hit_records(self) -> None:
        # Report with only line data: the check must fail loudly, not report 0/N.
        info = "\n".join([
            "SF:/home/runner/work/logcore/logcore/src/core/logcore_core.c",
            "DA:10,1",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            self.assertFalse(pac.has_function_data(path))

    def test_main_fails_loudly_when_function_data_is_required_and_absent(self) -> None:
        info = "\n".join([
            "SF:/repo/src/core/logcore_core.c",
            "DA:10,1",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            headers = os.path.join(directory, "include", "logcore")
            os.makedirs(headers, exist_ok=True)
            with open(os.path.join(headers, "logger.h"), "w", encoding="utf-8") as handle:
                handle.write("LOGCORE_API LogStatus logcore_logger_create(Logger **out_logger);\n")

            argv = [
                "public_api_coverage.py", path,
                "--headers", headers,
                "--require-function-data",
            ]
            output = io.StringIO()
            with patch.object(sys, "argv", argv), redirect_stdout(output):
                code = pac.main()

        self.assertEqual(code, 2)
        self.assertIn("no function data", output.getvalue())
        self.assertIn("FNA", output.getvalue())

    def test_main_accepts_report_with_function_data_when_required(self) -> None:
        info = "\n".join([
            "SF:/repo/src/core/logcore_core.c",
            "FN:10,logcore_logger_create",
            "FNDA:3,logcore_logger_create",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            headers = os.path.join(directory, "include", "logcore")
            os.makedirs(headers, exist_ok=True)
            with open(os.path.join(headers, "logger.h"), "w", encoding="utf-8") as handle:
                handle.write("LOGCORE_API LogStatus logcore_logger_create(Logger **out_logger);\n")

            argv = [
                "public_api_coverage.py", path,
                "--headers", headers,
                "--require-function-data",
            ]
            output = io.StringIO()
            with patch.object(sys, "argv", argv), redirect_stdout(output):
                code = pac.main()

        self.assertEqual(code, 0)
        self.assertIn("STATUS: COMPLETE", output.getvalue())


class Lcov2FormatTests(unittest.TestCase):
    """Guard compatibility with the lcov 2.x tracefile format used by CI."""

    def _write_info(self, directory: str, content: str) -> str:
        path = os.path.join(directory, "coverage.info")
        with open(path, "w", encoding="utf-8") as handle:
            handle.write(content)
        return path

    def test_real_artifact_shape_is_parsed(self) -> None:
        info = "\n".join([
            "TN:",
            "SF:/home/runner/work/logcore/logcore/src/core/logcore_core.c",
            "FNL:0,103,133",
            "FNA:0,2136,logcore_logger_create",
            "FNL:1,135,192",
            "FNA:1,2,logcore_logger_destroy",
            "FNF:2",
            "FNH:2",
            "DA:103,2136",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            functions = pac.parse_lcov_functions(path)
            report = pac.build_report(
                path,
                public_functions=["logcore_logger_create", "logcore_logger_destroy"],
            )

        self.assertEqual(
            functions,
            {"logcore_logger_create": 2136, "logcore_logger_destroy": 2},
        )
        self.assertTrue(report["complete"])

    def test_summary_records_are_not_counted_as_functions(self) -> None:
        info = "\n".join([
            "SF:/repo/src/core/logcore_core.c",
            "FNF:2",
            "FNH:2",
            "end_of_record",
            "",
        ])
        with tempfile.TemporaryDirectory() as directory:
            path = self._write_info(directory, info)
            self.assertEqual(pac.parse_lcov_functions(path), {})
            self.assertFalse(pac.has_function_data(path))


if __name__ == "__main__":
    unittest.main()
