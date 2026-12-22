#!/usr/bin/env python3
"""Run pinned Cppcheck MISRA analysis and save its complete XML diagnostics."""

import argparse
import collections
import hashlib
import os
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent.parent
VERSION = "2.23.0"
ADDON_HASHES = {
    "misra.py": "d574623df4f8adc7afcae4852a442fe5f96bb8f3faf9ce50826fa3d55e3ef75a",
    "misra_9.py": "2116c59e403c49c662590d4d83a9d220256c0e396fa13c20a475e43d87970c70",
    "cppcheckdata.py": "9973047738aaf4f8b820da7d54a9a36bf3118c6bf1d962c67d493b15d61bcdf9",
    "cppcheck.py": "24b4e019e7cda330e3e05b7fc81b4bd6a252e1e3e6e4f2867adb83789822d6cd",
    "runaddon.py": "5edcee821cc8049b4e9a4f077be06a59832e8d463ae9d089af7ef7b9e3de0533",
}
# These diagnostics mean that the run or its input could not be analyzed reliably.
FAILURE_IDS = {"internalError", "syntaxError", "preprocessorErrorDirective", "cppcheckError",
               "missingInclude", "toomanyconfigs", "noValidConfiguration", "unknownMacro"}


def run(args):
    report = Path(args.report).resolve()
    addon = Path(args.addon).resolve()
    if addon.name != "misra.py":
        raise ValueError("--addon must point to the pinned misra.py")
    for name, expected in ADDON_HASHES.items():
        path = addon.parent / name
        actual = hashlib.sha256(path.read_bytes()).hexdigest()
        if actual != expected:
            raise ValueError(f"SHA-256 mismatch for {path}: {actual}")

    executable = shutil.which(args.cppcheck)
    if executable is None:
        raise FileNotFoundError(f"Cppcheck executable not found: {args.cppcheck}")
    executable = str(Path(executable).resolve())
    version = subprocess.run([executable, "--version"], capture_output=True, text=True,
                             check=True)
    if version.stdout.strip() != f"Cppcheck {VERSION}":
        raise ValueError(f"expected Cppcheck {VERSION}; got {version.stdout.strip()!r}")

    with tempfile.TemporaryDirectory(prefix="candisplay-misra-") as temp:
        build = Path(temp) / "build"
        build.mkdir()
        xml_path = Path(temp) / "report.xml"
        command = [
            executable, "--std=c99", "--language=c", "--platform=unix32", "--enable=all",
            "--inconclusive", "--check-level=exhaustive", "--xml", "--xml-version=2",
            "--error-exitcode=42", f"--output-file={xml_path}", f"--addon={addon}",
            f"--addon-python={sys.executable}", f"--cppcheck-build-dir={build}",
            "-I", "CanDisplay/include", "CanDisplay/src/candisplay_decode.c",
            "CanDisplay/tests/candisplay_decode_test.c",
        ]
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
        if result.returncode not in (0, 42):
            raise RuntimeError(f"Cppcheck exited {result.returncode}:\n{result.stderr}\n{result.stdout}")
        data = xml_path.read_bytes()
        root = ET.fromstring(data)
        tool = root.find("cppcheck")
        errors = root.find("errors")
        if (root.tag != "results" or root.get("version") != "2" or tool is None or
                tool.get("version") != VERSION or errors is None):
            raise ValueError("invalid or unexpected Cppcheck XML report")
        diagnostics = errors.findall("error")
        if result.returncode == 42 and not diagnostics:
            raise ValueError("Cppcheck reported findings but XML contains no diagnostics")
        failures = [item for item in diagnostics if item.get("id") in FAILURE_IDS]
        if failures:
            raise RuntimeError("analysis did not complete: " + "; ".join(
                f"{item.get('id')}: {item.get('msg')}" for item in failures))
        report.parent.mkdir(parents=True, exist_ok=True)
        temporary_report = None
        try:
            with tempfile.NamedTemporaryFile(dir=report.parent, prefix=".misra-", delete=False) as out:
                temporary_report = Path(out.name)
                out.write(data)
            os.replace(temporary_report, report)
        finally:
            if temporary_report is not None:
                temporary_report.unlink(missing_ok=True)

    counts = collections.Counter(item.get("id", "unknown") for item in diagnostics)
    print(f"Cppcheck {VERSION}: {len(diagnostics)} diagnostics; report: {report}")
    for identifier, count in sorted(counts.items()):
        print(f"  {identifier}: {count}")
    print("Findings are recorded, not gated; review production and test locations separately.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cppcheck", default="cppcheck", help="Cppcheck executable (default: PATH)")
    parser.add_argument("--addon", required=True, help="path to pinned misra.py and companion files")
    parser.add_argument("--report", default=str(ROOT / "build" / "misra-report.xml"),
                        help="XML output path (default: <repository>/build/misra-report.xml)")
    args = parser.parse_args()
    try:
        run(args)
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError, ET.ParseError) as error:
        print(f"MISRA analysis failed: {error}; report was not updated", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
