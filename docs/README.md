# TempoFlow documentation dashboard

Use this page as the entry point for project documentation. For live issue and milestone status, see the [development project](https://github.com/orgs/jfheinrich-eu/projects/5). Last reviewed: 2026-12-27.

## Start here

| Audience | First stop |
| --- | --- |
| Musician | [Project overview](../README.md), [Windows installer](windows-installer.md), [Cubase validation](cubase-validation.md) |
| Developer | [Build guide](building-vst3.md), [plug-in state](plugin-state.md), [project decisions](../PROJECT_KICKOFF.md) |
| Maintainer | [Release checklist](vst3-0.1.0-publication-checklist.md), [quality gates](vst3-0.2.0-quality-gates.md), [PR policy](pull-request-policy.md) |

## Status key

- 🟢 Reference: current specification, guide or policy.
- 🔵 Evidence: dated verification; does not establish a newer binary's acceptance.
- 🟡 Open gate: decision or verification remains.

## User and preset documentation

| Document | Status | Purpose |
| --- | --- | --- |
| [Preset Format 1.0](Preset%20Format%201.0/Tempoflow%20Preset%20Format%201.0.md) | 🟢 Reference | Normative musical and interchange contract |
| [JSON Schema](Preset%20Format%201.0/tempoflow-preset.schema.json) and [reference presets](Preset%20Format%201.0/presets) | 🟢 Reference | Schema and seven portable acceptance fixtures |
| [Windows installer](windows-installer.md) | 🟢 Reference | Package contents, install and uninstall procedure |
| [Cubase validation protocol](cubase-validation.md) | 🔵 Evidence | Host procedure and historical VST-010 results |

## Development

| Document | Status | Purpose |
| --- | --- | --- |
| [Building the VST3](building-vst3.md) | 🟢 Reference | Windows/macOS build, test and development installation |
| [Plug-in preset state](plugin-state.md) | 🟢 Reference | Current state flow, validation and real-time handoff |
| [PowerShell scripts](project-helper.md) | 🟢 Reference | Developer tooling and usage |
| [Steinberg VST3 Validator](steinberg-validator.md) | 🟢 Reference | Interface validation procedure |

## Quality, security and governance

| Document | Status | Purpose |
| --- | --- | --- |
| [Coverage](code-coverage.md) | 🟢 Reference | Native measurement and informational Codecov policy |
| [CodeQL analysis](codeql-analysis.md) | 🟢 Reference | First-party scope and dependency boundary |
| [Commit policy](commit-policy.md) | 🟢 Reference | Atomic Conventional Commits and DCO enforcement |
| [Pull request policy](pull-request-policy.md) | 🟢 Reference | Approval, labeling and runner recovery |
| [JUCE dependency assessment](juce-security-assessment-0.2.0.md) | 🟡 Open gate | Upstream review, residual risk and decision before release/GUI |
| [VST3 0.2.0 quality gates](vst3-0.2.0-quality-gates.md) | 🟢 Reference | Acceptance requirements, not measured 0.2.0 results |

## Release and verification

| Document | Status | Purpose |
| --- | --- | --- |
| [Release validation VM](release-validation-vm.md) | 🟢 Reference | Repeatable clean Windows/Cubase verification |
| [0.1.0 release verification](release-verification-0.1.0.md) | 🔵 Evidence | Accepted November candidate and artifact hash |
| [0.1.0 publication checklist](vst3-0.1.0-publication-checklist.md) | 🟡 Open gate | Public release preparation and approvals |
| [Phase 0 verification](phase-0-verification.md) | 🔵 Evidence / 🟡 Open gate | Constant audit, diagnostic reproductions and outstanding Debug/static-analysis decisions |

## Maintenance rules

- Keep each normative requirement in its authoritative specification or policy. Link to it instead of copying it into several guides.
- Retain dated evidence; append new verification with the exact source revision, artifact identity and test environment.
- Update the dashboard when a document is added, superseded or changes status.
- Keep planned features, build support, measured host behavior and released downloads clearly separate.
- Keep the [developer handbook roadmap](https://github.com/jfheinrich-eu/tempoflow/issues/64) separate from the current source navigation; the full handbook is not yet complete.
