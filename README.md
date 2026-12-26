<p align="center">
  <img src="assets/tempoflow-logo.png" alt="TempoFlow logo" width="220">
</p>

<h1 align="center">TempoFlow</h1>

<p align="center">
  Sample-accurate metronome tools for musicians.
</p>

<p align="center">
  <a href="https://github.com/jfheinrich-eu/tempoflow/actions/workflows/ci.yml"><img src="https://github.com/jfheinrich-eu/tempoflow/actions/workflows/ci.yml/badge.svg" alt="CI status"></a>
  <a href="https://codecov.io/gh/jfheinrich-eu/tempoflow"><img src="https://codecov.io/gh/jfheinrich-eu/tempoflow/graph/badge.svg" alt="Code coverage"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0--only-blue.svg" alt="License: AGPL-3.0-only"></a>
  <img src="https://img.shields.io/badge/status-pre--alpha-orange.svg" alt="Status: pre-alpha">
</p>

## Overview

TempoFlow is an open-source, cross-platform metronome system built around a shared `.tempoflow` preset format. The planned product family consists of:

- a browser-based PWA for standalone practice;
- a native VST3 plug-in synchronized to a DAW host;
- a platform-independent JSON preset format shared by both applications.

The primary host-validation target is the Windows x64 VST3 MVP `0.1.0` for Cubase Elements 15. The repository also produces an unsigned macOS Universal VST3 for `arm64` and `x86_64`. TempoFlow follows host transport, tempo, time signature, PPQ position, and audio-buffer position to generate sample-accurate clicks.

TempoFlow uses three independent version tracks:

- **Preset Format 1.0** identifies the stable `.tempoflow` interchange contract.
- **VST3 MVP 0.1.0** identifies the current plug-in prototype target.
- **TempoFlow 1.0** will identify a future product release. Its scope is not defined by the VST3 MVP and includes no claim that the PWA is complete.

## Project status

TempoFlow is in pre-alpha development. The preset specification, JSON Schema, semantic validator, typed preset runtime model, seven reference presets, Windows build environment, sample-accurate host synchronization, synthetic VST3 click engine, grouping-driven accents, triplet subdivisions, internal preset-state loading, VST3 project-state restoration, and native factory `.vstpreset` generation are available. Triplet mode divides each denominator-defined host beat into three equal pulses with a distinct, quieter and shorter sound on the intermediate pulses. Cubase Elements 15 discovers all seven factory presets, exposes their catalogue metadata, restores Cubase-managed user presets, and restores non-default project state. Grouping and triplet playback are covered by automated tests and passed focused Cubase acceptance in Release at 48 kHz with a 192-sample ASIO process buffer. The complete VST-010 Cubase matrix was executed on October 27, 2026, across the required build configurations, sample rates, buffer sizes, transport operations, tempo modes, meters, presets, invalid-input cases, and project restoration. No release-blocking failure was reported; the intermittent non-blocking click omission remains tracked separately in issue #45.

Do not use the current repository as a production plug-in or depend on API stability.

The 0.1.0 candidate is accepted but not published. See [publication checklist](docs/vst3-0.1.0-publication-checklist.md). The planned VST3 0.2.0 target adds Cubase and Element qualification, MIDI, editable presets and an editor. See [engineering and acceptance gates](docs/vst3-0.2.0-quality-gates.md) and [JUCE dependency assessment](docs/juce-security-assessment-0.2.0.md). No new host support or feature is claimed until verified.

## Architecture

```text
                         .tempoflow preset
                                 |
                  +--------------+--------------+
                  |                             |
                  v                             v
          TempoFlow PWA                 TempoFlow VST3
       Base44 / TypeScript                 JUCE / C++
                  |                             |
                  v                             v
             Web Audio                    Cubase host
```

The PWA and VST3 plug-in do not share application source code. Their contract is the preset schema, musical semantics, validation rules, and reference presets.

## Requirements

- Windows 10 x64 with Visual Studio Build Tools 2026, the MSVC x64 toolchain, and Windows SDK `10.0.26100.0`; or
- macOS with Xcode and Apple Clang for unsigned Universal `arm64` and `x86_64` builds
- CMake 3.25 or newer
- Git
- Node.js 24 LTS with npm for the pinned command-line development tools
- `clang-format` and `clang-tidy` from the Visual Studio LLVM tools on Windows or a compatible LLVM installation on macOS
- Visual Studio Code 1.116 or newer with built-in Copilot Chat
- Microsoft C/C++ and CMake Tools extensions

JUCE `9.0.2` is fetched automatically by CMake from its pinned commit. A global JUCE installation is not required.

Run the idempotent setup helper from Developer PowerShell to verify the required commands, install lockfile-pinned CLI dependencies, and install missing recommended VS Code extensions:

```powershell
.\scripts\setup-dev.ps1
```

Use `-WhatIf` to inspect extension installation actions without changing the VS Code installation. VS Code controls extension activation based on the open workspace and file types.

## Build the toolchain check

Clone the repository, then open it from the **Developer PowerShell for VS 18** profile:

```powershell
git clone git@github.com:jfheinrich-eu/tempoflow.git
cd tempoflow
code .
```

Configure, build, and run the Debug check:

```powershell
cmake --fresh --preset windows-x64-debug
cmake --build --preset windows-x64-debug
.\build\windows-x64-debug\TempoFlowToolchainCheck_artefacts\Debug\TempoFlowToolchainCheck.exe
```

Configure, build, and run the Release check:

```powershell
cmake --fresh --preset windows-x64-release
cmake --build --preset windows-x64-release
.\build\windows-x64-release\TempoFlowToolchainCheck_artefacts\Release\TempoFlowToolchainCheck.exe
```

Run the semantic preset tests in both configurations:

```powershell
ctest --preset windows-x64-debug
ctest --preset windows-x64-release
```

## Build the VST3

TempoFlow is an instrument with no input bus, one mono output, and no custom editor. It follows valid host transport data and generates preset-driven synthetic clicks.

Build the Release bundle from **Developer PowerShell for VS 18**:

```powershell
cmake --preset windows-x64-release
cmake --build build/windows-x64-release `
  --config Release `
  --target TempoFlowPlugin_VST3
```

The Release VST3 bundle is generated under:

```text
build/windows-x64-release/TempoFlowPlugin_artefacts/Release/VST3/TempoFlow.vst3
```

Building does not copy the plug-in into a system or user VST3 directory. Installation remains an explicit step.

Build the Windows x64 release installer from **Developer PowerShell for VS 18** after installing NSIS 3.13:

```powershell
.\scripts\build-windows-installer.ps1
```

The verified installer is written to `build/windows-x64-release/package/TempoFlow-0.1.0-windows-x64.exe`. It installs the VST3 and native factory presets into Steinberg's system-wide locations. See [Windows release installer](docs/windows-installer.md) for build, installation, and clean uninstall validation.

Generate the seven native factory presets from the validated `.tempoflow` sources:

```powershell
cmake --build build/windows-x64-release `
  --config Release `
  --target TempoFlowFactoryPresets
```

The generated and round-trip-verified files are written to:

```text
build/windows-x64-release/factory-presets/Release
```

Install them into Steinberg's per-user factory preset location for development:

```powershell
.\scripts\install-factory-presets.ps1 -Configuration Release
```

Use `-WhatIf` to preview the installation. The script installs only the expected seven `.vstpreset` files under `%APPDATA%\VST3 Presets\jfheinrich\TempoFlow`. Cubase-managed user presets remain under `%USERPROFILE%\Documents\VST3 Presets\jfheinrich\TempoFlow`.

The complete configure, Debug and Release build, test, validation, installation, and troubleshooting procedure is documented in [Building the TempoFlow VST3](docs/building-vst3.md).

Build and run Steinberg's reference command-line test host as described in the [VST 3 Validator guide](docs/steinberg-validator.md).

Run and record the manual host checks with the [Cubase validation protocol](docs/cubase-validation.md).

The [code-coverage guide](docs/code-coverage.md) documents local collection and the informational Codecov workflow.

Validate a preset file or an entire directory:

```powershell
.\build\windows-x64-release\TempoFlowPresetValidator_artefacts\Release\TempoFlowPresetValidator.exe `
  ".\docs\Preset Format 1.0\presets"
```

Expected output:

```text
12-8 Blues.tempoflow: valid
Beat 1 Only.tempoflow: valid
Beats 2 + 4.tempoflow: valid
Slow Blues Shuffle.tempoflow: valid
Standard 3-4.tempoflow: valid
Standard 4-4.tempoflow: valid
Standard 6-8.tempoflow: valid
```

## Preset format

TempoFlow presets are UTF-8 JSON files with the `.tempoflow` extension. Preset Format 1.0 supports:

- tempos from 20 to 300 BPM;
- simple, compound, and odd meters with explicit grouping;
- no subdivision or triplet subdivision;
- six click roles: `accent`, `normal`, `high`, `low`, `wood`, and `mute`;
- a sound-set identifier and master volume;
- internal and host playback modes.

See the [Preset Format 1.0 specification](docs/Preset%20Format%201.0/Tempoflow%20Preset%20Format%201.0.md), the [JSON Schema](docs/Preset%20Format%201.0/tempoflow-preset.schema.json), and the [reference presets](docs/Preset%20Format%201.0/presets).

Native C++ coverage collection and Codecov behavior are documented in [Code Coverage](docs/code-coverage.md).

Preset loading, transactional failure handling, real-time publication, and Cubase project-state restoration are documented in [Plug-in Preset State](docs/plugin-state.md).

## Roadmap

1. Add the headless JUCE VST3 scaffold with a mono output. Complete.
2. Implement sample-accurate host synchronization. Complete.
3. Add the synthetic click engine and initial click-role mapping. Complete.
4. Add the typed preset runtime model. Complete.
5. Integrate the semantic preset validator and runtime model with plug-in state loading. Complete.
6. Validate the current plug-in, factory-preset, and project-state workflow with Steinberg tools and Cubase Elements 15. Complete.
7. Validate grouping-driven accents and audible triplet subdivisions in Cubase Elements 15 for VST3 MVP 0.1.0.
8. Verify preset interoperability with the PWA as separate post-MVP product work.

Detailed decisions and risks are tracked in [PROJECT_KICKOFF.md](PROJECT_KICKOFF.md).

## Contributing

TempoFlow welcomes focused issues and pull requests. Read [CONTRIBUTING.md](CONTRIBUTING.md) before making changes. All contributions must follow the [Code of Conduct](CODE_OF_CONDUCT.md).

## Security

Do not report vulnerabilities in public issues. Follow the private reporting process in [SECURITY.md](SECURITY.md).

The [CodeQL analysis guide](docs/codeql-analysis.md) defines the first-party scan scope, dependency boundary, alert triage, and review criteria.

## License

TempoFlow is licensed under the [GNU Affero General Public License v3.0 only](LICENSE). JUCE is used under its AGPLv3 option. Distribution of binaries must comply with all corresponding-source and notice obligations.
