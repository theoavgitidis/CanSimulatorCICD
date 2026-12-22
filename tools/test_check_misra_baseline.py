"""Tests for the production MISRA baseline gate."""

import json
from pathlib import Path
import tempfile
import unittest
import xml.etree.ElementTree as ET

import check_misra_baseline as gate


class BaselineTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.directory = Path(self.temp.name)
        self.baseline = self.directory / "baseline.json"
        self.report = self.directory / "report.xml"
        self.baseline.write_text(json.dumps({"schema_version": 1, "cppcheck_version": "2.23.0",
                                             "allowed_findings": []}), encoding="utf-8")

    def write_report(self, diagnostics, version="2.23.0"):
        root = ET.Element("results", version="2")
        ET.SubElement(root, "cppcheck", version=version)
        errors = ET.SubElement(root, "errors")
        for identifier, severity, files in diagnostics:
            item = ET.SubElement(errors, "error", id=identifier, severity=severity, msg="example")
            for path in files:
                ET.SubElement(item, "location", file=path, line="7", column="2")
        ET.ElementTree(root).write(self.report, encoding="utf-8", xml_declaration=True)

    def test_test_only_and_information_pass(self):
        self.write_report([("misra-c2012-9.3", "style", [r".\CanDisplay\tests\candisplay_decode_test.c"]),
                           ("missingIncludeSystem", "information", []),
                           ("someStyle", "style", ["./CanDisplay/tests/candisplay_decode_test.c"])])
        tree = ET.parse(self.report)
        tree.find("errors/error/location").set("column", "0")
        tree.write(self.report, encoding="utf-8")
        self.assertTrue(gate.check(self.report, self.baseline))

    def test_production_misra_and_generic_fail(self):
        for identifier, severity in [("misra-c2012-8.7", "information"), ("uninitvar", "error")]:
            with self.subTest(identifier=identifier):
                self.write_report([(identifier, severity, ["./CanDisplay/src/candisplay_decode.c"])])
                self.assertFalse(gate.check(self.report, self.baseline))

    def test_header_and_mixed_locations_fail(self):
        self.write_report([("issue", "warning", ["CanDisplay/tests/candisplay_decode_test.c",
                                                   "CanDisplay/include/candisplay/candisplay_decode.h"])])
        self.assertFalse(gate.check(self.report, self.baseline))

    def test_unknown_and_missing_locations_fail(self):
        for files in [[], ["other.c"], ["prefix/CanDisplay/tests/candisplay_decode_test.c"],
                      ["../CanDisplay/tests/candisplay_decode_test.c"],
                      ["/CanDisplay/tests/candisplay_decode_test.c"], [""]]:
            with self.subTest(files=files):
                self.write_report([("issue", "style", files)])
                self.assertFalse(gate.check(self.report, self.baseline))

    def test_operational_failure_fails_even_as_information(self):
        self.write_report([("missingInclude", "information", ["CanDisplay/tests/candisplay_decode_test.c"])])
        with self.assertRaises(ValueError):
            gate.check(self.report, self.baseline)

    def test_malformed_missing_and_wrong_version_fail(self):
        with self.assertRaises(OSError):
            gate.check(self.report, self.baseline)
        self.report.write_text("bad", encoding="utf-8")
        with self.assertRaises(ET.ParseError):
            gate.check(self.report, self.baseline)
        self.write_report([], version="1.0")
        with self.assertRaises(ValueError):
            gate.check(self.report, self.baseline)
        self.report.write_text('<results version="2"><cppcheck version="2.23.0"/><errors><error id="x"/></errors></results>', encoding="utf-8")
        with self.assertRaises(ValueError):
            gate.check(self.report, self.baseline)

    def test_approved_exact_finding_and_occurrence_count(self):
        finding = {"id": "issue", "severity": "style", "msg": "example",
                   "locations": [{"file": "CanDisplay/src/candisplay_decode.c", "line": "7", "column": "2"}],
                   "count": 1, "approval": "review-123", "justification": "Reviewed individually"}
        self.baseline.write_text(json.dumps({"schema_version": 1, "cppcheck_version": "2.23.0",
                                             "allowed_findings": [finding]}), encoding="utf-8")
        frame = ("issue", "style", ["./CanDisplay/src/candisplay_decode.c"])
        self.write_report([frame])
        self.assertTrue(gate.check(self.report, self.baseline))
        self.write_report([frame, frame])
        self.assertFalse(gate.check(self.report, self.baseline))
        self.write_report([frame])
        tree = ET.parse(self.report)
        tree.find("errors/error/location").set("line", "8")
        tree.write(self.report, encoding="utf-8")
        self.assertFalse(gate.check(self.report, self.baseline))
        self.write_report([frame])
        tree = ET.parse(self.report)
        tree.find("errors/error").set("msg", "changed")
        tree.write(self.report, encoding="utf-8")
        self.assertFalse(gate.check(self.report, self.baseline))

    def test_approved_mixed_locations_match_regardless_of_order(self):
        finding = {"id": "issue", "severity": "style", "msg": "example",
                   "locations": [{"file": "CanDisplay/src/candisplay_decode.c", "line": "7", "column": "2"},
                                 {"file": "CanDisplay/tests/candisplay_decode_test.c", "line": "7", "column": "2"}],
                   "count": 1, "approval": "review-123", "justification": "Reviewed individually"}
        self.baseline.write_text(json.dumps({"schema_version": 1, "cppcheck_version": "2.23.0",
                                             "allowed_findings": [finding]}), encoding="utf-8")
        self.write_report([("issue", "style", ["CanDisplay/tests/candisplay_decode_test.c",
                                                "CanDisplay/src/candisplay_decode.c"])])
        self.assertTrue(gate.check(self.report, self.baseline))

    def test_approval_entries_require_complete_specific_metadata(self):
        finding = {"id": "issue", "severity": "style", "msg": "example",
                   "locations": [{"file": "CanDisplay/src/candisplay_decode.c", "line": "7", "column": "2"}],
                   "count": 1, "approval": "review-123", "justification": "Reviewed individually"}
        self.write_report([])
        invalid = [dict(finding, approval=""), dict(finding, count=0),
                   dict(finding, locations=[{"file": "other.c", "line": "7", "column": "2"}]),
                   dict(finding, locations=[{"file": "./CanDisplay/src/candisplay_decode.c", "line": "7", "column": "2"}]),
                   dict(finding, locations=[])]
        for entry in invalid:
            self.baseline.write_text(json.dumps({"schema_version": 1, "cppcheck_version": "2.23.0",
                                                 "allowed_findings": [entry]}), encoding="utf-8")
            with self.subTest(entry=entry), self.assertRaises(ValueError):
                gate.check(self.report, self.baseline)
        self.baseline.write_text(json.dumps({"schema_version": 1, "cppcheck_version": "2.23.0",
                                             "allowed_findings": [finding, finding]}), encoding="utf-8")
        with self.assertRaises(ValueError):
            gate.check(self.report, self.baseline)

    def test_unexpected_report_elements_fail(self):
        self.report.write_text('<results version="2"><cppcheck version="2.23.0"/><errors><unknown/></errors></results>', encoding="utf-8")
        with self.assertRaises(ValueError):
            gate.check(self.report, self.baseline)

    def test_bootstrap_requires_empty_baseline(self):
        self.write_report([])
        self.assertTrue(gate.check(self.report, self.baseline, require_empty=True))
        finding = {"id": "issue", "severity": "style", "msg": "example",
                   "locations": [{"file": "CanDisplay/src/candisplay_decode.c", "line": "7", "column": "2"}],
                   "count": 1, "approval": "review-123", "justification": "Reviewed individually"}
        self.baseline.write_text(json.dumps({"schema_version": 1, "cppcheck_version": "2.23.0",
                                             "allowed_findings": [finding]}), encoding="utf-8")
        with self.assertRaises(ValueError):
            gate.check(self.report, self.baseline, require_empty=True)

    def test_invalid_baseline_fails(self):
        self.write_report([])
        for baseline in [{"schema_version": 1, "cppcheck_version": "2.23.0", "allowed_findings": [{}]},
                         {"schema_version": 1, "cppcheck_version": "wrong", "allowed_findings": []},
                         {}]:
            self.baseline.write_text(json.dumps(baseline), encoding="utf-8")
            with self.subTest(baseline=baseline), self.assertRaises(ValueError):
                gate.check(self.report, self.baseline)


if __name__ == "__main__":
    unittest.main()
