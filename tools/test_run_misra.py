"""Focused tests for analyzer failure handling; run with python -m unittest discover -s tools."""

import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest import mock

import run_misra


class RunnerTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.directory = Path(self.temp.name)
        self.addon = self.directory / "misra.py"
        self.addon.write_bytes(b"addon fixture")
        self.report = self.directory / "report.xml"
        self.report.write_text("stale", encoding="utf-8")
        self.args = argparse.Namespace(cppcheck="cppcheck", addon=str(self.addon),
                                       report=str(self.report))
        patcher = mock.patch.object(run_misra, "ADDON_HASHES", {
            "misra.py": hashlib.sha256(b"addon fixture").hexdigest()})
        path_patcher = mock.patch("run_misra.shutil.which", return_value=str(self.directory / "cppcheck"))
        path_patcher.start()
        self.addCleanup(path_patcher.stop)
        patcher.start()
        self.addCleanup(patcher.stop)

    def test_bad_hash_preserves_previous_report(self):
        self.addon.write_bytes(b"modified")
        with self.assertRaises(ValueError):
            run_misra.run(self.args)
        self.assertEqual(self.report.read_text(encoding="utf-8"), "stale")

    def test_missing_addon_preserves_previous_report(self):
        self.addon.unlink()
        with self.assertRaises(OSError):
            run_misra.run(self.args)
        self.assertEqual(self.report.read_text(encoding="utf-8"), "stale")

    @mock.patch("run_misra.subprocess.run")
    def test_bad_version_preserves_previous_report(self, execute):
        execute.return_value = subprocess.CompletedProcess([], 0, "Cppcheck 1.0\n", "")
        with self.assertRaises(ValueError):
            run_misra.run(self.args)
        self.assertEqual(self.report.read_text(encoding="utf-8"), "stale")

    def simulate_report(self, xml, returncode=42):
        def execute(command, **_kwargs):
            if "--version" in command:
                return subprocess.CompletedProcess(command, 0, "Cppcheck 2.23.0\n", "")
            output = next(arg.split("=", 1)[1] for arg in command if arg.startswith("--output-file="))
            Path(output).write_text(xml, encoding="utf-8")
            return subprocess.CompletedProcess(command, returncode, "", "")
        return execute

    def test_internal_error_preserves_previous_report(self):
        xml = ('<results version="2"><cppcheck version="2.23.0"/><errors>'
               '<error id="internalError" msg="addon failed"/></errors></results>')
        with mock.patch("run_misra.subprocess.run", side_effect=self.simulate_report(xml)):
            with self.assertRaises(RuntimeError):
                run_misra.run(self.args)
        self.assertEqual(self.report.read_text(encoding="utf-8"), "stale")

    def test_invalid_xml_preserves_previous_report(self):
        with mock.patch("run_misra.subprocess.run", side_effect=self.simulate_report("bad")):
            with self.assertRaises(run_misra.ET.ParseError):
                run_misra.run(self.args)
        self.assertEqual(self.report.read_text(encoding="utf-8"), "stale")

    def test_findings_exit_with_empty_report_is_failure(self):
        xml = '<results version="2"><cppcheck version="2.23.0"/><errors/></results>'
        with mock.patch("run_misra.subprocess.run", side_effect=self.simulate_report(xml)):
            with self.assertRaises(ValueError):
                run_misra.run(self.args)
        self.assertEqual(self.report.read_text(encoding="utf-8"), "stale")

    def test_missing_include_preserves_previous_report(self):
        xml = ('<results version="2"><cppcheck version="2.23.0"/><errors>'
               '<error id="missingInclude" msg="project header unavailable"/></errors></results>')
        with mock.patch("run_misra.subprocess.run", side_effect=self.simulate_report(xml)):
            with self.assertRaises(RuntimeError):
                run_misra.run(self.args)
        self.assertEqual(self.report.read_text(encoding="utf-8"), "stale")

    def test_findings_are_preserved_without_gate(self):
        xml = ('<results version="2"><cppcheck version="2.23.0"/><errors>'
               '<error id="misra-c2012-8.7" severity="style"/></errors></results>')
        with mock.patch("run_misra.subprocess.run", side_effect=self.simulate_report(xml)):
            run_misra.run(self.args)
        self.assertEqual(self.report.read_text(encoding="utf-8"), xml)


if __name__ == "__main__":
    unittest.main()
