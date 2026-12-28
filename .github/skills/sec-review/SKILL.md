---
name: sec-review
description: Review current changes or the complete clean TempoFlow repository for security risks without modifying files.
disable-model-invocation: true
---
Perform a security-focused review of TempoFlow without modifying files.

Determine the scope first:

1. If the working tree contains staged, unstaged, or untracked changes, review only those changes and their security impact on surrounding code.
2. If the working tree is clean, review the complete repository.

Use `git status --short`, `git diff`, and `git diff --cached` to determine changed tracked files. Read the complete contents of relevant untracked files because Git diff does not include them.

Apply all repository and matching path-specific Copilot instructions. Build a concise threat model covering malicious presets, untrusted paths, dependency and build-chain compromise, memory corruption, integer overflow, denial of service, unsafe state transfer, audio-thread failure, secrets, workflow permissions, artifact integrity, and license or provenance risks.

Run safe read-only checks when available. Do not modify files or expose secrets.

### Security checks for Phase 0 and later reviews

Within the review scope, check preset and host state size limits, numeric bounds, ownership, failure atomicity and audio-thread safety against negative tests and available sanitizer results. Separate JUCE advisories from first-party findings. Reassess storage, imports, caching and authentication if browser or network functionality enters scope.

Check workflow permissions, isolation of untrusted changes from secrets and publishing, external action SHA pins, dependency provenance, and artifact verification within scope. Record evidence and unavailable checks separately. Never include secret values or sensitive reproduction details in reports. Follow SECURITY.md for private disclosure.

For release readiness, apply the following rule. Before creating the first release (including a draft or pre-release), verify that [Phase 0 issue #77](https://github.com/jfheinrich-eu/tempoflow/issues/77) is closed with explicit maintainer approval for the exact source commit and installer SHA-256. Missing evidence, unresolved security blockers or a changed candidate block release creation. Repeat affected checks and renew approval after changes. A partial review cannot establish readiness.

Report actionable findings by P0 through P3 severity. Include exact file and line, attack or failure scenario, impact, relevant CWE when applicable, and concrete remediation. Then list trust boundaries, checks performed, checks not performed, and residual risks. If no findings exist, say so explicitly and identify untested attack surfaces.
