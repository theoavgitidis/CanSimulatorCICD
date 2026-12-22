# Repeatable host MISRA analysis

`tools/run_misra.py` runs the production C decoder and the C test caller together with Cppcheck 2.23.0 and its official matching MISRA addon. It checks the SHA-256 of `misra.py`, `misra_9.py`, `cppcheckdata.py`, `cppcheck.py`, and `runaddon.py` from [Cppcheck commit a49ebecab666e1a8db3341277cb72edaff372d60](https://github.com/cppcheck-opensource/cppcheck/commit/a49ebecab666e1a8db3341277cb72edaff372d60). Obtain these unmodified, with LF line endings: byte-level hashes are checked, so Git's CRLF conversion must be disabled. The addon and all four companions must be in the same directory. Python 3 and Cppcheck are required; there are no Python package dependencies.

The command locates its source inputs relative to the script, so it can be invoked from any working directory using an absolute script path. `--cppcheck` defaults to `cppcheck` on PATH; `--addon` is required. `--report` defaults to `<repository>/build/misra-report.xml`; a relative custom report path is relative to the caller's working directory. A failed run leaves an existing report unchanged and states that it was not updated. Always check the command exit status; CI should use a fresh report path so older evidence cannot be mistaken for a successful run.

Windows PowerShell example with locally installed tools:

```powershell
python C:\path\to\CanSimulatorCICD\tools\run_misra.py `
  --cppcheck 'C:\Program Files\Cppcheck\cppcheck.exe' `
  --addon 'C:\Users\YOUR_USER\AppData\Local\Cppcheck\addons\2.23.0\misra.py' `
  --report C:\path\to\output\misra-report.xml
```

Linux source setup (outside this repository; requires Git, CMake 3.22 or later, a C++ compiler, and Python 3):

```sh
git -c core.autocrlf=false clone --depth 1 --branch 2.23.0 https://github.com/cppcheck-opensource/cppcheck.git cppcheck-src
test "$(git -C cppcheck-src rev-parse HEAD)" = a49ebecab666e1a8db3341277cb72edaff372d60
cmake -S cppcheck-src -B cppcheck-build -DCMAKE_BUILD_TYPE=Release -DBUILD_GUI=OFF -DBUILD_TESTING=OFF -DCMAKE_INSTALL_PREFIX="$PWD/cppcheck-install"
cmake --build cppcheck-build --parallel
cmake --install cppcheck-build
python3 /absolute/path/to/CanSimulatorCICD/tools/run_misra.py \
  --cppcheck "$PWD/cppcheck-install/bin/cppcheck" \
  --addon "$PWD/cppcheck-src/addons/misra.py" \
  --report "$PWD/misra-report.xml"
```

The wrapper uses C99, `unix32` as an ILP32 approximation, `--enable=all`, inconclusive and exhaustive checks, an isolated temporary Cppcheck build directory, and XML v2 with no suppressions. It preserves diagnostics from the production source/header, test caller, and tool context. The XML is published only after the analyzer exits and the document is validated; an internal analyzer/addon error, invalid XML, missing/mismatched tools, or an invocation failure returns nonzero without updating the report. A successful command means the analysis ran, **not** that there are no findings or that the code is MISRA compliant. Findings do not fail this command; the separate baseline gate described below evaluates the resulting report. Examine locations to distinguish production findings from test-only evidence and information. `missingIncludeSystem` information remains visible and the target compiler, headers and ABI are not modeled by this host run. See [Phase 2 analysis](phase2-analysis.md) for scope and outstanding review.

Wrapper tests: `python -B -m unittest discover -s tools -v` from the repository root. The parallel `MISRA C analysis` GitHub Actions job tests the wrapper, builds the pinned tool, and runs this command. The job reports tool or invocation failures and runs the production baseline gate before artifact upload. The workflow uploads `misra-analysis` (full XML report and wrapper-test log) and `test-results` (CTest and formatting JUnit XML plus SocketCAN `candump.log`) artifacts. Download them from the workflow run in the Actions UI or with `gh run download RUN_ID -n misra-analysis` and `gh run download RUN_ID -n test-results`. Uploads run after failures unless the run is cancelled, so early failures may leave partial or missing files; inspect the job status and logs as well.

## Reviewed production baseline

Run `python tools/check_misra_baseline.py --report build/misra-report.xml` after a successful analysis (both paths default to the repository report and `docs/misra/baseline.json`). The initial baseline is empty, based on the pinned-tool [main CI run 51030423235](https://github.com/theoavgitidis/CanSimulatorCICD/actions/runs/51030423235); the evidence commit and report SHA-256 are in the baseline. This gate does not change the report or suppress diagnostics.

Every MISRA diagnostic and every non-information diagnostic is gated unless all its locations identify the actual C test caller. Non-MISRA information is counted separately; analyzer/incomplete-analysis errors always fail. Production, mixed, unknown or missing locations require review. Paths are normalized as repository-relative paths; absolute or out-of-tree locations are not trusted as test-only. The XML tool version must match the pinned version. The initial `allowed_findings` list is empty. Any baseline edit requires human approval and may record only an individually justified deviation: an entry must contain exact `id`, `severity`, and `msg` strings, a nonempty `locations` list of normalized repository-relative `file`, `line`, and `column` strings, a positive maximum occurrence `count`, and nonempty `approval` reference and `justification` strings. All location tuples are matched without regard to order, but an added or moved location, changed message, or additional occurrence fails. Entries must include a production location and may contain only production or C test-caller locations; unclassified findings and analyzer failures cannot be approved by this mechanism. Duplicate identities and incomplete entries are rejected. For pull requests, CI checks both the candidate baseline and the reviewed baseline from the actual base commit; a proposed allowance must be reviewed and merged before a separate code pull request can rely on it. If the base commit has no baseline, bootstrap requires an empty candidate baseline. An unreadable base commit fails the job. Push and manual runs check the candidate baseline. There is no automatic baselining or approval mechanism; do not silently add an ID or suppress a class of findings. The gate is partial host evidence, not a compliance determination. A failed gate still leaves the complete report available to the workflow artifact upload.
