---
title: TempoFlow Project Kickoff
aliases:
  - TempoFlow Kickoff
project: TempoFlow
status: implementation
updated: 2026-12-27
tags:
  - tempoflow
  - metronome
  - base44
  - pwa
  - vst3
  - cubase
  - preset
---

# TempoFlow Project Kickoff

## Executive summary

TempoFlow is a cross-platform metronome system. Its initial product family consists of:

1. a Base44 PWA for standalone browser use;
2. a native VST3 plug-in synchronized to a DAW;
3. the shared, platform-independent `.tempoflow` preset format.

The PWA and VST3 plug-in do not share application source code. They share the preset schema, musical semantics, validation rules, and preset files.

The first engineering target is a lean VST3 MVP for Cubase Elements 15. It follows the host with sample accuracy, generates metronome audio, and exposes native factory `.vstpreset` files generated from the existing `.tempoflow` reference presets. Direct cloud or Base44 integration is explicitly outside the MVP.

### Version terminology

TempoFlow uses three independent version tracks:

- **Preset Format 1.0** identifies the stable, platform-independent `.tempoflow` interchange contract. It is not a product version.
- **VST3 versions** identify native plug-in releases: MVP 0.1.0 is the accepted Windows x64 Cubase candidate; 0.2.0 is the planned professional feature release, with independent dual-host qualification.
- **TempoFlow 1.0** will identify a future product release. Its scope is not defined by the VST3 MVP, and no VST3 MVP completion claim includes completion of the PWA.

### Current delivery status

The November 2026 Windows 0.1.0 release candidate completed the Cubase and clean-VM verification process. It remains unpublished. Phase 0 of the 0.2.0 roadmap is in progress; the final public 0.1.0 package is planned at Phase 0 closure, subject to security review, fresh qualification and explicit publication approval. See the [publication checklist](docs/vst3-0.1.0-publication-checklist.md) and [documentation dashboard](docs/README.md).

The [development project](https://github.com/orgs/jfheinrich-eu/projects/5) is authoritative for the current roadmap: Phase 0 engineering baseline; Phase 1 host/timing reliability and explicit Host/Internal modes; Phase 2 MIDI input; Phase 3 editable presets; Phase 4 editor/configuration; Phase 5 beat forwarding and MIDI Clock feasibility; Phase 6 qualification in Cubase and Element; Phase 7 developer handbook. The [quality gates](docs/vst3-0.2.0-quality-gates.md) define acceptance before implementation. The PWA remains separate.

## Product concept

A TempoFlow setup describes:

- tempo;
- meter and musical grouping;
- subdivision;
- beat pattern;
- click roles;
- sound set;
- master volume;
- playback mode.

The same preset must work in at least the PWA and VST3 plug-in. Standalone, mobile, and desktop applications may follow later.

### Target audience hypothesis

> TempoFlow is for musicians who need flexible metronome patterns for practice and production and want to move those patterns between a browser and a DAW.

This target audience still requires explicit product validation.

## Current assets

### Base44 PWA

- Name: TempoFlow
- Base44 app ID: `6a1fa5495a74e26d9d8fe055`
- Intended availability: public
- Visitor login: not planned
- Base44 login is limited to operator access through “Edit with Base44”.
- Previous inspection exposed only the built-in `admin` and `user` model.
- Custom entity schemas were not visible.
- The PWA represents Internal Mode and controls tempo, start, stop, meter, subdivision, and pattern.
- The intended implementation uses JavaScript or TypeScript and Web Audio.

It remains unclear whether the PWA processes data exclusively in the client, in hidden Base44 resources, or through external services.

### Preset Format 1.0

Available artifacts:

- approved domain specification;
- Draft 2020-12 JSON Schema;
- seven reference presets.

Documentation:

- [TempoFlow Preset Format 1.0](docs/Preset%20Format%201.0/Tempoflow%20Preset%20Format%201.0.md)
- [TempoFlow Preset JSON Schema](docs/Preset%20Format%201.0/tempoflow-preset.schema.json)
- [Reference presets](docs/Preset%20Format%201.0/presets)

All seven reference files are valid JSON and satisfy the documented semantic core checks for BPM, meter, grouping, beat positions, click roles, subdivision, and volume.

### VST3

The repository contains a headless VST3 scaffold with a mono output, host-timing scheduler, synthetic click engine, semantic preset validator, typed preset runtime model, transactional preset loading, preset-driven beat roles and volume, grouping-aware playback, triplet subdivisions, VST3 project-state restoration, and reproducible native factory-preset generation. Cubase Elements 15 acceptance passed for plug-in discovery, all seven factory presets, catalogue metadata, user-preset restoration, project-state restoration, grouping-aware accents, and audible triplet subdivisions. The complete VST-010 Cubase matrix was executed on October 27, 2026, without a release-blocking finding.

- Technology: C++17 and JUCE 9.0.2
- Plug-in format: VST3 only
- Reference host: Cubase Elements 15
- MVP DAW mode: automatic Host Mode; explicit Internal Mode is planned for 0.2.0
- Internal audio processing: mono
- Main output: mono
- Additional outputs: preserve architectural extensibility; do not implement in the MVP
- Timing inputs: host transport, PPQ/sample position, and audio-buffer position
- Current implementation: sample-accurate host timing with validated preset roles, master volume, and project-state restoration
- Goal: preset-driven, sample-accurate click generation with safe project-state restoration

A browser-to-ASIO bridge and a Base44 runtime dependency are excluded.

## Shared domain model

```text
TempoFlow Core
|
+-- Tempo
+-- Meter
|   +-- Grouping
+-- Subdivision
+-- Pattern
|   +-- ClickType
+-- SoundSet
+-- Volume
+-- Playback Mode
```

Keep these technical areas separate:

```text
TempoFlow
|
+-- Musical Model
+-- Preset Model
+-- Playback Engine
+-- User Interface
```

## Preset contract

- Extension: `.tempoflow`
- Encoding and representation: UTF-8 JSON
- Schema discriminator: `tempoflow-preset`
- Current reference schema version: `1.0.0`
- Versioning: Semantic Versioning

Core rules:

- BPM range: `20` to `300`; fractional values are allowed.
- V1 meter denominators: `2`, `4`, `8`, and `16`.
- `meter.grouping` is required.
- The sum of `grouping` equals `meter.numerator`.
- An all-singleton grouping automatically accents only beat 1.
- Every other grouping makes each calculated group start eligible for automatic promotion from `normal` to `accent`.
- Explicit `accent`, `high`, `low`, `wood`, and `mute` roles override grouping promotion.
- The beat count equals `meter.numerator`.
- Beat positions cover `1..numerator` without omissions or duplicates.
- Volume range: `0.0` to `1.0`.
- Unknown optional fields are ignored.
- Unsupported required values produce an error.

V1 subdivisions:

- `none` with `partsPerBeat: 1`;
- `triplet` with `partsPerBeat: 3`.

Click roles:

```text
accent
normal
high
low
wood
mute
```

A click role is not a concrete audio file. The selected sound set maps each role to a sample or synthesized sound.

Application-specific state is not stored in a preset. This includes ASIO devices, audio interfaces, Cubase buses, sample rate, buffer size, window geometry, UI theme, browser state, and Base44 user data.

## Playback modes

### Internal Mode

TempoFlow controls tempo, transport, meter, subdivision, and pattern. The preset BPM is active.

### Host Mode

Loading TempoFlow as VST3 activates Host Mode automatically. The DAW controls tempo, transport, song/sample position, and time signature. TempoFlow continues to control click roles, pattern, sound set, master volume, and subdivision behavior.

Host tempo and time signature override preset values at runtime without modifying the preset. TempoFlow may run alongside the Cubase metronome and does not disable or replace it.

## Audio strategy

- Prefer redistributable samples with documented provenance and licensing.
- Synthesize a click when no suitable sample is available.
- `mute` needs no audio resource.
- V1 has one master volume at `sound.volume`.
- V1 has no per-click-role volume.

The MVP uses synthetic clicks so unresolved sample licenses cannot block the prototype.

## VST3 MVP 0.1.0

The first viable prototype must:

- load reliably in Cubase Elements 15;
- provide one mono main output;
- generate audio;
- follow host transport, tempo, and time signature;
- detect beat 1 with sample accuracy;
- support all six click roles;
- load factory and user `.vstpreset` files through the host;
- preserve the shared `.tempoflow` semantics inside VST3 component state;
- apply the master volume;
- restore consistent state when reopening a Cubase project;
- operate without Base44 or network access.

The MVP follows Steinberg's host-managed preset model and does not require a project-owned preset interface. It excludes cloud synchronization, direct Base44 integration, a plug-in preset editor, Silent Bar Trainer, Tempo Trainer, user-defined sound sets, mobile integration, a custom plug-in editor, and functional multi-output routing. Direct `.tempoflow` import in the VST3 remains separate interoperability work and must not replace the standard `.vstpreset` workflow.

## Public PWA requirements

Before publication, provide:

- a legal notice;
- a privacy policy based on verified data flows;
- a central contact address;
- a suitable operator address;
- documentation of external services and data processing.

The “Edit with Base44” button is a low technical risk and a P3 branding issue. Remove it after the planned plan change, but do not change plans for this reason alone. Recheck plans, pricing, GitHub synchronization, and external-agent access immediately before purchase.

## Confirmed decisions

- `.tempoflow` is the shared preset format.
- JSON is the internal representation.
- The preset model remains platform independent.
- Pattern and sound set remain separate.
- `meter.grouping` is mandatory.
- Grouping promotes only `normal` at eligible group starts; explicit non-neutral click roles remain unchanged.
- PWA and VST3 do not share application implementation.
- VST3 uses C++ and JUCE.
- VST3 uses host timing rather than an independent clock.
- Cubase is the timing authority in Host Mode.
- Host tempo and meter override preset values only at runtime.
- Audio processing and the main output are mono.
- Additional outputs remain architecturally possible.
- Base44 is not a VST3 runtime dependency.
- No browser-to-ASIO bridge will be built.
- Redistributable samples are preferred; synthesis is the fallback.

## VST3 engineering decisions

### VST-001 — Development environment

Status: confirmed

- Editor: Visual Studio Code
- Development and test OS: Windows 10 x64
- Project system: CMake
- Compiler: MSVC from Visual Studio Build Tools 2026
- Windows SDK: `10.0.26100.0`
- Build entry point: CMake Presets
- Language standard: C++17
- JUCE: `9.0.2`

### VST-002 — Local workflow

Status: confirmed

- Editing, builds, and tests run on Windows 10.
- VS Code is the only IDE.
- CMake Tools controls configuration and builds.
- CMake produces native Windows x64 builds with MSVC.
- Plug-in validation and Cubase tests run on the same Windows system.
- Debug and Release use separate build directories.

Native work on the target platform avoids unnecessary cross-build and ABI risks.

### VST-003 — Target and format

Status: confirmed

- MVP platform: Windows x64
- Supported OS: Windows 10
- Format: VST3 only
- Reference host: Cubase Elements 15
- Linux binary: outside the MVP
- Standalone application: outside the MVP
- Other plug-in formats: outside the MVP

Windows 11 has no MVP support commitment until it receives dedicated testing.

### VST-004 — Build and dependencies

Status: confirmed

- CMake 3.25 or newer
- Visual Studio 18 2026 generator with MSVC
- Windows SDK `10.0.26100.0`
- JUCE `9.0.2` fetched from commit `72782788ce18c2d4d760b28e0921d6ffc6431102`
- no global JUCE installation
- reproducible Debug and Release presets
- separate Debug and Release build directories
- no moving JUCE branches such as `master` or `develop`

Local verification on September 11, 2026 confirmed that both presets configure, build, and run the toolchain check and report `JUCE v9.0.2`.

License model: confirmed

- TempoFlow is developed and published under `AGPL-3.0-only`.
- JUCE is used under its AGPLv3 option.
- Distributed binaries must include corresponding source or an AGPL-compliant source offer.
- JUCE changes, TempoFlow source, build configuration, and required notices must be provided.

### VST-005 — Plug-in identity

Status: confirmed

- Plug-in name: `TempoFlow`
- Manufacturer: `jfheinrich`
- JUCE manufacturer code: `Jfhe`
- JUCE plug-in code: `Tflo`
- Bundle identifier: `eu.jfheinrich.tempoflow`
- VST3 MVP plug-in version: `0.1.0`

JUCE derives the VST3 class ID from the manufacturer and plug-in codes. Do not define a separate ID for this new JUCE plug-in. Product and manufacturer identifiers become immutable after first release.

### VST-006 — Preset locations

Status: confirmed

- Keep `.tempoflow` as the TempoFlow interchange format. Cubase does not discover this format as a VST3 preset.
- Let Cubase manage user-created `.vstpreset` files and VST3 project state through the standard host state callbacks.
- Install shared factory `.vstpreset` files read-only through the installer.
- Keep raw factory `.tempoflow` files as the versioned source for generating native factory presets. Do not install them into VST3 preset directories.
- Treat direct `.tempoflow` import as separate interoperability work. If approved later, it must not replace or bypass the standard VST3 preset workflow.
- Never hard-code absolute paths. Resolve Windows known folders through JUCE or the operating-system APIs.

Windows user-created VST3 preset path:

```text
%USERPROFILE%\Documents\VST3 Presets\jfheinrich\TempoFlow
```

Windows shared factory VST3 preset path:

```text
%PROGRAMDATA%\VST3 Presets\jfheinrich\TempoFlow
```

Windows per-user factory VST3 preset path for development:

```text
%APPDATA%\VST3 Presets\jfheinrich\TempoFlow
```

TempoFlow roaming configuration path:

```text
%APPDATA%\jfheinrich\TempoFlow
```

TempoFlow machine-local cache path:

```text
%LOCALAPPDATA%\jfheinrich\TempoFlow
```

Reference `.tempoflow` source path:

```text
docs/Preset Format 1.0/presets
```

User-scoped VST3 development installation path:

```text
%LOCALAPPDATA%\Programs\Common\VST3
```

### VST-007 — Preset failures

Status: confirmed

- A failed preset must not modify active state.
- Validate JSON syntax, schema, and semantics before applying state.
- Errors identify the file, violated rule, and offending value.
- Ignore unknown optional fields.
- Reject unknown major versions.
- Load supported `1.x` versions when all known required values are valid.
- Never perform file I/O, show dialogs, or throw exceptions from the audio thread.
- Read and validate files outside the audio thread, then publish immutable validated state safely.

### VST-008 — MVP sound source

Status: confirmed

- Use synthesized clicks for the MVP.
- Give all six click roles clearly distinguishable behavior.
- `mute` produces no audio.
- Add external samples only after license review.

### VST-009 — Host timing and meter changes

Status: confirmed

- Read the current host position for every audio block.
- Use PPQ position, BPM, time signature, sample rate, and block size as the time base.
- Calculate click events as sample offsets within the current block.
- Reset scheduler state safely on start, stop, and seek.
- Apply tempo and meter changes no later than the first block containing new host data.
- Treat preset BPM and meter as reference values in Host Mode.
- Produce silence rather than free-running timing when host data is absent or invalid.

Test Cubase behavior for multiple host changes within one audio block during prototyping.

### VST-010 — Test matrix

Status: confirmed

- [x] Debug and Release
- [x] 44.1, 48, and 96 kHz
- [x] buffer sizes 32, 64, 128, 256, 512, and 1024
- [x] fixed and automated tempo
- [x] simple, compound, and odd meters
- [x] start at a bar boundary and within a bar
- [x] stop, restart, loop, and seek
- [x] time-signature changes
- [x] all seven reference presets
- [x] invalid JSON, invalid schema, and invalid semantics
- [x] Cubase project save and reopen

The matrix was completed on October 27, 2026, with Cubase Elements 15.0.30 Build 287 (x64) on Windows 10 Pro 22H2, system build 19045.7807. Both Debug and Release builds were covered. The complete result record is maintained in the [Cubase validation protocol](docs/cubase-validation.md).

No release-blocking failure was reported. The intermittent missing click observed during extended playback is tracked separately in [issue #45](https://github.com/jfheinrich-eu/tempoflow/issues/45) as a non-blocking defect.

### VST-011 — Scaffold readiness

Status: confirmed

- Cubase-managed user presets use `%USERPROFILE%\Documents\VST3 Presets\jfheinrich\TempoFlow`.
- Shared factory `.vstpreset` files use `%PROGRAMDATA%\VST3 Presets\jfheinrich\TempoFlow`.
- Raw factory `.tempoflow` resources originate from `docs/Preset Format 1.0/presets` and serve as the source for generated `.vstpreset` files.
- The MVP uses synthesized click sounds.
- The initial VST3 scaffold has no custom graphical editor. Steinberg's host-managed preset workflow does not require one.

The initial scaffold, internal plug-in-state integration, native factory-preset selection, external Cubase state restoration, grouping-aware accents, triplet subdivisions, and complete VST-010 Cubase matrix are validated.

### VST-012 — Cubase preset and project-state validation

Status: confirmed

The completed validation covers host integration with the default state and conclusive non-default state restoration through the native factory `.vstpreset` files defined by VST-013.

1. Build and install the Release VST3 bundle.
2. Load TempoFlow in Cubase Elements 15 and complete the discovery, playback, transport, and project-lifecycle smoke tests.
3. Save the current default state as a Cubase-managed `.vstpreset`.
4. Confirm that Cubase stores the user preset below `%USERPROFILE%\Documents\VST3 Presets\jfheinrich\TempoFlow`.
5. Reload the `.vstpreset` and confirm that Cubase accepts the state without an error.
6. Save and reopen a `.cpr` project and confirm that Cubase accepts the project state without an error.
7. Repeat playback after stop, restart, seek, and a host meter change.
8. Record the Cubase version, sample rate, buffer size, observed preset path, and result in the [Cubase validation protocol](docs/cubase-validation.md).

Non-default validation:

1. Load a non-default factory `.vstpreset` with distinguishable click roles and master volume through Cubase.
2. Save and reload it as a Cubase-managed `.vstpreset`.
3. Save and reopen a `.cpr` project containing that state.
4. Verify that both restore paths reproduce the non-default audible state and complete preset JSON.

Acceptance criteria:

- Cubase loads the Release plug-in without a blocklist or scan error.
- Cubase can save and accept the default `.vstpreset` and project state without an error.
- TempoFlow writes no separate project-state file and does not write into its VST3 bundle.
- Cubase loads and restores a non-default VST-013 factory preset, a Cubase-managed user copy, and the corresponding `.cpr` project state.

Validation completed on September 26, 2026:

- Cubase Elements 15 discovered the Release VST3 and all seven installed factory presets.
- The tested preset names, click roles, and volume produced the expected audible behavior.
- A Cubase-managed user preset restored the selected non-default state.
- Reopening a `.cpr` project restored the same non-default state.
- Debug and Release CTest each passed 8 of 8 tests, and Steinberg's validator passed 47 of 47 tests.

### VST-013 — Native VST3 factory presets

Status: confirmed

TempoFlow is a simple VST3 plug-in and follows Steinberg's host-managed preset model. Cubase provides the user interface for selecting and saving presets. TempoFlow does not add a custom editor or a VST3 program list for this purpose.

Required preset set:

- Generate one valid `.vstpreset` factory preset for each of the seven validated reference `.tempoflow` presets.
- Use the original preset names with the `.vstpreset` suffix.
- Associate every file with TempoFlow's immutable VST3 processor class ID.
- Store the complete validated `.tempoflow` JSON through the normal VST3 component-state path.
- Produce the files reproducibly; do not handcraft or rename JSON files.

Format and location rules:

- Use Steinberg's binary VST3 preset format and the required `.vstpreset` file suffix.
- For development, install factory presets per user below `%APPDATA%\VST3 Presets\jfheinrich\TempoFlow`.
- For a system-wide release, install shared factory presets read-only below `%PROGRAMDATA%\VST3 Presets\jfheinrich\TempoFlow`.
- Let Cubase store user-created presets below `%USERPROFILE%\Documents\VST3 Presets\jfheinrich\TempoFlow`.
- Do not install `.tempoflow` files in VST3 preset directories and do not expect Cubase to discover them.
- Do not write presets into the VST3 bundle or Cubase installation directory.

Implementation rules:

- Use Steinberg's documented preset container and state lifecycle before considering a project-specific format writer.
- Generate presets through an automated tool or build step that exercises the same validated processor state used by Cubase.
- Keep preset generation outside the audio thread and outside normal plug-in playback.
- Keep `.tempoflow` as the platform-independent source format and `.vstpreset` as the host-facing distribution format.
- Treat direct `.tempoflow` import and export in the VST3 as separate interoperability work requiring its own decision.

Implementation:

- `TempoFlowVst3PresetGenerator` loads the built TempoFlow VST3 module through Steinberg's hosting helper.
- The generator obtains the processor class ID from the module factory rather than duplicating or hard-coding it.
- Each validated `.tempoflow` document is applied through `IComponent::setState` and serialized through Steinberg's `PresetFile` helper.
- Each generated preset contains a VST3 `Info` chunk. Plug-in name, vendor, category, and `VST3UniqueID` come from the built VST3 class; author and compatible musical style come from platform-neutral TempoFlow metadata.
- TempoFlow presets are classified as `Drum&Perc|Beats` and `Percussive` using Steinberg's predefined vocabulary. Project-specific categories such as `practice` are not misrepresented as musical styles.
- Each generated container is restored into a fresh component and its JSON state is compared with the source before the file is written.
- Automated generation verifies the metadata chunk and its expected catalogue attributes in addition to state restoration and byte reproducibility.
- The `TempoFlowFactoryPresets` build target writes all seven files below `build/<preset>/factory-presets/<configuration>`.
- `scripts/install-factory-presets.ps1` installs the exact expected set into the per-user factory location and supports `-WhatIf`.

Acceptance criteria:

- Cubase discovers all seven installed factory `.vstpreset` files without a TempoFlow file chooser.
- Cubase associates every preset with TempoFlow's VST3 class and exposes its author, plug-in name, vendor, plug-in category, musical category, instrument, character, and applicable style in its preset search filters.
- Loading each preset restores the expected name, click roles, master volume, and complete validated JSON.
- Cubase can save a user copy in the standard User location and reload it.
- A Cubase `.cpr` project restores the selected non-default preset state.
- Generated files use the correct processor class ID and pass automated structural and state-restoration checks.

Cubase acceptance completed on September 26, 2026. Cubase discovered all seven files in the per-user factory location, loaded them through its native preset browser, and reproduced the expected audible states. Saving and reloading a user copy and reopening a project with a non-default state also passed. A follow-up run with metadata-enabled presets confirmed all expected Cubase catalogue fields, including the `MediaAuthor` mapping displayed as **Staff > Author**. On October 26, 2026, a focused Release run in Cubase Elements 15.0.30 Build 287 at 48 kHz and a 192-sample ASIO process buffer passed all seven factory presets, including grouping-aware accents and audible triplet subdivisions. The complete VST-010 matrix was executed on October 27, 2026, across the required Debug and Release configurations, sample rates, buffer sizes, timing modes, meters, transport operations, invalid-input cases, and project restoration.

### VST-014 — Grouping playback semantics

Status: confirmed

Group starts are derived from `meter.grouping`. Beat 1 begins the first group, and each following group begins after the cumulative size of the preceding groups. Grouping `[3, 2]` therefore starts groups on beats 1 and 4.

An all-singleton grouping such as `[1, 1, 1, 1]` represents an ordinary simple meter and makes only beat 1 eligible for automatic grouping promotion. For every other valid grouping, each group start is eligible.

Grouping changes only the neutral `normal` role at an eligible group start:

| Pattern role at group start | Effective role |
|---|---|
| `normal` | `accent` |
| `accent` | `accent` |
| `high` | `high` |
| `low` | `low` |
| `wood` | `wood` |
| `mute` | `mute` |

Required reference behavior:

| Meter | Grouping | Effective accent beats |
|---|---|---|
| 4/4 | `[1, 1, 1, 1]` | 1 |
| 6/8 | `[3, 3]` | 1 and 4 |
| 5/4 | `[3, 2]` | 1 and 4 |
| 12/8 | `[3, 3, 3, 3]` | 1, 4, 7, and 10 |

In Host Mode, grouping promotion applies only when the host numerator and denominator match the preset meter. If they differ, the host remains the timing authority, grouping promotion is disabled, explicit pattern roles remain active for defined beat numbers, and undefined host beats remain silent. The stored preset is not modified.

These rules are implemented without allocation or locking in the audio callback and are covered by automated tests for the examples, explicit-role precedence, mute behavior, and host-meter mismatch. Focused Cubase acceptance passed on October 26, 2026.

### VST-015 — Windows release installer

Status: implemented; historical 0.1.0 clean-machine acceptance passed

- Build an unsigned Windows x64 installer with CPack and NSIS 3.13.
- Install the complete `TempoFlow.vst3` bundle to `%ProgramFiles%\Common Files\VST3`.
- Install exactly seven native factory `.vstpreset` files to `%ProgramData%\VST3 Presets\jfheinrich\TempoFlow`.
- Install the TempoFlow license, third-party notices, JUCE license and dependency inventory, and VST3 SDK license to `%ProgramFiles%\TempoFlow`.
- Never package raw `.tempoflow` sources.
- Never write to or remove Cubase-managed user presets under `%USERPROFILE%\Documents\VST3 Presets`.
- Keep per-user development plug-ins and factory presets outside the installer's ownership.
- Verify package inputs, system destinations, preset count, raw-source exclusion, and the generated executable in CI.

The exact November candidate passed the clean installation and uninstall procedure in the [release validation VM](docs/release-validation-vm.md), as recorded in [release verification](docs/release-verification-0.1.0.md). This historical result does not qualify a newly rebuilt installer. The final package must pass the same checks before publication.

## Open product decisions

- Confirm the primary audience.
- Define the three most important user journeys.
- Explain the product advantage over built-in DAW metronomes.
- Demonstrate the value of preset exchange between PWA and VST3.

## Open Base44 work

- Inventory visible and hidden data storage.
- Inspect local storage, cookies, analytics, and external requests.
- Verify `.tempoflow` import and export.
- Align legal notice and privacy policy with actual data flows.
- Check public reachability of operator and admin routes.

## Open preset-format work

- Define schema migration behavior and stable user-facing error codes before expanding editable presets.
- The C++ validator and reference-preset test suite are implemented; validate equivalent PWA behavior separately.
- Unknown major versions are rejected by the current semantic validator; preserve this behavior in migration design.

## Risks

### P1 — Real-time and host synchronization

Transport, meter changes, tempo automation, seeks, loops, and buffer boundaries must not drift or double-trigger.

An intermittent missing click during extended Cubase playback remains tracked in [issue #45](https://github.com/jfheinrich-eu/tempoflow/issues/45). It is reproducible but infrequent and remains a known, accepted MVP limitation; it blocks 0.2.0. An isolated scheduler reproduction is documented in [Phase 0 verification](docs/phase-0-verification.md), not yet proven to be the original live Cubase trigger.

### P1 — Semantic preset validation

JSON Schema cannot express all arithmetic relationships between sibling fields. Applications must separately validate grouping sums, beat counts, and beat positions.

### P1 — Unverified PWA data flows

The Base44 app has not been fully inventoried. Its privacy and security status remains provisional.

### P2 — Sound licenses

Unclear sample licenses can block distribution. Synthetic sounds are the safe MVP fallback.

### P3 — Base44 branding

The visible “Edit with Base44” button looks unprofessional but is not an urgent security issue.

## Original MVP delivery stages

The following stages describe the original product and MVP implementation sequence, not the current issue status. Refer to the current development roadmap and dated verification records for acceptance.

### A — Specification completion

- Express schema and semantic rules as executable tests.
- Confirm the MVP sound source.

### B — VST3 scaffold

- Add the JUCE plug-in target.
- Define immutable VST3 metadata.
- Configure a mono bus.
- Load the plug-in in Cubase Elements 15.

### C — Host synchronization

- Read transport, tempo, time signature, PPQ, sample position, and buffer position.
- Calculate beat and bar boundaries with sample accuracy.

### D — Audio and pattern

- Implement the click engine.
- Map all six click roles.
- Apply master volume.
- Process grouping-aware accents and triplet subdivisions. Implemented, unit-tested, accepted in a focused Cubase Release run, and covered by the completed VST-010 matrix.

### E — Presets

- Load preset state. Internal `.tempoflow` validation, state application, native VST-013 factory `.vstpreset` generation, and Cubase acceptance are confirmed.
- Validate structure and semantics. Implemented.
- Report errors without destabilizing active state. Implemented.
- Use all seven presets as integration tests. Implemented.

### F — PWA alignment

- Verify import and export.
- Test identical semantics with the same reference files.
- Inspect data flows and publication requirements.

### G — Release preparation

- Document installation and preset paths.
- Provide dependency and sample license evidence.
- Run the full test matrix.
- Complete legal notice, privacy policy, and download page.

## VST3 prototype definition of done

The prototype is complete when Cubase Elements 15 loads it reliably; transport, position, tempo, and meter are correct; clicks remain sample accurate across buffer sizes; every click role behaves correctly; all reference presets load; invalid presets fail safely; Host Mode never overrides the host; project reopening restores consistent state; and core operation requires no Base44 or network connection.

## References

- [JUCE repository and requirements](https://github.com/juce-framework/JUCE/blob/9.0.2/README.md)
- [JUCE CMake API](https://github.com/juce-framework/JUCE/blob/9.0.2/docs/CMake%20API.md)
- [Steinberg VST3 development setup](https://steinbergmedia.github.io/vst3_dev_portal/pages/Getting%2BStarted/How%2Bto%2Bsetup%2Bmy%2Bsystem.html)
- [Steinberg VST3 preset locations](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical%2BDocumentation/Locations%2BFormat/Preset%2BLocations.html)
- [Steinberg VST3 presets and program lists](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical%2BDocumentation/Presets%2BProgram%2BLists/Index.html)
- [Steinberg VST3 locations](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical%2BDocumentation/Locations%2BFormat/Plugin%2BLocations.html)
