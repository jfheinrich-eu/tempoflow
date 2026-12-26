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
