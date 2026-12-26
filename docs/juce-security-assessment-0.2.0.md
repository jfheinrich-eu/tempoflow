# JUCE dependency assessment for VST3 0.2.0

Review date: 2026-12-26. Issue #5. This is a static reachability and
upstream review, not a fresh dependency-wide CodeQL build, proof of
exploitability, or blanket approval of graphics.

## Versions and evidence

- Current pin: JUCE 9.0.2,
  `72782788ce18c2d4d760b28e0921d6ffc6431102` in
  [CMakeLists.txt](../CMakeLists.txt).
- Candidate official [JUCE 9.0.7 release](https://github.com/juce-framework/JUCE/releases/tag/9.0.7),
  published 2026-12-07; resolved tag commit
  `ae9ad0d7bc5f7a96d11c69b23c1560132aadb99a`.
  Release notes describe hardening malformed GIF/SVG/audio, VST host
  and plug-in input, symlink extraction, large allocation sizes and
  dashed-line rendering. Compare is 359 commits ahead; it is not a
  zero-risk replacement.
- GitHub API reported no open alerts on current TempoFlow main and
  34 historical closed dependency alerts. Their closure followed the
  extraction scope correction, not an upstream source fix. Never use
  that status to claim dependency vulnerabilities resolved.

## Historical findings grouped by input boundary

All alerts #1–#30 use the integer-multiplication-before-widening query.
The risk is incorrect size/offset calculations (CWE-190 with possible
out-of-bounds impact), not proof all locations are exploitable. The pinned
and candidate SBOMs were inspected; their versions do not prove a specific
alert fixed. The following groups cover every historical alert.

| Alerts | Component / version 9.0.2 -> 9.0.7 | Exposure and disposition |
| --- | --- | --- |
| 1 | zlib 1.3.2 -> 1.3.2 | Archive/decompression not needed for plain JSON preset input; no user ZIP import. Verify no archive path introduced. |
| 2 | jpeglib 10.0 -> 10.0 | No external image decode in headless processor; do not allow importing artwork in new UI. |
| 3–6, 8–21 | LunaSVG bundled stb truetype/image/image-write | Font and image dimension/stride paths. New editor must not ingest external fonts, bitmap images or SVG from presets or drag/drop. Built-in artwork only or bounded code-drawn assets. |
| 7, 24–30 | HarfBuzz 14.2.1 -> 15.0.0 | Text shaping becomes reachable with GUI, including user preset names even without custom font import. Relevant hardening/update candidate; do not claim specific historic lines fixed without reassessment. Bound text size and use platform or bundled trusted fonts, test unusual Unicode. |
| 22–23 | LunaSVG 3.5.0 -> 3.5.0; plutovg surface | SVG path and surface size arithmetic. Candidate release has additional LunaSVG hardening but same SBOM version; no untrusted SVG/images or external references. Prefer bounded vector primitives. |
| 31 | `juce_EdgeTable.cpp`, alloca-in-loop (CWE-770) | Reachable in graphics rasterization, even when drawn shapes are code-owned; host resizing/DPI can influence bounds. Checked the actual 9.0.7 tagged source: both the stack allocation on remapping and the dynamic mask stack allocation remain. Must not treat 9.0.7 as a fix. Bound dimensions and path complexity, cap DPI-derived backing dimensions, test extreme size/scale. Validate reachability and risk before enabling editor; track upstream fix if required. |
| 32 | `juce_InterprocessConnection.cpp` lifetime | No project use; do not introduce IPC/native bridge without separate review. |
| 33 | `juce_SystemStats_windows.cpp` pointer arithmetic | Previous review noted byte pointer offset was intentional; no new API use. Reassess on dependency update. |
| 34 | `juce_Network_windows.cpp` string conversion | No project network operation; keep CURL/web browser disabled. Do not add network or cloud preset uploading. |

Current code uses `juce_audio_processors_headless` and `juce_core`,
no custom editor. Build linkage and actual entry paths are different;
do not infer unreachable code just because the user cannot open an editor.
State and preset JSON remain untrusted. Current first-party checks cap
input to 1 MiB and precheck nesting depth 32, containers and complexity
before JUCE JSON parsing (see [PresetValidator.cpp](../src/preset/PresetValidator.cpp)).
JUCE 9.0.7 also adds upstream JSON nesting protection; defense in depth,
not a reason to remove the project limits. Existing bounded file reads
reject final symbolic links/reparse points; future write paths require
separate traversal, parent-directory and race review.

## Required dependency decision and follow-through

Recommend upgrade to the official 9.0.7 pin in a dedicated change before
expanding host and graphics paths, subject to maintainer approval.
Avoid an unpinned tag or master reference. No version/pin updated here.

1. Re-evaluate the exact resolved upstream release and relevant source
   changes; record SBOM and licenses. Check whether a newer approved release
   resolves EdgeTable and other findings; never patch fetched build files.
2. Update CMake and version documentation consistently; build fresh
   Debug/Release, compare all seven preset round trips, validate VST3 identity,
   state, click audio and both hosts. Re-run first-party and focused
   dependency analysis where available.
3. Before Phase 4, document actual graphics modules and paths, restrict
   trusted assets and dimensions, bound labels/strings, and test malformed
   state, unusual Unicode, resize/DPI extremes and repeated editor lifecycle.
   Review the EdgeTable residual risk against those tests; resolve or have
   maintainer approve a specific, justified mitigation.
4. Maintain #5 open until reachable dependency risks are addressed or
   explicitly scheduled before activation. Never close the old scope
   findings as false positives merely because the scope changed.
5. A new VST3 wrapper version may change MIDI event conversion and host
   timing mapping. Re-check actual 9.0.7 source and host behavior in #54/#61.

Do not put the unverified candidate on the live rig or alter the accepted
0.1.0 installer. Static analysis cannot establish a fix for every historical
location; no new dependency build or host runtime test was performed for
this assessment.
