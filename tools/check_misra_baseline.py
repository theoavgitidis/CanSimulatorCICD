#!/usr/bin/env python3
"""Check production diagnostics against a reviewed exact-identity baseline."""

import argparse
from collections import Counter
import json
from pathlib import Path
import posixpath
import sys
import xml.etree.ElementTree as ET

from run_misra import FAILURE_IDS, ROOT, VERSION

PRODUCTION = {"CanDisplay/src/candisplay_decode.c", "CanDisplay/include/candisplay/candisplay_decode.h"}
TEST_CALLER = "CanDisplay/tests/candisplay_decode_test.c"


def normalize(path):
    path = path.replace("\\", "/")
    if path.startswith("/") or (len(path) >= 2 and path[1] == ":"):
        return None
    path = posixpath.normpath(path)
    if path == "." or path == ".." or path.startswith("../"):
        return None
    return path


def location_tuple(location):
    path = location.get("file")
    line = location.get("line")
    column = location.get("column")
    if not isinstance(path, str) or not path or not isinstance(line, str) or not isinstance(column, str):
        return None
    path = normalize(path)
    if path is None or not line.isdecimal() or not column.isdecimal() or int(line) < 1 or int(column) < 0:
        return None
    return (path, line, column)


def identity(identifier, severity, message, locations):
    return (identifier, severity, message, tuple(sorted(locations)))


def read_baseline(path):
    data = json.loads(path.read_text(encoding="utf-8"))
    if (not isinstance(data, dict) or type(data.get("schema_version")) is not int or
            data["schema_version"] != 1 or data.get("cppcheck_version") != VERSION or
            not isinstance(data.get("allowed_findings"), list)):
        raise ValueError("invalid baseline or Cppcheck version")
    approved = {}
    fields = {"id", "severity", "msg", "locations", "count", "approval", "justification"}
    for entry in data["allowed_findings"]:
        if (not isinstance(entry, dict) or set(entry) != fields or
                any(not isinstance(entry[k], str) or not entry[k].strip()
                    for k in ("id", "severity", "msg", "approval", "justification")) or
                type(entry["count"]) is not int or entry["count"] < 1 or
                not isinstance(entry["locations"], list) or not entry["locations"]):
            raise ValueError("invalid approved finding entry")
        locations = []
        for loc in entry["locations"]:
            if not isinstance(loc, dict) or set(loc) != {"file", "line", "column"}:
                raise ValueError("invalid approved finding location")
            normalized = location_tuple(loc)
            if normalized is None or normalized[0] != loc["file"]:
                raise ValueError("approved locations must be normalized repository-relative paths")
            locations.append(normalized)
        paths = {loc[0] for loc in locations}
        if not paths.intersection(PRODUCTION) or not paths.issubset(PRODUCTION | {TEST_CALLER}):
            raise ValueError("approved findings must have production and only known locations")
        if entry["id"] in FAILURE_IDS:
            raise ValueError("analysis failures cannot be approved as findings")
        key = identity(entry["id"], entry["severity"], entry["msg"], locations)
        if key in approved:
            raise ValueError("duplicate approved finding identity")
        approved[key] = entry["count"]
    return approved


def check(report, baseline, require_empty=False):
    approved = read_baseline(baseline)
    if require_empty and approved:
        raise ValueError("bootstrap requires an empty baseline")
    root = ET.parse(report).getroot()
    if (root.tag != "results" or root.get("version") != "2" or
            [item.tag for item in root] != ["cppcheck", "errors"] or
            root[0].get("version") != VERSION or len(root[0]) != 0):
        raise ValueError("invalid report or Cppcheck version mismatch")
    errors = root[1]
    if any(item.tag != "error" for item in errors):
        raise ValueError("unexpected report element")
    counts = {"production": 0, "unclassified": 0, "approved": 0, "test": 0, "info": 0}
    seen = Counter()
    for item in errors:
        identifier = item.get("id")
        severity = item.get("severity")
        message = item.get("msg")
        if not identifier or not severity or message is None or any(loc.tag != "location" or len(loc) for loc in item):
            raise ValueError("malformed diagnostic")
        if identifier in FAILURE_IDS:
            raise ValueError(f"analysis incomplete: {identifier}: {message}")
        if severity == "information" and not identifier.startswith("misra-c2012-"):
            counts["info"] += 1
            continue
        locations = [location_tuple(loc.attrib) for loc in item]
        if locations and all(loc is not None and loc[0] == TEST_CALLER for loc in locations):
            counts["test"] += 1
            continue
        known = locations and all(loc is not None and loc[0] in PRODUCTION | {TEST_CALLER}
                                  for loc in locations)
        production = known and any(loc[0] in PRODUCTION for loc in locations)
        if production:
            key = identity(identifier, severity, message, locations)
            seen[key] += 1
            if seen[key] <= approved.get(key, 0):
                counts["approved"] += 1
                continue
            counts["production"] += 1
        else:
            counts["unclassified"] += 1
        details = ", ".join(f"{loc.get('file', '<missing>')}:{loc.get('line', '?')}:{loc.get('column', '?')}"
                            for loc in item) or "<no location>"
        print(f"Unapproved finding {identifier} ({severity}) at {details}: {message}")
    print(f"Baseline: {counts['production']} new production, {counts['unclassified']} unclassified, "
          f"{counts['approved']} approved, {counts['test']} test-only, {counts['info']} information")
    return counts["production"] == 0 and counts["unclassified"] == 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--report", type=Path, default=ROOT / "build" / "misra-report.xml")
    parser.add_argument("--baseline", type=Path, default=ROOT / "docs" / "misra" / "baseline.json")
    parser.add_argument("--require-empty-baseline", action="store_true",
                        help="reject any approved entries when bootstrapping a baseline")
    args = parser.parse_args()
    try:
        return 0 if check(args.report, args.baseline, args.require_empty_baseline) else 1
    except (OSError, ValueError, ET.ParseError) as error:
        print(f"MISRA baseline check failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
