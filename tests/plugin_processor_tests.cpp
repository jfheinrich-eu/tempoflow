#include "plugin/PluginProcessor.h"
#include "preset/PresetFileIO.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <string_view>
#include <type_traits>
#include <vector>

namespace
{
constexpr double testSampleRate = 48'000.0;
constexpr double testBpm = 120.0;
constexpr int testBlockSize = 64;
constexpr double secondsPerMinute = 60.0;
constexpr double quarterNotesPerWholeNote = 4.0;
constexpr float minimumAudiblePeak = 0.1F;
constexpr float invalidRenderMagnitude = -1.0F;

const juce::String statePreset = R"json(
{
  "schema": "tempoflow-preset",
  "schemaVersion": "1.0.0",
  "metadata": { "name": "State Test" },
  "tempo": { "bpm": 120 },
  "meter": { "numerator": 4, "denominator": 4, "grouping": [1, 1, 1, 1] },
  "subdivision": { "mode": "none", "partsPerBeat": 1 },
  "pattern": {
    "beats": [
      { "beat": 1, "click": "mute" },
      { "beat": 2, "click": "wood" },
      { "beat": 3, "click": "high" },
      { "beat": 4, "click": "low" }
    ]
  },
  "sound": { "soundSet": "default", "volume": 0.25 },
  "playback": { "mode": "host" },
  "futureOptional": { "preserved": true }
}
)json";

bool expect(bool condition, std::string_view message)
{
    if (condition)
        return true;

    std::cerr << message << '\n';
    return false;
}

class TestPlayHead final : public juce::AudioPlayHead
{
  public:
    juce::Optional<PositionInfo> getPosition() const override
    {
        return position;
    }

    PositionInfo position;
};

void setPlayingPosition(TestPlayHead &playHead, double ppqPosition, std::int64_t samplePosition, int numerator = 4,
                        int denominator = 4, double ppqPositionOfLastBarStart = 0.0)
{
    playHead.position.setIsPlaying(true);
    playHead.position.setBpm(testBpm);
    playHead.position.setTimeSignature(juce::AudioPlayHead::TimeSignature{numerator, denominator});
    playHead.position.setPpqPosition(ppqPosition);
    playHead.position.setPpqPositionOfLastBarStart(ppqPositionOfLastBarStart);
    playHead.position.setTimeInSamples(samplePosition);
}

juce::String getSerializedState(tempoflow::plugin::TempoFlowAudioProcessor &processor)
{
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    if (state.getSize() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
        return {};

    return juce::String::fromUTF8(static_cast<const char *>(state.getData()), static_cast<int>(state.getSize()));
}

juce::String makeGroupingPreset(int numerator, int denominator, std::initializer_list<int> grouping,
                                std::initializer_list<const char *> clicks)
{
    juce::String json;
    json << R"json({
  "schema": "tempoflow-preset",
  "schemaVersion": "1.0.0",
  "metadata": { "name": "Grouping Test" },
  "tempo": { "bpm": 120 },
  "meter": { "numerator": )json"
         << numerator << R"json(, "denominator": )json" << denominator << R"json(, "grouping": [)json";

    auto groupIndex = std::size_t{0};
    for (const auto groupSize : grouping)
    {
        if (groupIndex++ > 0)
            json << ", ";
        json << groupSize;
    }

    json << R"json(] },
  "subdivision": { "mode": "none", "partsPerBeat": 1 },
  "pattern": { "beats": [)json";

    auto beatNumber = 1;
    for (const auto *click : clicks)
    {
        if (beatNumber > 1)
            json << ", ";
        json << R"json({ "beat": )json" << beatNumber << R"json(, "click": ")json" << click << R"json(" })json";
        ++beatNumber;
    }

    json << R"json(] },
  "sound": { "soundSet": "default", "volume": 1.0 },
  "playback": { "mode": "host" }
})json";
    return json;
}

float renderPresetBeat(const juce::String &presetJson, int beatNumber, int hostNumerator = 4, int hostDenominator = 4,
                       int barIndex = 0)
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    const auto result = processor.applyPresetJson(presetJson);
    if (!result.isValid())
        return invalidRenderMagnitude;

    TestPlayHead playHead;
    constexpr auto sampleRate = testSampleRate;
    constexpr auto sampleCount = testBlockSize;
    constexpr auto samplesPerPpq = secondsPerMinute * sampleRate / testBpm;
    const auto beatLengthPpq = quarterNotesPerWholeNote / static_cast<double>(hostDenominator);
    const auto barLengthPpq = static_cast<double>(hostNumerator) * beatLengthPpq;
    const auto barStartPpq = static_cast<double>(barIndex) * barLengthPpq;
    const auto ppqPosition = barStartPpq + (static_cast<double>(beatNumber - 1) * beatLengthPpq);
    setPlayingPosition(playHead, ppqPosition, static_cast<std::int64_t>(std::llround(ppqPosition * samplesPerPpq)),
                       hostNumerator, hostDenominator, barStartPpq);

    processor.setPlayHead(&playHead);
    processor.setRateAndBufferSizeDetails(sampleRate, sampleCount);
    processor.prepareToPlay(sampleRate, sampleCount);

    juce::AudioBuffer<float> audio(1, sampleCount);
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    processor.releaseResources();
    return audio.getMagnitude(0, sampleCount);
}

bool testIdentityAndCapabilities()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    bool passed = true;

    passed &= expect(processor.getName() == "TempoFlow", "Unexpected plug-in name");
    passed &= expect(!processor.acceptsMidi(), "The scaffold must not accept MIDI");
    passed &= expect(!processor.producesMidi(), "The scaffold must not produce MIDI");
    passed &= expect(!processor.isMidiEffect(), "The scaffold must not be a MIDI effect");
    passed &= expect(!processor.hasEditor(), "The scaffold must not expose a custom editor");
    passed &= expect(processor.createEditor() == nullptr, "The scaffold editor must be null");
    passed &= expect(processor.getNumPrograms() == 1, "The scaffold must expose one factory program");
    passed &= expect(processor.getProgramName(0) == "Default", "The factory program must have a stable non-empty name");
    passed &= expect(processor.getTailLengthSeconds() == tempoflow::audio::SyntheticClickEngine::maximumTailSeconds,
                     "The plug-in must report the synthetic click tail");
    return passed;
}

bool testBusLayout()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    bool passed = true;

    passed &= expect(processor.getTotalNumInputChannels() == 0, "The scaffold must have no input channels");
    passed &= expect(processor.getTotalNumOutputChannels() == 1, "The scaffold must have one output channel");

    juce::AudioProcessor::BusesLayout monoOutput;
    monoOutput.outputBuses.add(juce::AudioChannelSet::mono());
    passed &= expect(processor.isBusesLayoutSupported(monoOutput), "A mono output must be supported");

    juce::AudioProcessor::BusesLayout stereoOutput;
    stereoOutput.outputBuses.add(juce::AudioChannelSet::stereo());
    passed &= expect(!processor.isBusesLayoutSupported(stereoOutput), "A stereo output must be rejected");

    juce::AudioProcessor::BusesLayout monoInputAndOutput;
    monoInputAndOutput.inputBuses.add(juce::AudioChannelSet::mono());
    monoInputAndOutput.outputBuses.add(juce::AudioChannelSet::mono());
    passed &= expect(!processor.isBusesLayoutSupported(monoInputAndOutput), "An input bus must be rejected");
    return passed;
}

bool testSilentProcessing()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    constexpr int sampleCount = testBlockSize;

    constexpr auto sampleRate = testSampleRate;
    processor.prepareToPlay(sampleRate, sampleCount);

    std::array<float, sampleCount> inputSamples{};
    inputSamples.fill(0.5F);

    juce::AudioBuffer<float> audio(1, sampleCount);
    audio.copyFrom(0, 0, inputSamples.data(), sampleCount);

    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, static_cast<juce::uint8>(100)), 0);
    processor.processBlock(audio, midi);
    processor.releaseResources();

    return expect(audio.getMagnitude(0, sampleCount) == 0.0F, "The scaffold must output silence") &&
           expect(midi.isEmpty(), "The scaffold must not pass MIDI through");
}

bool testScheduledClickStartsAtTheExactSample()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    TestPlayHead playHead;
    constexpr auto sampleRate = testSampleRate;
    constexpr auto sampleCount = testBlockSize;
    constexpr auto clickOffset = 32;
    constexpr auto ppqPerSample = testBpm / (secondsPerMinute * sampleRate);
    setPlayingPosition(playHead, 1.0 - (clickOffset * ppqPerSample), 1'000);

    processor.setPlayHead(&playHead);
    processor.setRateAndBufferSizeDetails(sampleRate, sampleCount);
    processor.prepareToPlay(sampleRate, sampleCount);

    juce::AudioBuffer<float> audio(1, sampleCount);
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    processor.releaseResources();

    const auto *samples = audio.getReadPointer(0);
    const auto silentBeforeClick =
        std::all_of(samples, samples + clickOffset, [](float sample) { return sample == 0.0F; });

    return expect(silentBeforeClick, "Audio before the scheduled click must remain silent") &&
           expect(std::abs(samples[clickOffset]) > minimumAudiblePeak,
                  "The click must start at its scheduled sample offset");
}

bool testStoppedTransportClearsClickTail()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    TestPlayHead playHead;
    constexpr auto sampleRate = testSampleRate;
    constexpr auto sampleCount = testBlockSize;
    setPlayingPosition(playHead, 0.0, 0);

    processor.setPlayHead(&playHead);
    processor.setRateAndBufferSizeDetails(sampleRate, sampleCount);
    processor.prepareToPlay(sampleRate, sampleCount);

    juce::AudioBuffer<float> playingAudio(1, sampleCount);
    juce::MidiBuffer midi;
    processor.processBlock(playingAudio, midi);

    playHead.position.setIsPlaying(false);
    playHead.position.setPpqPosition(sampleCount * testBpm / (secondsPerMinute * sampleRate));
    playHead.position.setTimeInSamples(sampleCount);
    juce::AudioBuffer<float> stoppedAudio(1, sampleCount);
    processor.processBlock(stoppedAudio, midi);
    processor.releaseResources();

    return expect(playingAudio.getMagnitude(0, sampleCount) > minimumAudiblePeak,
                  "Playing transport must produce a click") &&
           expect(stoppedAudio.getMagnitude(0, sampleCount) == 0.0F, "Stopped transport must clear click tails");
}

bool testNegativeHostTimingIsRejected()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    TestPlayHead playHead;
    constexpr auto sampleRate = testSampleRate;
    constexpr auto sampleCount = testBlockSize;
    setPlayingPosition(playHead, -1.0, -32, 4, 4, -1.0);

    processor.setPlayHead(&playHead);
    processor.setRateAndBufferSizeDetails(sampleRate, sampleCount);
    processor.prepareToPlay(sampleRate, sampleCount);

    juce::AudioBuffer<float> audio(1, sampleCount);
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    processor.releaseResources();

    return expect(audio.getMagnitude(0, sampleCount) == 0.0F,
                  "Negative host timing must reject scheduling and remain silent");
}

auto testExtremeHostTimingClearsClickTail() -> bool
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    TestPlayHead playHead;
    constexpr auto sampleRate = testSampleRate;
    constexpr auto sampleCount = testBlockSize;
    const auto exclusiveUpperBound = std::ldexp(1.0, std::numeric_limits<std::int64_t>::digits);
    setPlayingPosition(playHead, 0.0, 0);

    processor.setPlayHead(&playHead);
    processor.setRateAndBufferSizeDetails(sampleRate, sampleCount);
    processor.prepareToPlay(sampleRate, sampleCount);

    juce::AudioBuffer<float> playingAudio(1, sampleCount);
    juce::MidiBuffer midi;
    processor.processBlock(playingAudio, midi);

    setPlayingPosition(playHead, exclusiveUpperBound, sampleCount);
    juce::AudioBuffer<float> rejectedAudio(1, sampleCount);
    processor.processBlock(rejectedAudio, midi);

    setPlayingPosition(playHead, 0.0, 2 * static_cast<std::int64_t>(sampleCount));
    juce::AudioBuffer<float> recoveredAudio(1, sampleCount);
    processor.processBlock(recoveredAudio, midi);
    processor.releaseResources();

    return expect(playingAudio.getMagnitude(0, sampleCount) > minimumAudiblePeak,
                  "The initial valid beat must be audible") &&
           expect(rejectedAudio.getMagnitude(0, sampleCount) == 0.0F,
                  "Out-of-range host timing must reject scheduling and clear click tails") &&
           expect(recoveredAudio.getMagnitude(0, sampleCount) > minimumAudiblePeak,
                  "Valid timing after extreme PPQ must render a new click");
}

bool testSchedulerOverflowProducesSilence()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    TestPlayHead playHead;
    constexpr auto sampleRate = 100.0;
    constexpr auto sampleCount = 1'000;
    setPlayingPosition(playHead, 0.0, 0);
    playHead.position.setBpm(300.0);
    playHead.position.setTimeSignature(juce::AudioPlayHead::TimeSignature{4, 16});

    processor.setPlayHead(&playHead);
    processor.setRateAndBufferSizeDetails(sampleRate, sampleCount);
    processor.prepareToPlay(sampleRate, sampleCount);

    juce::AudioBuffer<float> audio(1, sampleCount);
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    processor.releaseResources();

    return expect(audio.getMagnitude(0, sampleCount) == 0.0F,
                  "A block that exceeds the scheduler capacity must remain silent");
}

bool testPresetPatternAndMasterVolumeAreApplied()
{
    const auto mutedMagnitude = renderPresetBeat(statePreset, 1);
    const auto quarterVolumeMagnitude = renderPresetBeat(statePreset, 2);
    const auto fullVolumeMagnitude = renderPresetBeat(statePreset.replace("\"volume\": 0.25", "\"volume\": 1.0"), 2);

    return expect(mutedMagnitude == 0.0F, "A preset mute role must produce silence") &&
           expect(quarterVolumeMagnitude > 0.0F, "An audible preset role must produce audio") &&
           expect(fullVolumeMagnitude > quarterVolumeMagnitude, "Master volume must change the rendered level") &&
           expect(std::abs(quarterVolumeMagnitude - (fullVolumeMagnitude * 0.25F)) < 0.0001F,
                  "Master volume must scale the rendered level linearly");
}

bool testTripletsUseNormalClicksAndMutedBeatsStaySilent()
{
    const auto tripletPreset =
        makeGroupingPreset(4, 4, {1, 1, 1, 1}, {"normal", "mute", "normal", "normal"})
            .replace("\"mode\": \"none\", \"partsPerBeat\": 1", "\"mode\": \"triplet\", \"partsPerBeat\": 3");
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    if (!processor.applyPresetJson(tripletPreset).isValid())
        return expect(false, "The triplet test preset must be valid");

    TestPlayHead playHead;
    constexpr auto sampleRate = testSampleRate;
    constexpr auto sampleCount = 48'000;
    setPlayingPosition(playHead, 0.0, 0);

    processor.setPlayHead(&playHead);
    processor.setRateAndBufferSizeDetails(sampleRate, sampleCount);
    processor.prepareToPlay(sampleRate, sampleCount);

    juce::AudioBuffer<float> audio(1, sampleCount);
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    processor.releaseResources();

    const auto *samples = audio.getReadPointer(0);
    constexpr auto beatStart = 0;
    constexpr auto firstTriplet = 8'000;
    constexpr auto secondTriplet = 16'000;
    constexpr auto mutedBeat = 24'000;
    constexpr auto mutedFirstTriplet = 32'000;
    constexpr auto mutedSecondTriplet = 40'000;
    constexpr float expectedTripletAttack = 0.22F;
    constexpr float tripletAmplitudeTolerance = 0.001F;

    return expect(samples[beatStart] > 0.7F, "Grouping must retain the main beat's automatic accent") &&
           expect(std::abs(samples[firstTriplet] - expectedTripletAttack) < tripletAmplitudeTolerance &&
                      std::abs(samples[secondTriplet] - expectedTripletAttack) < tripletAmplitudeTolerance,
                  "Triplet subdivisions must use the dedicated quieter click") &&
           expect(samples[mutedBeat] == 0.0F && samples[mutedFirstTriplet] == 0.0F &&
                      samples[mutedSecondTriplet] == 0.0F,
                  "A muted beat must suppress its main pulse and both triplet subdivisions");
}

bool testSupportedGroupingPatternsPromoteNeutralGroupStarts()
{
    const auto simple = makeGroupingPreset(4, 4, {1, 1, 1, 1}, {"normal", "normal", "normal", "normal"});
    const auto compound =
        makeGroupingPreset(6, 8, {3, 3}, {"normal", "normal", "normal", "normal", "normal", "normal"});
    const auto odd = makeGroupingPreset(5, 4, {3, 2}, {"normal", "normal", "normal", "normal", "normal"});
    const auto compoundTwelve = makeGroupingPreset(12, 8, {3, 3, 3, 3},
                                                   {"normal", "normal", "normal", "normal", "normal", "normal",
                                                    "normal", "normal", "normal", "normal", "normal", "normal"});

    const auto simpleNormal = renderPresetBeat(simple, 2, 4, 4);
    const auto compoundNormal = renderPresetBeat(compound, 2, 6, 8);
    const auto oddNormal = renderPresetBeat(odd, 2, 5, 4);
    const auto compoundTwelveNormal = renderPresetBeat(compoundTwelve, 2, 12, 8);

    bool passed = expect(renderPresetBeat(simple, 1, 4, 4) > simpleNormal,
                         "An all-singleton 4/4 grouping must promote only beat 1") &&
                  expect(renderPresetBeat(simple, 3, 4, 4) == simpleNormal,
                         "An all-singleton 4/4 grouping must leave later beats normal") &&
                  expect(renderPresetBeat(compound, 1, 6, 8) > compoundNormal &&
                             renderPresetBeat(compound, 4, 6, 8) > compoundNormal,
                         "A 3+3 grouping must promote beats 1 and 4") &&
                  expect(renderPresetBeat(odd, 1, 5, 4) > oddNormal && renderPresetBeat(odd, 4, 5, 4) > oddNormal,
                         "A 3+2 grouping must promote beats 1 and 4");

    for (const auto accentBeat : {1, 4, 7, 10})
    {
        passed &= expect(renderPresetBeat(compoundTwelve, accentBeat, 12, 8) > compoundTwelveNormal,
                         "A 3+3+3+3 grouping must promote every group start");
    }

    return passed;
}

bool testExplicitRolesOverrideGroupingPromotion()
{
    const auto explicitRoles = makeGroupingPreset(
        12, 8, {3, 3, 3, 3},
        {"accent", "high", "normal", "high", "low", "normal", "low", "wood", "normal", "wood", "normal", "normal"});
    const auto mutedBoundary =
        makeGroupingPreset(6, 8, {3, 3}, {"accent", "normal", "normal", "mute", "normal", "normal"});

    return expect(renderPresetBeat(explicitRoles, 4, 12, 8) == renderPresetBeat(explicitRoles, 2, 12, 8),
                  "Grouping must preserve an explicit high role") &&
           expect(renderPresetBeat(explicitRoles, 7, 12, 8) == renderPresetBeat(explicitRoles, 5, 12, 8),
                  "Grouping must preserve an explicit low role") &&
           expect(renderPresetBeat(explicitRoles, 10, 12, 8) == renderPresetBeat(explicitRoles, 8, 12, 8),
                  "Grouping must preserve an explicit wood role") &&
           expect(renderPresetBeat(mutedBoundary, 4, 6, 8) == 0.0F,
                  "Grouping must never turn a muted group start into an audible click");
}

bool testHostMeterMismatchDisablesGroupingPromotion()
{
    const auto preset = makeGroupingPreset(6, 8, {3, 3}, {"normal", "normal", "normal", "normal", "normal", "normal"});
    const auto matchedBoundary = renderPresetBeat(preset, 4, 6, 8);
    const auto mismatchedBoundary = renderPresetBeat(preset, 4, 4, 4);
    const auto mismatchedNormal = renderPresetBeat(preset, 2, 4, 4);

    return expect(matchedBoundary > mismatchedBoundary, "A matching host meter must apply grouping promotion") &&
           expect(mismatchedBoundary == mismatchedNormal,
                  "A mismatched host meter must retain the explicit normal role");
}

bool testGroupingResetsAtTheNextBarBoundary()
{
    const auto preset = makeGroupingPreset(4, 4, {1, 1, 1, 1}, {"normal", "mute", "mute", "mute"});
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    if (!processor.applyPresetJson(preset).isValid())
        return expect(false, "The bar-boundary grouping preset must be applied");

    TestPlayHead playHead;
    constexpr auto sampleRate = 480.0;
    constexpr auto sampleCount = 240;
    setPlayingPosition(playHead, 3.0, 720, 4, 4, 0.0);

    processor.setPlayHead(&playHead);
    processor.setRateAndBufferSizeDetails(sampleRate, sampleCount);
    processor.prepareToPlay(sampleRate, sampleCount);

    juce::AudioBuffer<float> finalBeatAudio(1, sampleCount);
    juce::MidiBuffer midi;
    processor.processBlock(finalBeatAudio, midi);

    setPlayingPosition(playHead, 4.0, 960, 4, 4, 4.0);
    juce::AudioBuffer<float> nextBarAudio(1, sampleCount);
    processor.processBlock(nextBarAudio, midi);
    processor.releaseResources();

    return expect(finalBeatAudio.getMagnitude(0, sampleCount) == 0.0F,
                  "The muted final beat of a bar must remain silent") &&
           expect(nextBarAudio.getMagnitude(0, sampleCount) > 0.0F,
                  "The neutral first beat of the next bar must receive the grouping accent");
}

bool testThreeQuarterMeterWrapsToTheNextBarWithoutSilencing()
{
    tempoflow::plugin::RealtimePresetState state;
    state.ready = true;
    state.beatCount = 3;
    state.meterNumerator = 3;
    state.meterDenominator = 4;
    state.volume = 1.0F;
    state.groupStarts[0] = true;
    state.clicks[0] = tempoflow::audio::ClickType::accent;
    state.clicks[1] = tempoflow::audio::ClickType::normal;
    state.clicks[2] = tempoflow::audio::ClickType::normal;

    return expect(state.clickForBeat(1, 3, 4) == tempoflow::audio::ClickType::accent,
                  "The first beat of a 3/4 pattern must remain accented") &&
           expect(state.clickForBeat(3, 3, 4) == tempoflow::audio::ClickType::normal,
                  "The final beat of a 3/4 pattern must remain audible") &&
           expect(state.clickForBeat(4, 3, 4) == tempoflow::audio::ClickType::accent,
                  "A bar-boundary beat beyond the pattern must wrap to the next bar without silencing");
}

bool testInconsistentRealtimeStateFailsSafelyToSilence()
{
    tempoflow::plugin::RealtimePresetState state;
    state.ready = true;
    state.beatCount = 1;
    state.meterNumerator = 2;
    state.meterDenominator = 4;
    state.volume = 1.0F;
    state.groupStarts[0] = true;
    state.clicks[0] = tempoflow::audio::ClickType::accent;

    return expect(!state.isValid(), "An inconsistent realtime state must be rejected") &&
           expect(state.clickForBeat(1, 2, 4) == tempoflow::audio::ClickType::mute,
                  "An inconsistent realtime state must resolve every beat to silence");
}

bool testRealtimePresetConversionRejectsInvalidRuntimeModels()
{
    const auto parsed = tempoflow::preset::parsePresetJson(statePreset);
    if (!parsed.isValid())
        return expect(false, "The realtime conversion fixture must be valid");

    const auto validPreset = parsed.preset;
    auto emptyPattern = validPreset;
    emptyPattern.pattern.beats.clear();

    auto oversizedPattern = validPreset;
    oversizedPattern.pattern.beats.assign(tempoflow::plugin::RealtimePresetState::maximumBeatCount + 1,
                                          tempoflow::preset::RuntimeBeat{1, tempoflow::preset::ClickType::normal});

    auto mismatchedNumerator = validPreset;
    mismatchedNumerator.meter.numerator = 3;

    auto unsupportedDenominator = validPreset;
    unsupportedDenominator.meter.denominator = 3;

    auto nonFiniteVolume = validPreset;
    nonFiniteVolume.sound.volume = std::numeric_limits<double>::quiet_NaN();

    auto outOfRangeVolume = validPreset;
    outOfRangeVolume.sound.volume = 1.01;

    auto unsupportedSubdivision = validPreset;
    unsupportedSubdivision.subdivision.partsPerBeat = 2;

    auto emptyGrouping = validPreset;
    emptyGrouping.meter.grouping.clear();

    auto nonContiguousBeats = validPreset;
    nonContiguousBeats.pattern.beats[1].beat = 3;

    auto oversizedGroup = validPreset;
    oversizedGroup.meter.grouping = {5};

    auto incompleteGrouping = validPreset;
    incompleteGrouping.meter.grouping = {2};

    auto unknownClick = validPreset;
    unknownClick.pattern.beats[0].click = static_cast<tempoflow::preset::ClickType>(
        std::numeric_limits<std::underlying_type_t<tempoflow::preset::ClickType>>::max());
    const auto stateWithUnknownClick = tempoflow::plugin::makeRealtimePresetState(unknownClick);

    return expect(!tempoflow::plugin::makeRealtimePresetState(emptyPattern).isValid(),
                  "An empty runtime pattern must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(oversizedPattern).isValid(),
                  "A runtime pattern above the realtime capacity must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(mismatchedNumerator).isValid(),
                  "A runtime meter that disagrees with its pattern must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(unsupportedDenominator).isValid(),
                  "An unsupported runtime denominator must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(nonFiniteVolume).isValid(),
                  "A non-finite runtime volume must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(outOfRangeVolume).isValid(),
                  "An out-of-range runtime volume must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(unsupportedSubdivision).isValid(),
                  "An inconsistent runtime subdivision must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(emptyGrouping).isValid(),
                  "An empty runtime grouping must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(nonContiguousBeats).isValid(),
                  "Non-contiguous runtime beats must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(oversizedGroup).isValid(),
                  "A runtime group larger than the remaining measure must be rejected") &&
           expect(!tempoflow::plugin::makeRealtimePresetState(incompleteGrouping).isValid(),
                  "A runtime grouping that does not fill the measure must be rejected") &&
           expect(stateWithUnknownClick.isValid() &&
                      stateWithUnknownClick.clicks[0] == tempoflow::audio::ClickType::mute,
                  "An unknown runtime click type must fail safely to silence");
}

bool testRealtimePresetStateExchangePublishesCompleteGenerations()
{
    tempoflow::plugin::PluginPresetStateExchange exchange;
    tempoflow::plugin::RealtimePresetState consumedState;
    std::uint64_t generation = 0;

    const auto unchangedBeforePublish = !exchange.consumeIfChanged(consumedState, generation);

    tempoflow::plugin::RealtimePresetState firstState;
    firstState.beatCount = 2;
    firstState.meterNumerator = 2;
    firstState.meterDenominator = 4;
    firstState.clicks[0] = tempoflow::audio::ClickType::accent;
    firstState.clicks[1] = tempoflow::audio::ClickType::wood;
    firstState.groupStarts[0] = true;
    firstState.volume = 0.25F;
    firstState.ready = true;
    exchange.publish(firstState);

    const auto consumedFirstGeneration = exchange.consumeIfChanged(consumedState, generation);
    const auto unchangedAfterConsume = !exchange.consumeIfChanged(consumedState, generation);
    const auto firstGeneration = generation;

    tempoflow::plugin::RealtimePresetState secondState;
    secondState.beatCount = 1;
    secondState.meterNumerator = 1;
    secondState.meterDenominator = 4;
    secondState.clicks[0] = tempoflow::audio::ClickType::low;
    secondState.groupStarts[0] = true;
    secondState.volume = 0.75F;
    secondState.ready = true;
    exchange.publish(secondState);
    const auto consumedSecondGeneration = exchange.consumeIfChanged(consumedState, generation);

    return expect(unchangedBeforePublish, "An unpublished state exchange must remain unchanged") &&
           expect(consumedFirstGeneration, "The first published state must be consumed") &&
           expect(firstGeneration > 0, "The first published state must have a generation") &&
           expect(unchangedAfterConsume, "A consumed generation must not be consumed twice") &&
           expect(consumedSecondGeneration && generation > firstGeneration,
                  "A later published state must advance the generation") &&
           expect(consumedState.isValid() && consumedState.beatCount == secondState.beatCount &&
                      consumedState.clicks[0] == tempoflow::audio::ClickType::low &&
                      consumedState.volume == secondState.volume,
                  "The state exchange must publish one complete generation");
}

bool testUndefinedHostBeatRemainsSilent()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    if (!processor.applyPresetJson(statePreset).isValid())
        return expect(false, "The host-meter test preset must be applied");

    TestPlayHead playHead;
    constexpr auto sampleRate = testSampleRate;
    constexpr auto sampleCount = testBlockSize;
    setPlayingPosition(playHead, 2.0, 48'000, 6, 8);

    processor.setPlayHead(&playHead);
    processor.setRateAndBufferSizeDetails(sampleRate, sampleCount);
    processor.prepareToPlay(sampleRate, sampleCount);

    juce::AudioBuffer<float> audio(1, sampleCount);
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    processor.releaseResources();

    return expect(audio.getMagnitude(0, sampleCount) == 0.0F,
                  "Host beats not defined by the preset pattern must remain silent");
}

bool testInvalidPresetLeavesActiveStateUnchanged()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    const auto applied = processor.applyPresetJson(statePreset);
    const auto stateBeforeFailure = getSerializedState(processor);

    const auto invalidResult = processor.applyPresetJson(statePreset.replace("\"volume\": 0.25", "\"volume\": 2.0"));
    const auto stateAfterInvalidPreset = getSerializedState(processor);
    constexpr std::array invalidUtf8{static_cast<char>(0xc3), static_cast<char>(0x28)};
    processor.setStateInformation(invalidUtf8.data(), static_cast<int>(invalidUtf8.size()));
    const auto stateAfterInvalidHostState = getSerializedState(processor);
    const auto errors = processor.getLastPresetErrors();

    return expect(applied.isValid(), "The valid test preset must be applied") &&
           expect(!invalidResult.isValid(), "An invalid preset must be rejected") &&
           expect(stateAfterInvalidPreset == stateBeforeFailure, "An invalid preset must not modify active state") &&
           expect(stateAfterInvalidHostState == stateBeforeFailure,
                  "Invalid host state must not modify active state") &&
           expect(!errors.empty(), "A failed state restoration must retain a diagnostic error");
}

bool testInvalidStatePayloadsAreRejected()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    const auto stateBeforeFailure = getSerializedState(processor);

    constexpr std::array stateWithNullByte{'{', '}', '\0'};
    processor.setStateInformation(stateWithNullByte.data(), static_cast<int>(stateWithNullByte.size()));
    const auto stateAfterNullByte = getSerializedState(processor);

    constexpr std::size_t expectedMaximumStateBytes = 1'048'576;
    std::vector<char> oversizedState(expectedMaximumStateBytes + 1, ' ');
    processor.setStateInformation(oversizedState.data(), static_cast<int>(oversizedState.size()));
    const auto stateAfterOversizedPayload = getSerializedState(processor);
    const auto oversizedErrors = processor.getLastPresetErrors();

    processor.setStateInformation(nullptr, 0);
    const auto stateAfterEmptyPayload = getSerializedState(processor);
    const std::vector<juce::String> expectedSizeDiagnostic{"Plug-in state must contain 1 through 1048576 bytes"};

    return expect(stateAfterNullByte == stateBeforeFailure, "State containing a null byte must be rejected") &&
           expect(stateAfterOversizedPayload == stateBeforeFailure, "Oversized state must be rejected") &&
           expect(stateAfterEmptyPayload == stateBeforeFailure, "Empty state must be rejected") &&
           expect(oversizedErrors == expectedSizeDiagnostic &&
                      processor.getLastPresetErrors() == expectedSizeDiagnostic,
                  "Rejected state must retain the documented size diagnostic");
}

bool testProjectStateRoundTripPreservesPreset()
{
    tempoflow::plugin::TempoFlowAudioProcessor source;
    if (!source.applyPresetJson(statePreset).isValid())
        return expect(false, "The source preset must be applied before state serialization");

    juce::MemoryBlock serializedState;
    source.getStateInformation(serializedState);

    tempoflow::plugin::TempoFlowAudioProcessor restored;
    restored.setStateInformation(serializedState.getData(), static_cast<int>(serializedState.getSize()));

    return expect(getSerializedState(restored) == statePreset,
                  "Project state must preserve the complete preset JSON") &&
           expect(restored.getLastPresetErrors().empty(), "A valid project state must restore without errors") &&
           expect(renderPresetBeat(getSerializedState(restored), 1) == 0.0F,
                  "Restored project state must preserve the preset pattern");
}

bool testFileErrorsIdentifyThePresetAndPreserveState()
{
    tempoflow::plugin::TempoFlowAudioProcessor processor;
    const auto stateBeforeFailure = getSerializedState(processor);
    const auto directory = juce::File::getSpecialLocation(juce::File::tempDirectory)
                               .getNonexistentChildFile("tempoflow-plugin-state", {}, true);
    if (directory.createDirectory().failed())
        return expect(false, "The plug-in state test directory must be created");

    const auto file = directory.getChildFile("invalid.tempoflow");
    const auto invalidPreset = statePreset.replace("\"volume\": 0.25", "\"volume\": 2.0");
    const auto created = file.replaceWithData(invalidPreset.toRawUTF8(), invalidPreset.getNumBytesAsUTF8());
    const auto result = created ? processor.loadPresetFile(file) : tempoflow::preset::RuntimePresetResult{};
    const auto removed = directory.deleteRecursively(false);
    const auto missingResult = removed ? processor.loadPresetFile(file) : tempoflow::preset::RuntimePresetResult{};

    return expect(created, "The invalid preset fixture must be created") &&
           expect(!result.isValid() && !result.errors.empty(), "The invalid preset file must be rejected") &&
           expect(result.errors.front().startsWith(file.getFullPathName() + ": "),
                  "Preset file errors must identify the source file") &&
           expect(getSerializedState(processor) == stateBeforeFailure,
                  "A failed preset file load must preserve active state") &&
           expect(removed, "The plug-in state test directory must be removable") &&
           expect(!missingResult.isValid() && !missingResult.errors.empty(),
                  "A missing preset file must be rejected") &&
           expect(missingResult.errors.front().startsWith(file.getFullPathName() + ": "),
                  "A missing preset file error must identify the source path") &&
           expect(getSerializedState(processor) == stateBeforeFailure,
                  "A missing preset file must preserve active state");
}

bool testAllReferencePresetsLoadIntoTheProcessor()
{
    constexpr std::size_t expectedReferencePresetCount = 7;
    const auto collection = tempoflow::preset::collectPresetFiles({juce::File(TEMPOFLOW_REFERENCE_PRESET_DIR)});
    bool passed = expect(collection.isValid(), "Reference presets must be discovered without file errors") &&
                  expect(collection.files.size() == expectedReferencePresetCount,
                         "All seven reference presets must be discovered");

    tempoflow::plugin::TempoFlowAudioProcessor processor;
    for (const auto &file : collection.files)
    {
        const auto result = processor.loadPresetFile(file);
        passed &= expect(result.isValid(), "Every reference preset must load into the plug-in processor");
    }

    return passed && expect(processor.getLastPresetErrors().empty(),
                            "The final valid reference preset must leave no diagnostic errors");
}
} // namespace

int main()
{
    const bool passed =
        testIdentityAndCapabilities() && testBusLayout() && testSilentProcessing() &&
        testScheduledClickStartsAtTheExactSample() && testStoppedTransportClearsClickTail() &&
        testNegativeHostTimingIsRejected() && testExtremeHostTimingClearsClickTail() &&
        testSchedulerOverflowProducesSilence() && testPresetPatternAndMasterVolumeAreApplied() &&
        testTripletsUseNormalClicksAndMutedBeatsStaySilent() &&
        testSupportedGroupingPatternsPromoteNeutralGroupStarts() && testExplicitRolesOverrideGroupingPromotion() &&
        testHostMeterMismatchDisablesGroupingPromotion() && testGroupingResetsAtTheNextBarBoundary() &&
        testThreeQuarterMeterWrapsToTheNextBarWithoutSilencing() &&
        testInconsistentRealtimeStateFailsSafelyToSilence() &&
        testRealtimePresetConversionRejectsInvalidRuntimeModels() &&
        testRealtimePresetStateExchangePublishesCompleteGenerations() && testUndefinedHostBeatRemainsSilent() &&
        testInvalidPresetLeavesActiveStateUnchanged() && testProjectStateRoundTripPreservesPreset() &&
        testInvalidStatePayloadsAreRejected() && testFileErrorsIdentifyThePresetAndPreserveState() &&
        testAllReferencePresetsLoadIntoTheProcessor();

    if (!passed)
        return 1;

    std::cout << "TempoFlow plug-in processor tests passed\n";
    return 0;
}
