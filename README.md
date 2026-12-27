<p align="center">
  <img src="assets/tempoflow-logo.png" alt="TempoFlow logo" width="220">
</p>

<h1 align="center">TempoFlow</h1>

<p align="center">
  Open-source metronome tools for musicians.
</p>

<p align="center">
  <a href="https://github.com/jfheinrich-eu/tempoflow/actions/workflows/ci.yml"><img src="https://github.com/jfheinrich-eu/tempoflow/actions/workflows/ci.yml/badge.svg" alt="CI status"></a>
  <a href="https://codecov.io/gh/jfheinrich-eu/tempoflow"><img src="https://codecov.io/gh/jfheinrich-eu/tempoflow/graph/badge.svg" alt="Code coverage"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0--only-blue.svg" alt="License: AGPL-3.0-only"></a>
  <img src="https://img.shields.io/badge/status-MVP%20pre--release-orange.svg" alt="Status: MVP pre-release preparation">
</p>

[Project website](https://jfheinrich-eu.github.io/tempoflow/) | [Documentation dashboard](docs/README.md) | [Development roadmap](https://github.com/orgs/jfheinrich-eu/projects/5)

## Overview

TempoFlow is a native VST3 metronome and a planned standalone browser application built around the same portable `.tempoflow` preset contract. The native plug-in follows valid host transport, tempo, meter, PPQ position and audio-buffer position. It renders synthesized clicks and supports grouping-driven accents, six click roles, triplet subdivisions and master volume. It has one mono output, no audio input and no custom editor.

The PWA and VST3 do not share application code or runtime dependencies. They share the preset schema, musical semantics, validation rules and reference presets. PWA interoperability is separate product work.

## Project status

| Target | Status |
| --- | --- |
| VST3 MVP 0.1.0, Windows x64 | Accepted historical release candidate; public release in preparation |
| Cubase Elements 15 | Historical MVP host acceptance and clean-VM installation/uninstallation passed |
| macOS Universal | Unsigned ARM64 and x86_64 builds; no host qualification or binary distribution claimed |
| Element | Planned 0.2.0 host qualification |
| Preset Format 1.0 | Approved JSON interchange contract, seven reference presets |
| PWA, product 1.0 | Separate product roadmap |

The complete VST-010 Cubase acceptance matrix was executed on October 27, 2026; the exact candidate installer passed clean-VM verification on November 21. The subsequent Phase 0 maintenance changes have separate automated evidence. The final public package must be qualified at its own source revision and hash.

**Known limitation:** intermittent click omission during sustained Cubase playback ([#45](https://github.com/jfheinrich-eu/tempoflow/issues/45)) is accepted for the MVP but blocks 0.2.0. The sample-accurate scheduling design does not imply that every beat has been proven under every host condition. See the [release verification](docs/release-verification-0.1.0.md), [Phase 0 audit](docs/phase-0-verification.md) and [publication checklist](docs/vst3-0.1.0-publication-checklist.md).

No public binary release is available yet. Do not rely on the MVP for production-critical playback. MIDI control, explicit Internal Mode in the VST3, direct user-preset editing/import, a custom editor and MIDI Clock are not implemented in 0.1.0.

## Get started

### Requirements

- Windows 10 x64 with Visual Studio Build Tools 2026, MSVC x64 and Windows SDK `10.0.26100.0`; or macOS with Xcode and Apple Clang.
- CMake 3.25 or newer and Git.
- Node.js 24 LTS with npm, PowerShell 7, and compatible LLVM `clang-format` and `clang-tidy` for development checks.
- Visual Studio Code 1.116 or newer with built-in Copilot Chat and recommended extensions for the documented development workflow.

JUCE 9.0.2 is fetched automatically from its pinned source commit. A global JUCE installation is not required.

### Build and test on Windows

From Developer PowerShell for VS 18:

```powershell
git clone https://github.com/jfheinrich-eu/tempoflow.git
cd tempoflow
.\scripts\setup-dev.ps1
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
ctest --preset windows-x64-release
```

The VST3 is generated under `build/windows-x64-release/TempoFlowPlugin_artefacts/Release/VST3/TempoFlow.vst3`. Building does not install it. For Debug, macOS Universal, the toolchain check, factory presets and development installation, see the [build guide](docs/building-vst3.md).

The Windows installer is built with NSIS 3.13 using `.\scripts\build-windows-installer.ps1`. It includes the plug-in, seven factory presets and legal notices. Follow the [installer guide](docs/windows-installer.md) and [release validation VM guide](docs/release-validation-vm.md), rather than distributing an unverified development build.

## Presets

TempoFlow presets are UTF-8 JSON files with the `.tempoflow` extension. Preset Format 1.0 describes tempo (20–300 BPM), meter, grouping, beat roles, no subdivision or triplets, sound set, master volume and playback mode. Host Mode uses DAW tempo and meter; the VST3 MVP does not expose a standalone Internal Mode control.

- [Approved specification](docs/Preset%20Format%201.0/Tempoflow%20Preset%20Format%201.0.md)
- [JSON Schema](docs/Preset%20Format%201.0/tempoflow-preset.schema.json)
- [Seven reference presets](docs/Preset%20Format%201.0/presets)
- [Plug-in preset state and host restoration](docs/plugin-state.md)

Validate the reference presets with the Release command-line validator:

```powershell
.\build\windows-x64-release\TempoFlowPresetValidator_artefacts\Release\TempoFlowPresetValidator.exe `
  ".\docs\Preset Format 1.0\presets"
```

## Roadmap

| Phase | Objective |
| --- | --- |
| 0 | Engineering baseline and MVP 0.1.0 release preparation |
| 1 | Host timing, scheduling reliability and explicit Host/Internal modes |
| 2 | Configurable MIDI input |
| 3 | Editable user presets and local import/export |
| 4 | Metronome editor and configuration |
| 5 | Beat-event forwarding and MIDI Clock feasibility |
| 6 | Dual-host VST3 0.2.0 qualification |
| 7 | Developer handbook and architecture navigation |

The [GitHub project](https://github.com/orgs/jfheinrich-eu/projects/5) is authoritative for issue status; the table describes scope, not acceptance. See the [0.2.0 engineering gates](docs/vst3-0.2.0-quality-gates.md) and [project kickoff and decisions](PROJECT_KICKOFF.md). Preset Format 1.0, VST3 versions and the future product 1.0 are independent version tracks.

## Contributing and security

Read [CONTRIBUTING.md](CONTRIBUTING.md), the [Code of Conduct](CODE_OF_CONDUCT.md) and the [documentation dashboard](docs/README.md). Use [SECURITY.md](SECURITY.md) for private vulnerability reporting.

## License

TempoFlow is licensed under the [GNU Affero General Public License v3.0 only](LICENSE). JUCE is used under its AGPLv3 option. See [third-party notices](THIRD_PARTY_NOTICES.md) and the publication checklist for corresponding-source and notice obligations.
