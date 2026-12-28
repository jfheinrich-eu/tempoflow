# VST3 0.1.0 publication checklist

Status: accepted candidate, not published. Preparation only; no release
authorization is implied by closing the MVP implementation milestone.

## Phase 0 security approval

- [ ] Before creating the first release (including a draft or pre-release), verify that [Phase 0 issue #77](https://github.com/jfheinrich-eu/tempoflow/issues/77) is closed with explicit maintainer approval for the exact source commit and installer SHA-256. Missing evidence, unresolved security blockers or a changed candidate block release creation. Repeat affected checks and renew approval after changes. Closure alone does not authorize publication.

## Baseline evidence

- Verified source: `3826ce5f0272c213663f0b6a626ebed72fd29e24`.
- Verification document merged in PR #50; see
  [release verification](release-verification-0.1.0.md).
- Current remote main observed on 2026-12-26:
  `a3639f3e2cc9a16fb2d53954e530909d8d1efd97` (PR #51).
  Compared with the verification documentation branch
  `e870dd3d05cbca567b14b787884ba3d74868f7b6`, the only changed
  file is `.github/workflows/codeql.yml` (CodeQL action pin update).
  No plug-in implementation or installer source changed.
- Current main CI, CodeQL and coverage runs succeeded:
  [CI](https://github.com/jfheinrich-eu/tempoflow/actions/runs/51852147309),
  [CodeQL](https://github.com/jfheinrich-eu/tempoflow/actions/runs/51852147322),
  [coverage](https://github.com/jfheinrich-eu/tempoflow/actions/runs/51852147335).
- Local existing `build/windows-x64-release/package/TempoFlow-0.1.0-windows-x64.exe`
  SHA-256 observed 2026-12-26:
  `DC69E2956B3C2AF208835A51A643C5DA234B22082D6A5381D274B93113A66127`.
  Matches the accepted clean-VM installer exactly.
- Historical acceptance: 8/8 Debug and Release CTest, 47/47 Steinberg
  Validator and complete documented Cubase matrix; clean Windows 11 VM
  with Cubase Elements 15.0.40 passed install/uninstall. These are
  historical measurements, not newly executed host tests.
- GitHub Releases was empty at the time of this check. Do not substitute
  the differently hashed installed per-user binary for this artifact.

## Current release preparation (2026-12-27)

The maintainer approved preparing a public Windows VST3 MVP pre-release at Phase 0 closure, not publishing it yet. The local historical installer hash was rechecked and matches the November candidate. Phase 0 changed first-party source after that candidate; the historic installer must not be relabeled as a current build. Prepare a new candidate from the final approved revision and repeat applicable clean-VM and host verification on that exact artifact. Preserve the historical candidate unchanged.

- Distribution: Windows x64 NSIS installer, SHA-256 checksum, release notes, and corresponding source and notices via GitHub Releases. No macOS binary, PWA deployment or package registry; macOS remains an unsigned build target.
- Release workflow: manual preparation on trusted `main`, version/tag and source revision validation, separated build/test and draft-publication permissions, explicit maintainer approval before public release. The workflow is planned, not implemented yet.
- Review the [JUCE dependency assessment](juce-security-assessment-0.2.0.md) (#5), resolve the confirmed scheduler integer boundary defect (#67) before public binary qualification, and disclose #45 as the known MVP limitation. Do not claim Element, Internal Mode, MIDI control or the editor in 0.1.0.
- Use [release validation VM](release-validation-vm.md), the [Cubase protocol](cubase-validation.md), and the [Steinberg validator](steinberg-validator.md) for the exact release candidate. Record the SHA-256, source revision and actual test evidence; publish the same bytes tested.

## Release decision

- [x] Record exact tested revision and installer hash.
- [x] Reconcile accepted implementation and readiness; issues #17/#24
  closed after #29 and PR #50. Milestone 1 is closed.
- [x] Preserve #45 as a known, accepted, non-blocking MVP limitation.
  It is blocking for 0.2.0; see [quality gates](vst3-0.2.0-quality-gates.md).
- [x] Refer to [third-party notices](../THIRD_PARTY_NOTICES.md) and
  [license](../LICENSE); installer notice verification is documented
  in the historical evidence.
- [ ] Review current dependency assessment with the maintainer; the
  accepted 9.0.2 artifact does not contain later JUCE hardening.
- [x] Decide to prepare a public Cubase-validated MVP pre-release, pending
  final package qualification and separate publication approval.
- [ ] If publication approved, confirm immutable tag target, release
  text, asset and SHA-256, license/corresponding source availability,
  known limitation and platform support. Do not rebuild or change the
  acceptance hash without new verification.
- [ ] Verify actual GitHub release and asset hash after publication.

Public release notes must not claim Element validation, custom editor,
MIDI input/output, editable/importable user presets, or Internal mode in
0.1.0. macOS is an unsigned build target, not a validated distribution.
