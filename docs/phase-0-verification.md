# Phase 0 verification record

Date: 2026-12-26. Local branch `docs/phase-0-engineering-baseline` on
`a3639f3e2cc9a16fb2d53954e530909d8d1efd97` (current main at checkout).
Working-tree changes prepared; no commit, push, tag, release, or installation
performed. The following are results from the local phase-0 changes,
not the 0.2.0 feature release.

## Changes and checks

- [Publication checklist](vst3-0.1.0-publication-checklist.md) (#53).
- [Engineering gates](vst3-0.2.0-quality-gates.md) (#52).
- [JUCE security assessment](juce-security-assessment-0.2.0.md) (#5).
- Named DSP, musical timing, validation, file-read and CLI conventions
  (#44). The new [MusicalTiming.h](../src/timing/MusicalTiming.h) is shared
  by the scheduler, runtime snapshot and validator. No schema, preset
  fixtures, identity or timing algorithm was intentionally changed.
  Added independent boundary validation for tempo and meter.

| Local check | Result |
| --- | --- |
| CMake configure, Windows x64 Debug and Release | PASS |
| CMake build, both presets, final changes | PASS |
| CTest, both presets | PASS, 8/8 each |
| All seven native factory presets, generation and round-trip | PASS in Debug and Release |
| Toolchain check | PASS, JUCE 9.0.2 |
| Steinberg VST3 Validator on final Release bundle | PASS, 47/47; mono, no event buses; component ID ABCDEF019182FAEB4A66686554666C6F |
| Format verifier and new header dry-run | PASS |
| Markdown lint | PASS |
| Git whitespace / tracked and untracked path review | PASS |
| Targeted clang-tidy: magic-number and include-cleaner on final ClickEngine and BeatScheduler | PASS, no targeted warnings |
| Full clang-tidy | Not claimed; advisory style and bounds warnings from initial focused broad run remain outside the constant refactor |
| macOS / branch CI, CodeQL, coverage | Pending PR; current main CI had passed separately |
| Cubase/Element manual and performance qualification | Not run; Phase 1/6 |
| JUCE 9.0.7 candidate build | Not run; separate dependency approval required |

Commands (from Developer PowerShell for VS 18):

```powershell
.\scripts\verify-format.ps1
clang-format --dry-run --Werror src/timing/MusicalTiming.h
npm run lint:markdown
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-debug
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
ctest --preset windows-x64-release
. .\scripts\invoke-vstvalidator.ps1
Invoke-VstValidator '.\build\windows-x64-release\TempoFlowPlugin_artefacts\Release\VST3\TempoFlow.vst3'
clang-tidy src/timing/BeatScheduler.cpp src/audio/ClickEngine.cpp '--checks=-*,cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers,misc-include-cleaner' -- -std=c++17 -Isrc
git diff --check
```

The accepted installer SHA-256 remained
`DC69E2956B3C2AF208835A51A643C5DA234B22082D6A5381D274B93113A66127`;
the previously installed per-user VST3 binary SHA-256 remained
`090AE293E5EACA71F8D0D4363D378B87AD2E3FD8FEE00B19A9CC5DFB8248A8CB`.
No deployed files were changed.

## Confirmed scheduler findings for Phase 1

- [Issue #45](https://github.com/jfheinrich-eu/tempoflow/issues/45):
  independent MSVC Release probe, 65 BPM, 48 kHz, first/next block starts
  44116/44308, sizes 192 each. Beat 2 rounds to sample 44308 (offset 0 of
  second block); both valid schedules contain zero events, no overflow and
  no discontinuity between blocks. The exact executable reproduction in
  the issue was run and returned 1 as expected before correction. This is
  a proven scheduler condition, not yet proof of the original live Cubase
  trigger. Keep the issue open until implemented and verified.
- [Issue #67](https://github.com/jfheinrich-eu/tempoflow/issues/67):
  MSVC x64 long double is 8 bytes; the converted INT64_MAX equals 2^63.
  Current checked conversion accepts that out-of-range upper boundary.
  Do not execute undefined conversion to establish the defect. Track fix
  and independent regression in Phase 1.

## Remaining decisions

Local work awaits review/atomic signed-off commits and PR checks; do not
close #44/#52/#53 based only on the working tree. #5 remains open until the
approved dependency and reachability checks are completed. Do not publish
the 0.1.0 package or update the installed plug-in without separate approval.

## Issue #44 follow-up audit (2026-12-26)

PR [#68](https://github.com/jfheinrich-eu/tempoflow/pull/68) merged as
`cfe4d959c2dbdaa6dad750afe07c5b268bd75a88`. That clean revision is
this follow-up's baseline. The follow-up is on
`refactor/issue-44-constant-audit`; no commit or publication has been
created yet. The earlier phase record above describes the pre-merge state.

### Scope and retained behavior

- Reviewed all 23 tracked project-owned C/C++ files (15 translation units,
  eight headers), not fetched JUCE/VST3 SDK or generated code.
- Named [the state exchange's invalid slot](../src/plugin/PluginPresetState.h)
  without changing its atomics, memory orders, capacity or allocation behavior.
- [PresetValidator.h](../src/preset/PresetValidator.h) and
  [PresetFileIO.h](../src/preset/PresetFileIO.h) now express KiB/MiB and
  size limits in correctly typed arithmetic. File, JSON, tempo, meter,
  subdivision and host-state diagnostics use the authoritative limits;
  the existing diagnostic wording and values are retained. The parsing and
  filesystem policies are unchanged.
- [PresetValidator.cpp](../src/preset/PresetValidator.cpp) names Gregorian
  leap-year intervals and decimal radix. Regression tests exercise the
  century exception (1900 rejected, 2000 accepted) and check exact existing
  diagnostics for relevant invalid inputs.
- Shared test setup values, thresholds and related block positions are named.
  Independent test expectations remain independent of production constants.
  No timing algorithm, VST3 identity, schema, reference preset or dependency
  pin was changed. Issues #45 and #67 are not fixed here.

### Static-analysis evidence

Clang-Tidy 22.1.3, Windows x64, C++17, with the repository's complete,
unchanged `.clang-tidy` configuration. For every tracked `.cpp` file the
include directories and preprocessor definitions were taken from its
CMake-generated `build/windows-x64-debug/TempoFlow*.vcxproj` target's
`Debug|x64` `ClCompile` settings (MSBuild inherited placeholders omitted).
The first-party header filter covers the four project source directories.
This is not a native macOS analysis.

From Developer PowerShell for VS 18, the invocation pattern was:

```powershell
clang-tidy <translation-unit> '--header-filter=.*[/\\]src[/\\](audio|plugin|preset|timing)[/\\].*' -- --target=x86_64-pc-windows-msvc -std=c++17 -fms-compatibility -fms-extensions <target-includes-and-defines>
```

The local audit runner and raw per-translation-unit logs are under ignored
`build/issue44-audit/`. Every translation unit completed with exit 0 and no
compiler errors on the baseline and candidate. After the last small
style refinements, the four changed translation units were rechecked with
identical settings; the unchanged results were retained.

| Diagnostic measure | Baseline | Follow-up |
| --- | ---: | ---: |
| All emitted first-party warning occurrences (including repeated headers) | 1098 | 1035 |
| Unique source path, line, column, message, and check | 830 | 779 |
| Magic-number warning occurrences | 100 | 59 |
| Production and CLI magic-number warnings | 3 | 0 |
| Test magic-number warnings | 97 | 59 |

Comparing unique warning multiplicities by normalized path, message and
check (ignoring line shifts), the final candidate has no increased warning
signature counts. This comparison is not proof of complete correctness.
The invalid-slot sentinel was found by semantic review because the analyzer
accepts common literals such as `-1` by default. No blanket suppression,
warning-policy change, third-party edit or automatic mass refactor was used.

### Remaining test literals and acceptance disposition

The 59 magic-number diagnostics are intentionally confined to these test
fixtures under the explicit test-data exception in #44. Each category was
reviewed; changing them to production constants would weaken independent
expectations, and naming every individual meter or beat position would
make the fixture less readable.

| Test file | Count | Disposition |
| --- | ---: | --- |
| [host_timing_tests.cpp](../tests/host_timing_tests.cpp) | 8 | Independent expected event count and exact sample offsets for multiple meters, seeks and tempo changes. |
| [plugin_processor_tests.cpp](../tests/plugin_processor_tests.cpp) | 49 | Concrete MIDI/audio input, position, meter and beat fixtures; independent expected level and tolerance; intentionally invalid state and distinct state-exchange volumes. |
| [preset_runtime_model_tests.cpp](../tests/preset_runtime_model_tests.cpp) | 2 | Independent expected decoded BPM and volume from the JSON fixture. |
| [click_engine_tests.cpp](../tests/click_engine_tests.cpp), [preset_validator_tests.cpp](../tests/preset_validator_tests.cpp) | 0 | Shared fixture values and relevant test limits named; JSON and diagnostic text remain explicit test data. |

The semantic review also retained self-explanatory zero/one values,
normalised audio formulas, the POSIX invalid descriptor convention, and
literal JSON/schema and regular-expression data. These are not shared
unnamed configurable limits.

The remaining general Clang-Tidy messages include pre-existing style,
include, bounds, and other advisory checks. The repository does not treat
warnings as errors; a successful process exit does not establish a
warning-free baseline. Review and track these diagnostics separately
rather than suppress or claim them resolved. Maintainer acceptance of the
exception and separate tracking is required before marking the original
static-analysis criterion complete.

### Final verification and remaining gates

| Check | Result |
| --- | --- |
| Windows x64 Debug/Release configure and final rebuild | PASS |
| Windows x64 CTest Debug/Release | PASS, 8/8 each |
| Factory VST3 presets | PASS, all seven generated and round-tripped in each configuration |
| Toolchain | PASS, JUCE 9.0.2 |
| Final Release Steinberg VST3 Validator | PASS, 47/47; same component ID, mono, no event buses |
| Repository format, Markdown lint and Git whitespace | PASS |
| macOS Release, branch CI, CodeQL, coverage | Pending follow-up PR; baseline CI passed on merge commit |
| macOS Debug | Not run; existing CI uses Release only |
| Full host/manual qualification | Not run; out of scope for this behavior-preserving maintenance change |

Commands executed on the Windows checkout:

```powershell
.\scripts\verify-format.ps1
npm run lint:markdown
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-debug
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
ctest --preset windows-x64-release
. .\scripts\invoke-vstvalidator.ps1
Invoke-VstValidator '.\build\windows-x64-release\TempoFlowPlugin_artefacts\Release\VST3\TempoFlow.vst3'
git diff --check
```

To collect the missing macOS Debug evidence on a suitable Mac, use the
existing presets at the exact candidate revision:

```sh
cmake --preset macos-universal-debug
cmake --build --preset macos-universal-debug
ctest --preset macos-universal-debug
```

The accepted 0.1.0 installer hash remains
`DC69E2956B3C2AF208835A51A643C5DA234B22082D6A5381D274B93113A66127`.
No installer or live rig deployment was performed. Keep #44 open until
review, the follow-up PR checks and the remaining acceptance decisions
are recorded; do not mark the broad static-analysis or macOS Debug gate
as passed without evidence.

## Merge and release preparation update (2026-12-27)

The constant audit follow-up was merged in [PR #69](https://github.com/jfheinrich-eu/tempoflow/pull/69) as `d7adf34f82a8b0ba27aac1e9fc394d364a600624`. PR [CI #87](https://github.com/jfheinrich-eu/tempoflow/actions/runs/52134828089) passed Windows (8/8), native ARM64 macOS Universal Release (7/7 and both Mach-O slices), macOS acceptance, Commit Policy, CodeQL and Coverage. The post-merge [CI #88](https://github.com/jfheinrich-eu/tempoflow/actions/runs/52142585241), CodeQL and Coverage also passed. Retry and Intel fallback were skipped on both runs because the primary runner succeeded. The recovery path remains policy-tested, not live-proven under a new allocation failure.

The maintainer selected on-demand GitHub CI for the outstanding macOS Debug check and approved preparing the Phase 0 closure and Windows MVP pre-release strategy. The Debug workflow and run, #44 acceptance, remaining diagnostic triage, #5 dependency decision and exact final release-artifact qualification remain open. No tag or public package has been created. See the [publication checklist](vst3-0.1.0-publication-checklist.md).

## On-demand macOS Debug verification (2026-12-28)

PR [#72](https://github.com/jfheinrich-eu/tempoflow/pull/72) supplied the
first live evidence of successful ARM64 recovery in
[CI run 52168102043](https://github.com/jfheinrich-eu/tempoflow/actions/runs/52168102043).
The primary allocation was cancelled before a runner or steps were
assigned, with the expected capacity annotations. The retry completed
the native ARM64 Universal Release build, tests and toolchain checks;
the aggregate result was `arm64-retry`. Intel fallback was not needed.
The overall workflow remained unsuccessful because of the primary
cancellation; the acceptance check and bot approval succeeded.

The manual Debug dispatch reuses this policy and the existing Debug
presets. See [on-demand macOS Debug verification](pull-request-policy.md#on-demand-macos-debug-verification).
Ordinary Release CI and its required check retain their behavior.
The Debug gate has a distinct name to avoid conflating the two
configurations. Native ARM64 Debug evidence is still pending a successful
dispatch and review of its logs; this implementation alone does not close #44.

## Constant audit acceptance (2026-12-28)

PR [#76](https://github.com/jfheinrich-eu/tempoflow/pull/76) merged as
`18408c58b189124884f1d37f466d4afee73ea8e8`. The ordinary
[main Release CI](https://github.com/jfheinrich-eu/tempoflow/actions/runs/52220711400)
passed. The manual dispatch on the same revision,
[CI #94](https://github.com/jfheinrich-eu/tempoflow/actions/runs/52224538185),
used `macos_configuration=Debug`.

| Check | Result |
| --- | --- |
| Primary ARM64 runner allocation | Cancelled before execution; classifier confirmed capacity failure |
| Native ARM64 retry / Universal Debug configure and build | PASS |
| Debug CTest | PASS, 7/7 |
| Toolchain check | PASS |
| Mach-O architecture verification | PASS, arm64 and x86_64 |
| Windows Release CTest and toolchain | PASS, 8/8 |
| macos-universal-debug-acceptance | PASS, `Debug / arm64-retry` |
| Overall workflow | Failure due to primary runner cancellation; Intel fallback skipped |

[Issue #44](https://github.com/jfheinrich-eu/tempoflow/issues/44)
is closed as completed after maintainer review. The 59 remaining
independent test-fixture numerics are accepted under the documented
exception; no production or CLI magic-number warnings remained at the
audited candidate. Formatting and targeted constant-audit checks passed.
The broader analysis is not warning-free (1,035 occurrences, 779 unique
records in the #69 audit). The accepted scope exception and the remaining
diagnostic triage are tracked in
[issue #79](https://github.com/jfheinrich-eu/tempoflow/issues/79), with
risk-relevant results subject to the mandatory
[pre-release security sign-off #77](https://github.com/jfheinrich-eu/tempoflow/issues/77).
This evidence closes the constant audit only; it is not host or public
release qualification. No tag, release, installer deployment or change
to the installed plug-in was performed.

## Issue #67 scheduler integer boundary correction (2026-12-28)

Local candidate on main base `cf7d61ecbdd759eda53a372c3e9bb82e152cd260`.
The change addresses [#67](https://github.com/jfheinrich-eu/tempoflow/issues/67)
separately from #45. It does not claim to resolve the intermittent missing
click or qualify a new public binary.

### Design

- [BeatOrdinal.h](../src/timing/BeatOrdinal.h) declares the internal
  checked conversion implemented in [BeatScheduler.cpp](../src/timing/BeatScheduler.cpp).
  After the existing near-integer/ceiling adjustment, accept only the
  exactly representable interval [-2^63, 2^63). The upper bound must be
  exclusive even on MSVC, where long double has binary64 precision.
  A rejected conversion leaves the output unchanged.
- The scheduler rejects a PPQ grid when the gap to the next representable
  floating-point position at the block end exceeds the subdivision
  length. A fitting ordinal alone is insufficient if adjacent grid
  positions collapse. Invalid timing returns no beats and resets
  continuity; the existing processor path clears the click tail.
- No change to normal rounding, sample offset calculation, transport
  authority, audio-thread ownership or synchronization, preset schema,
  plug-in identity or dependency pins. No allocation, locks, I/O or
  logging are added to the callback. Fixed-capacity overflow handling
  remains unchanged.

### Regression evidence

The tests use independent integer limits and adjacent double values,
including the exact lower bound, last representable value below the
upper bound, both rejected outer neighbors, the exact upper bound, NaN,
infinities and representative rounding-tolerance cases. Scheduler
tests cover rejected extreme PPQ grids (including an extreme bar anchor
and triplets), recovery on the next valid beat and an adjacent large
representable grid. Processor tests confirm that rejected host timing
clears an audible click tail and that a valid beat renders again.

| Local check | Result |
| --- | --- |
| Focused MSVC x64 C++17 optimized host-timing suite | PASS |
| Clang 22.1.3 undefined-behavior and float-cast-overflow sanitizer, host-timing suite | PASS, no runtime sanitizer diagnostics; linker emitted CRT import warnings (LNK4217) |
| Windows x64 Debug and Release CMake configure/build | PASS, final rebuilds completed without compiler warnings |
| CTest Debug and Release | PASS, 8/8 each, including processor, host timing and factory presets |
| Toolchain | PASS, JUCE 9.0.2 |
| Release VST3 Validator | PASS, 47/47; component ID ABCDEF019182FAEB4A66686554666C6F unchanged |
| Targeted Clang-Tidy on scheduler, host timing and processor tests | Completed, exit 0 for each; 23, 96 and 215 warning occurrences respectively |
| Native macOS Debug/Release, branch CI and host qualification | Not run locally; pending relevant CI and separate host verification |

Using unchanged Debug target include paths and definitions from the
generated MSBuild projects, Clang-Tidy reported one fewer scheduler
warning, the same count in processor tests, and three additional
host-timing test bounds advisories compared with the #69 audit logs.
Each new subscript access is guarded by a short-circuit size check.
No production warning signature increased, no analysis policy was
changed and no warning-free baseline is claimed. Broader triage remains
in #79; #77 remains the mandatory candidate-specific security gate.

Commands from Developer PowerShell for VS 18:

```powershell
cmake --preset windows-x64-debug
cmake --build --preset windows-x64-debug
ctest --preset windows-x64-debug
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
ctest --preset windows-x64-release
. .\scripts\invoke-vstvalidator.ps1
Invoke-VstValidator '.\build\windows-x64-release\TempoFlowPlugin_artefacts\Release\VST3\TempoFlow.vst3'
```

Focused compiler commands from `build/issue67-diagnostics`:

```powershell
cl.exe /nologo /std:c++17 /EHsc /O2 /W4 /I../../src ../../tests/host_timing_tests.cpp ../../src/timing/BeatScheduler.cpp /Fe:host-timing-msvc.exe
.\host-timing-msvc.exe
clang++.exe -std=c++17 -O1 -g '-fsanitize=undefined,float-cast-overflow' -fno-sanitize-recover=all -I../../src ../../tests/host_timing_tests.cpp ../../src/timing/BeatScheduler.cpp -o host-timing-ubsan.exe
.\host-timing-ubsan.exe
```

The accepted November installer SHA-256 remains
`DC69E2956B3C2AF208835A51A643C5DA234B22082D6A5381D274B93113A66127`.
No installer was rebuilt or deployed. Keep #67 open until review and
native cross-platform checks complete; #5 and #77 remain separate.
