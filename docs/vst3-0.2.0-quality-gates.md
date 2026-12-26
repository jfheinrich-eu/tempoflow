# VST3 0.2.0 engineering and acceptance gates

Status: Phase 0 specification; targets below are acceptance requirements,
not measured results. Scope: Windows x64, Cubase Elements 15 and Element.
Record exact host builds, OS, CPU, interface/driver, plug-in commit, binary
hash, sample rate and buffer size for every manual or performance report.
macOS Universal builds remain in CI; macOS host support is not claimed.

## Authority and compatibility

| Mode | Tempo, meter and transport authority | Behavior |
| --- | --- | --- |
| Host | DAW/host | Use valid process context; no independent free-running fallback or change to host transport. |
| Internal | TempoFlow instance | Explicit user selection; advance from audio samples while processed; document stopped/suspended host behavior. |

Do not infer missing playhead fields. Test seek, loop, start, stop, session
restore, tempo and meter changes, and block boundaries. Define how to handle
negative project positions and host discontinuities in Phase 1. The accepted
0.1.0 implementation rejects negative positions. Do not silently change that
contract or assume Element supplies every required field.

Preserve plug-in manufacturer/code `Jfhe`/`Tflo`, bundle ID
`eu.jfheinrich.tempoflow`, VST3 class identity, released state and Preset
Format 1.0. Keep all seven reference presets unchanged. Specifying parameter
IDs, ownership, upgrades and user-preset directories belongs to #58 before
implementation. Host state wins in Host mode; do not overwrite host tempo
when loading a musical preset. UI, MIDI and presets must observe the same
state, not implement three independent clocks.

## Quantitative acceptance matrix

| Gate | Test and acceptance threshold |
| --- | --- |
| Scheduler | Independent reference grid; every expected event once, correct beat/subdivision/role, sample offset within one sample of the reference (round up to first sample at/after ideal position); no cumulative drift. |
| Long-run | At least 60 minutes per host at 65 BPM Standard 4/4, with recorded click/event counts and offsets. Zero missing/duplicate scheduled events under valid timing. Invalid host blocks recorded separately, must yield silence; investigate unexplained gaps. |
| Matrix | 44.1/48/96 kHz; 32/64/128/256/512/1024 sample buffers where device/host supports them; minimum, maximum and fractional tempo; 4/4, 3/4, 6/8, 12/8 and supported irregular meter; triplet on/off, mute, grouping and seven fixtures. Unsupported combinations explicitly reported. |
| Real-time | Audio processing: no heap allocation/free, locks, I/O, logging, UI or waits; bounded work and explicit overflow behavior. Audit call graph and test with RT-safe counter/harness; no debug messages in callback. Test malformed/extreme host timing for finite results and termination. |
| CPU | Record callback duration distribution in an isolated Release harness, then actual host under representative load. Proposed reference target: p99 < 25% of block time and no measured callback > block time under the declared test conditions; zero audible dropouts. Report hardware, load and measurement overhead; no universal CPU claim. |
| State | Every reference preset round-trips; pre-existing 0.1.0 native presets and project state restore; malformed/import failure leaves active state unchanged; isolated state and commands with at least two instances. |
| MIDI commands | +5/-5 BPM (internal range 20–300), previous/next, start/stop; configured input only, one command per press, none on release or unrelated input. Both actual hosts and FCB1010 routing tested; host commands use host mapping, not plug-in-owned DAW transport. |
| Beat output | Capture actual receiver events; expected count, channel/type/value and sample offsets; zero duplicates/stuck notes or feedback. Document host routing restrictions. |
| MIDI Clock | Separate from beats: 24 pulses per quarter (32 Hz at 80 quarter BPM), FA/FB/FC transport as supported. Verify exact tick count, transport, meter independence and no feedback. For any native real-time path, proposed p99 absolute inter-tick error <= 1 ms at 80/120 BPM and mean rate error <= 0.1% over 10 min, measured at receiver on reference system; no sample-accuracy claim for OS output. Host-only clock is documented as such, not claimed as TempoFlow-generated. |
| UI | Same authoritative state as audible output. Test 100/125/150/200% DPI, resize/reopen, keyboard navigation, focus, readable text and accessibility labels; no clipped or misleading controls. Target WCAG 4.5:1 normal text contrast. Test in both hosts. |
| Security | No unresolved critical/high first-party or reachable dependency issue prior to release; evidence-based exception only with explicit maintainer approval. See [dependency assessment](juce-security-assessment-0.2.0.md). |
| Packaging | Debug/Release, all CTest, lint, CodeQL, coverage, signed-off commits, VST3 Validator; reproducible factory presets, license notices, checksummed installer and clean install/uninstall. Test distinct from available native host session tests. |

Performance targets are reference-system qualification thresholds, not promises
for all machines. Phase 1 establishes the measurement harness and actual host
capabilities. Phase 5 must establish clock feasibility; the pinned wrapper
does not convert F8/FA/FB/FC to ordinary VST3 output events. If exact delivery
is unsupported, propose a host-clock arrangement or separate native bridge
and obtain explicit scope approval rather than simulate a successful test.

## Dependency and implementation order

1. Reconcile baseline (#53); establish gates (#52) and reassess JUCE (#5).
2. Investigate intermittent omissions (#45), now blocking 0.2.0. Measure
   host timing contract (#54) and fix the integer-boundary defect (#67) before adding internal timing (#55).
3. Specify state and parameter IDs (#58) before wiring MIDI (#56) or
   writing user state (#57). Separate host and internal commands.
4. Review graphics reachability and dependency candidate before editor
   work (#59, #60). Resolve #5 or document a maintainer-approved mitigation
   before those paths become reachable.
5. Establish actual MIDI clock/output routing (#61) before #62.
6. Qualify in both hosts (#63) before explicit release approval.
7. Update technical documentation in each PR and review the complete
   handbook (#64–#66) against actual release source; final handbook
   qualification may follow initial feature release.

Issue #48 count-in remains a post-MVP feasibility decision, not a feature-release
commitment. #44 is a behavior-preserving maintenance change, separately
reviewed. Never modify the installed rig during development or publish a
tag/release without separate approval.

## Developer navigation starting points (0.1.0 baseline)

| Responsibility | Actual source entry points |
| --- | --- |
| Host integration | [PluginProcessor.cpp](../src/plugin/PluginProcessor.cpp): `createPluginFilter`, `TempoFlowAudioProcessor::prepareToPlay`, `processBlock`, `readHostTiming` |
| Timing | [BeatScheduler.cpp](../src/timing/BeatScheduler.cpp): `BeatScheduler::schedule`, `reset`, bounded schedule and sample-offset conversion |
| Rendering | [ClickEngine.cpp](../src/audio/ClickEngine.cpp): `SyntheticClickEngine::trigger`, `triggerTripletSubdivision`, `render`, `renderVoice` |
| Snapshot handoff | [PluginPresetState.cpp](../src/plugin/PluginPresetState.cpp): `makeRealtimePresetState`, `PluginPresetStateExchange::publish`, `consumeIfChanged` |
| Persistence | [PluginProcessor.cpp](../src/plugin/PluginProcessor.cpp): `getStateInformation`, `setStateInformation`, `applyPresetJson`, `loadPresetFile` |
| Preset parsing | [PresetFileIO.cpp](../src/preset/PresetFileIO.cpp), [PresetValidator.cpp](../src/preset/PresetValidator.cpp), [PresetRuntimeModel.cpp](../src/preset/PresetRuntimeModel.cpp): bounded reads, schema validation, typed conversion |
| Verification | [CMakeLists.txt](../CMakeLists.txt), [CMakePresets.json](../CMakePresets.json), [tests](../tests), [build guide](building-vst3.md) |

The developer handbook will document actual new symbols, dependencies,
thread boundaries, API versions and sequence diagrams as implementation
lands. Each PR must keep its relevant navigation and test links accurate.
