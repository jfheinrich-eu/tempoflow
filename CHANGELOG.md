# Changelog

All notable changes to TempoFlow will be documented here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and releases use [Semantic Versioning](https://semver.org/).

## [Unreleased]

### Fixed

- Reject unrepresentable scheduler ordinals and host PPQ grids before conversion or event generation, preserving normal timing and rounding behavior (#67).

### Changed

- Added on-demand macOS Universal Debug CI using the existing bounded runner recovery and a distinct Debug acceptance check.

- Refreshed the project overview, documentation dashboard, kickoff and website for the accepted MVP baseline and the 0.2.0 roadmap.

- Clarified preset slot sentinels, typed size calculations, calendar constants, limit diagnostics, and shared test fixtures without changing existing contracts.
- Added a bounded macOS ARM64 runner retry and Intel fallback for proven allocation failures, with a central CI acceptance check.

- Restored automatic pull request path labeling through the trusted default-branch workflow, without relaxing the public-repository event policy.

- Centralized musical timing invariants and named click, preset validation, file-read, and CLI constants without intended behavior changes.

- Recorded completion of the full VST-010 Cubase validation matrix across the required build configurations, sample rates, buffer sizes, timing modes, meters, transport operations, presets, invalid inputs, and project restoration.
- Raised the minimum CMake version to 3.25 for CMake Presets schema version 6.
- Pinned JUCE and GitHub Actions to immutable commit SHAs.
- Enforced defined metadata types, RFC 3339 timestamps, and safe integer conversion in preset validation.
- Bounded preset discovery, file reads, and JSON complexity before processing untrusted input.
- Isolated Codecov OIDC access from the job that builds and executes pull-request code.
- Extended native coverage to the typed preset runtime model and plugin processor.

### Added

- Reproducible system-wide Windows x64 installer packaging for the VST3 bundle, seven native factory presets, and required license notices.
- Sample-accurate triplet subdivisions with pattern-role precedence, mute handling, and a distinct quieter, shorter subdivision sound.
- Transactional plug-in preset loading, lock-free real-time state publication, preset-driven click roles and volume, and VST3 project-state restoration.
- Typed preset runtime model with bounded file loading and focused tests.
- Informational native C++ coverage reporting through Codecov.
- JUCE 9.0.2 CMake dependency and Windows Debug/Release presets.
- Toolchain verification executable.
- TempoFlow Preset Format 1.0 specification, JSON Schema, and reference presets.
- Public repository governance, contribution, security, automation, and Copilot configuration.
- Reusable semantic preset validator with positive, negative, and reference-preset tests.
- Reproducible Visual Studio 2026 CI configuration and development setup helper.
- PowerShell `Invoke-VstValidator` helper and usage documentation for validating the VST3 bundle.
- Native C++ line-coverage reporting through Microsoft Code Coverage and Codecov.
