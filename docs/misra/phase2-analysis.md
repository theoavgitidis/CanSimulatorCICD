# Phase 2 C decoder analysis record

## Scope and status

This review covers `CanDisplay/src/candisplay_decode.c` and its public header `CanDisplay/include/candisplay/candisplay_decode.h` at base commit `11efb39`. The selected baseline is C99 and MISRA C:2012 with Amendments 1 and 2. The C test and C++ compatibility adapter are outside the production MISRA scope; they are caller and functional evidence. No production changes were made as a result of these checks.

This is a partial analysis and manual spot-check, not a MISRA compliance claim or an approved deviation. Human review and approval remain pending. A credible compliance claim requires a defined process, guideline applicability, enforcement and deviation records; see [MISRA Compliance](https://misra.org.uk/compliance/).

## Tools and reproducibility

Observed tools: Cppcheck 2.23.0, its installed `addons/2.23.0/misra.py` (SHA-256 `d574623df4f8adc7afcae4852a442fe5f96bb8f3faf9ce50826fa3d55e3ef75a`), Python 3.12.10, and Clang 23.1.4 (`7a941dfb2877a0b8cf30323fefa85ad019e0b0f5`, Windows x86-64 MSVC target). Cppcheck's `unix32` platform is an ILP32 approximation, not the ESP32-S3 target compiler or ABI. No rule text file or suppressions were used. `--enable=all`, inconclusive findings and exhaustive checking were enabled. The source and included project header were analyzed; standard system headers were not available to Cppcheck in this configuration.

From the repository root, with `cppcheck`, `python3`, and `clang` on PATH and `MISRA_ADDON` set to the matching installed `misra.py`, use two **fresh, separate** build directories and run:

```sh
mkdir -p analysis-isolated analysis-caller
cppcheck --std=c99 --language=c --platform=unix32 --enable=all --inconclusive \
  --check-level=exhaustive --addon-python=python3 --addon="$MISRA_ADDON" \
  --cppcheck-build-dir=analysis-isolated -I CanDisplay/include \
  CanDisplay/src/candisplay_decode.c
cppcheck --std=c99 --language=c --platform=unix32 --enable=all --inconclusive \
  --check-level=exhaustive --addon-python=python3 --addon="$MISRA_ADDON" \
  --cppcheck-build-dir=analysis-caller -I CanDisplay/include \
  CanDisplay/src/candisplay_decode.c CanDisplay/tests/candisplay_decode_test.c
clang -std=c99 -pedantic-errors -Wall -Wextra -Wconversion -Wsign-conversion -Werror \
  -fsyntax-only -I CanDisplay/include CanDisplay/src/candisplay_decode.c \
  CanDisplay/tests/candisplay_decode_test.c
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
ctest --test-dir build -R '^candisplay_(c_)?decoder_tests$' --output-on-failure
```

On a multi-configuration generator, select Debug with `cmake --build build --config Debug` and `ctest --test-dir build -C Debug`. Cppcheck's default exit status alone is not evidence that no findings were reported: inspect its output and ensure the addon executed. Preserve the logs for formal project evidence.

## Results and disposition

- Isolated production analysis reported `missingIncludeSystem` information for `stdbool.h`, `stdint.h`, and `stddef.h`; `unusedFunction`; and `misra-c2012-8.7` at the exported decoder function. The first three describe unavailable analysis headers, not proven defects; they limit the analysis. The latter two arise in the isolated translation unit: the function is declared in the public header and called from both `CanDisplay/tests/candisplay_decode_test.c` and `CanDisplay/src/can_decoder.cpp`. The C caller in the combined run removes both findings. Rule 8.7 aims to limit unnecessary external linkage when a definition is referenced within only one translation unit; the public decoder is intentionally referenced by other translation units. See the [MathWorks explanation of Rule 8.7](https://www.mathworks.com/help/bugfinder/ref/misrac2012rule8.7.html). On this evidence the isolated reports are context-limited, not a proposed deviation; complete product integration still needs review.
- Production plus C caller: no production-source or header MISRA or generic code findings. The same three missing-system-header notices remain, plus a `stdio.h` missing-system-header notice for the test. At base `11efb39`, the test file reports `misra-c2012-9.3` (1 at line 24), `12.1` (7 at lines 28, 49, 58, 63, 65, 73 and 84), `15.5` (23 at CHECK calls), `20.10` (1 at line 4), and `21.6` (23 at CHECK calls). Counts and line locations can change as the test evolves; the test harness is outside the stated production scope. They are retained in the output, not suppressed or treated as production findings.
- Both Cppcheck runs reported `Active checkers: 121/189`. This is generic Cppcheck checker activity, **not** a MISRA rule-coverage fraction. The addon output used IDs without rule descriptions. MISRA provides an optional [AMD1+AMD2 headline file for Cppcheck](https://gitlab.com/MISRA/MISRA-C/MISRA-C-2012/tools/-/blob/main/misra_c_2012__headlines_for_cppcheck%20-%20AMD1%2BAMD2.txt), licensed CC BY-NC-ND 4.0; consult its license for usage. Those headlines do not replace the full guidelines.
- Strict Clang syntax/warning check above passed for production and test. MSVC Debug `candisplay_c_decoder_tests` and `candisplay_decoder_tests` passed (2/2). These are host checks, not target or hardware validation.

## Tool limitations and manual checkpoints

The installed addon's `getAddonRules()` identifies rule-specific implementations, and `getCppcheckRules()` lists IDs associated with generic Cppcheck diagnostics. For example, its table includes identifiers `1.1` and `3.2` that neither list identifies as handled; its list also includes `1.4` outside that table. These lists and the reported checker count do not establish completeness, applicability, or coverage of each rule, amendment, or directive. Inspect the matching addon source and tool documentation when changing versions. The [Cppcheck manual](https://cppcheck.sourceforge.io/manual.html) describes static analysis as a complement to testing and review and acknowledges missed defects.

The following are focused manual observations, not a guideline-by-guideline audit:

- Null arguments are rejected before dereference. The caller must still supply valid, appropriately typed objects; arbitrary invalid pointers cannot be validated by this API.
- Frame ID and DLC are checked before message selection; each minimum DLC is checked before any payload access. Signal-range checks precede updates for each case, and errors leave state unchanged.
- Little-endian reconstruction uses explicit casts and a bounded 8-bit shift; gear subtraction follows a range check and yields -1 through 8. Exact-width integer types, boolean comparisons and enum statuses make the intended representation explicit, subject to the target implementation.
- Switches include default paths; the function has a single return. The core contains no dynamic allocation, recursion, or hidden mutable state.
- Standard versus extended/RTR frame metadata is not represented by this frame type and must be addressed by the future receiver adapter. The decoder cannot validate metadata it does not receive.

Open work before any compliance decision: review the applicable licensed guidelines and AMD1/2 coverage and record the guideline enforcement plan, manual findings and any justified deviations; rerun analysis with actual target compiler definitions, headers, ABI and relevant build configurations; verify integer widths, promotions, representation and integration assumptions on the ESP32-S3 toolchain; assess the complete product/caller set; and complete independent review and human approval. Functional boundary and contract tests supplement these activities but cannot establish full rule compliance. No deviation has been proposed or approved by this record.
