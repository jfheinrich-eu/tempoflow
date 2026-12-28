---
name: review
description: Review current changes or the complete clean TempoFlow repository for engineering defects without modifying files.
disable-model-invocation: true
---
Perform a complete engineering review of TempoFlow without modifying files.

Determine the scope first:

1. If the working tree contains staged, unstaged, or untracked changes, review only those changes and their impact on surrounding code.
2. If the working tree is clean, review the complete repository.

Use `git status --short`, `git diff`, and `git diff --cached` to determine changed tracked files. Read the complete contents of relevant untracked files because Git diff does not include them.

Apply all repository and matching path-specific Copilot instructions. Review correctness, regressions, architecture, maintainability, C++17 and JUCE usage, real-time safety, host timing, thread safety, lifetime and ownership, numeric boundaries, preset compatibility, error handling, tests, documentation, licensing, and build reproducibility.

Explicitly verify that the declared compiler generation, architecture, Windows SDK, CMake requirements, dependency versions, presets, documentation, CI, and security workflows agree. Check that every documented invariant has automated positive and negative coverage where practical, including all reference presets. Distinguish advisory configuration, such as editor recommendations, from enforced setup; report a defect only when behavior or documentation claims a guarantee that does not exist.

Run safe read-only checks and relevant Debug and Release builds or tests when available. Do not modify files. Do not infer a defect from a configuration convention without confirming the tool's documented behavior.

### Security checks for Phase 0 and later reviews

Within the review scope, check preset and host state size limits, numeric bounds, ownership, failure atomicity and audio-thread safety against negative tests and available sanitizer results. Separate JUCE advisories from first-party findings. Reassess storage, imports, caching and authentication if browser or network functionality enters scope.

Check workflow permissions, isolation of untrusted changes from secrets and publishing, external action SHA pins, dependency provenance, and artifact verification within scope. Record evidence and unavailable checks separately. Never include secret values or sensitive reproduction details in reports. Follow SECURITY.md for private disclosure.

For release readiness, apply the following rule. Before creating the first release (including a draft or pre-release), verify that [Phase 0 issue #77](https://github.com/jfheinrich-eu/tempoflow/issues/77) is closed with explicit maintainer approval for the exact source commit and installer SHA-256. Missing evidence, unresolved security blockers or a changed candidate block release creation. Repeat affected checks and renew approval after changes. A partial review cannot establish readiness.

Report only actionable findings, ordered by severity: P0 release-blocking or destructive; P1 high-impact correctness, real-time, compatibility, or security defect; P2 material maintainability, test, or reliability issue; P3 low-impact improvement.

For each finding, provide a concise title, exact file and line, evidence, impact, and recommended correction. Then list open questions, checks performed, checks not performed, and a short conclusion. If no findings exist, say so explicitly and identify residual test gaps.
