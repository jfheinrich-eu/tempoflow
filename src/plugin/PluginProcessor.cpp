#include "plugin/PluginProcessor.h"

#include <cstring>
#include <optional>

namespace tempoflow::plugin
{
namespace
{
constexpr auto defaultPresetJson = R"json({
  "schema": "tempoflow-preset",
  "schemaVersion": "1.0.0",
  "metadata": { "name": "Default" },
  "tempo": { "bpm": 120 },
  "meter": { "numerator": 4, "denominator": 4, "grouping": [1, 1, 1, 1] },
  "subdivision": { "mode": "none", "partsPerBeat": 1 },
  "pattern": {
    "beats": [
      { "beat": 1, "click": "accent" },
      { "beat": 2, "click": "normal" },
      { "beat": 3, "click": "normal" },
      { "beat": 4, "click": "normal" }
    ]
  },
  "sound": { "soundSet": "default", "volume": 1.0 },
  "playback": { "mode": "host" }
})json";

std::optional<timing::HostTiming> readHostTiming(const juce::AudioPlayHead::PositionInfo &position, double sampleRate,
                                                 int blockSize) noexcept
{
    const auto bpm = position.getBpm();
    const auto timeSignature = position.getTimeSignature();
    const auto ppqPosition = position.getPpqPosition();
    const auto lastBarStart = position.getPpqPositionOfLastBarStart();
    const auto samplePosition = position.getTimeInSamples();

    if (!bpm || !timeSignature || !ppqPosition || !lastBarStart || !samplePosition)
        return std::nullopt;

    const auto bpmValue = *bpm;
    const auto numerator = timeSignature->numerator;
    const auto denominator = timeSignature->denominator;
    const auto ppqValue = *ppqPosition;
    const auto lastBarStartValue = *lastBarStart;
    const auto samplePositionValue = *samplePosition;

    if (!std::isfinite(bpmValue) || bpmValue <= 0.0 || !std::isfinite(ppqValue) || ppqValue < 0.0 ||
        !std::isfinite(lastBarStartValue) || lastBarStartValue < 0.0 || !std::isfinite(samplePositionValue) ||
        samplePositionValue < 0.0 || numerator <= 0 || denominator <= 0 || !std::isfinite(sampleRate) ||
        sampleRate <= 0.0 || blockSize <= 0)
    {
        return std::nullopt;
    }

    return timing::HostTiming{position.getIsPlaying(),
                              bpmValue,
                              numerator,
                              denominator,
                              ppqValue,
                              lastBarStartValue,
                              static_cast<std::int64_t>(samplePositionValue),
                              sampleRate,
                              blockSize};
}

std::vector<juce::String> prefixErrors(const juce::String &prefix, const std::vector<juce::String> &errors)
{
    std::vector<juce::String> prefixedErrors;
    prefixedErrors.reserve(errors.size());
    for (const auto &error : errors)
        prefixedErrors.push_back(prefix + error);

    return prefixedErrors;
}
} // namespace

TempoFlowAudioProcessor::TempoFlowAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::mono(), true))
{
    const auto defaultResult = applyPresetJson(defaultPresetJson);
    jassert(defaultResult.isValid());
}

void TempoFlowAudioProcessor::prepareToPlay(double sampleRate, int)
{
    beatScheduler.reset();
    clickEngine.prepare(sampleRate);
}

void TempoFlowAudioProcessor::releaseResources()
{
    beatScheduler.reset();
    clickEngine.reset();
}

bool TempoFlowAudioProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    return layouts.inputBuses.isEmpty() && layouts.outputBuses.size() == 1 &&
           layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void TempoFlowAudioProcessor::processBlock(juce::AudioBuffer<float> &audio, juce::MidiBuffer &midi)
{
    const juce::ScopedNoDenormals noDenormals;
    audio.clear();
    midi.clear();

    if (presetStateExchange.consumeIfChanged(realtimePresetState, realtimePresetGeneration))
    {
        beatScheduler.reset();
        clickEngine.reset();
    }

    if (!realtimePresetState.isValid())
    {
        beatScheduler.reset();
        clickEngine.reset();
        return;
    }

    const auto *hostPlayHead = getPlayHead();
    const auto position = hostPlayHead != nullptr ? hostPlayHead->getPosition() : std::nullopt;

    if (position)
    {
        if (const auto timing = readHostTiming(*position, getSampleRate(), audio.getNumSamples()))
        {
            const auto schedule = beatScheduler.schedule(*timing, realtimePresetState.subdivisionsPerBeat);
            if (!schedule.hostTimingValid || schedule.beats.overflowed())
            {
                beatScheduler.reset();
                clickEngine.reset();
                return;
            }

            if (schedule.transportDiscontinuity)
                clickEngine.reset();

            auto *output = audio.getWritePointer(0);
            auto renderedSamples = 0;

            for (std::size_t index = 0; index < schedule.beats.size(); ++index)
            {
                const auto &beat = schedule.beats[index];
                clickEngine.render(output + renderedSamples, beat.sampleOffset - renderedSamples);
                const auto click = realtimePresetState.clickForBeat(beat.beatNumber, timing->timeSignatureNumerator,
                                                                    timing->timeSignatureDenominator);
                if (beat.subdivisionIndex > 0)
                {
                    if (click != audio::ClickType::mute)
                        clickEngine.triggerTripletSubdivision();
                }
                else
                {
                    clickEngine.trigger(click);
                }
                renderedSamples = beat.sampleOffset;
            }

            clickEngine.render(output + renderedSamples, audio.getNumSamples() - renderedSamples);
            audio.applyGain(realtimePresetState.volume);
        }
        else
        {
            beatScheduler.reset();
            clickEngine.reset();
        }
    }
    else
    {
        beatScheduler.reset();
        clickEngine.reset();
    }
}

juce::AudioProcessorEditor *TempoFlowAudioProcessor::createEditor()
{
    return nullptr;
}

bool TempoFlowAudioProcessor::hasEditor() const
{
    return false;
}

const juce::String TempoFlowAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool TempoFlowAudioProcessor::acceptsMidi() const
{
    return false;
}

bool TempoFlowAudioProcessor::producesMidi() const
{
    return false;
}

bool TempoFlowAudioProcessor::isMidiEffect() const
{
    return false;
}

double TempoFlowAudioProcessor::getTailLengthSeconds() const
{
    return audio::SyntheticClickEngine::maximumTailSeconds;
}

int TempoFlowAudioProcessor::getNumPrograms()
{
    return 1;
}

int TempoFlowAudioProcessor::getCurrentProgram()
{
    return 0;
}

void TempoFlowAudioProcessor::setCurrentProgram(int)
{
}

const juce::String TempoFlowAudioProcessor::getProgramName(int index)
{
    return index == 0 ? juce::String("Default") : juce::String();
}

void TempoFlowAudioProcessor::changeProgramName(int, const juce::String &)
{
}

void TempoFlowAudioProcessor::getStateInformation(juce::MemoryBlock &destinationData)
{
    const std::lock_guard<std::mutex> lock(persistentStateMutex);
    destinationData.replaceAll(persistentPresetJson.toRawUTF8(), persistentPresetJson.getNumBytesAsUTF8());
}

void TempoFlowAudioProcessor::setStateInformation(const void *data, int sizeInBytes)
{
    try
    {
        if (data == nullptr || sizeInBytes <= 0 || sizeInBytes > preset::maximumPresetFileSizeBytes)
        {
            recordPresetErrors({"Plug-in state must contain 1 through " +
                                juce::String(preset::maximumPresetFileSizeBytes) + " bytes"});
            return;
        }

        const auto *utf8Data = static_cast<const char *>(data);
        if (std::memchr(utf8Data, 0, static_cast<std::size_t>(sizeInBytes)) != nullptr ||
            !juce::CharPointer_UTF8::isValidString(utf8Data, sizeInBytes))
        {
            recordPresetErrors({"Plug-in state must contain valid UTF-8 JSON without embedded null bytes"});
            return;
        }

        static_cast<void>(applyPresetJson(juce::String::fromUTF8(utf8Data, sizeInBytes)));
    }
    catch (...)
    {
        stateRestoreException.store(true, std::memory_order_release);
    }
}

preset::RuntimePresetResult TempoFlowAudioProcessor::applyPresetJson(const juce::String &jsonText)
{
    auto result = preset::parsePresetJson(jsonText);
    if (!result.isValid())
    {
        recordPresetErrors(result.errors);
        return result;
    }

    const auto realtimeState = makeRealtimePresetState(result.preset);

    {
        const std::lock_guard<std::mutex> lock(persistentStateMutex);
        persistentPresetJson = jsonText;
        lastPresetErrors.clear();
        stateRestoreException.store(false, std::memory_order_release);
        presetStateExchange.publish(realtimeState);
    }

    return result;
}

preset::RuntimePresetResult TempoFlowAudioProcessor::loadPresetFile(const juce::File &file)
{
    const auto readResult = preset::readPresetFileBounded(file);
    if (!readResult.isValid())
    {
        preset::RuntimePresetResult result;
        result.errors.push_back(file.getFullPathName() + ": " + readResult.error);
        recordPresetErrors(result.errors);
        return result;
    }

    auto result = applyPresetJson(readResult.content);
    if (!result.isValid())
    {
        result.errors = prefixErrors(file.getFullPathName() + ": ", result.errors);
        recordPresetErrors(result.errors);
    }

    return result;
}

std::vector<juce::String> TempoFlowAudioProcessor::getLastPresetErrors() const
{
    const std::lock_guard<std::mutex> lock(persistentStateMutex);
    if (stateRestoreException.load(std::memory_order_acquire))
        return {"Plug-in state restoration failed unexpectedly"};

    return lastPresetErrors;
}

void TempoFlowAudioProcessor::recordPresetErrors(const std::vector<juce::String> &errors)
{
    const std::lock_guard<std::mutex> lock(persistentStateMutex);
    lastPresetErrors = errors;
    stateRestoreException.store(false, std::memory_order_release);
}
} // namespace tempoflow::plugin

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new tempoflow::plugin::TempoFlowAudioProcessor();
}
