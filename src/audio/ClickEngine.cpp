#include "audio/ClickEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace tempoflow::audio
{
namespace
{
constexpr double twoPi = 6.28318530717958647692;
constexpr float silenceThreshold = 1.0e-5F;
constexpr double maximumFrequencyFractionOfSampleRate = 0.45;
constexpr double initialPhaseRadians = twoPi * 0.25;
constexpr double decayTargetAmplitudeRatio = 0.001;
constexpr float woodNoiseWeight = 0.70F;
constexpr float woodToneWeight = 0.30F;

struct ClickParameters
{
    double frequency = 0.0;
    float amplitude = 0.0F;
    double decaySeconds = 0.0;
};

constexpr ClickParameters accentClick{1'800.0, 0.80F, 0.030};
constexpr ClickParameters normalClick{1'100.0, 0.55F, 0.025};
constexpr ClickParameters highClick{2'600.0, 0.50F, 0.018};
constexpr ClickParameters lowClick{600.0, 0.60F, 0.035};
constexpr ClickParameters woodClick{900.0, 0.65F, 0.012};
constexpr ClickParameters tripletClick{1'600.0, 0.22F, 0.008};

ClickParameters parametersFor(ClickType type) noexcept
{
    switch (type)
    {
    case ClickType::accent:
        return accentClick;
    case ClickType::normal:
        return normalClick;
    case ClickType::high:
        return highClick;
    case ClickType::low:
        return lowClick;
    case ClickType::wood:
        return woodClick;
    case ClickType::mute:
        return {};
    }

    return {};
}

std::uint32_t nextNoise(std::uint32_t state) noexcept
{
    // Fixed xorshift32 shift sequence.
    constexpr unsigned int firstLeftShift = 13U;
    constexpr unsigned int rightShift = 17U;
    constexpr unsigned int finalLeftShift = 5U;
    state ^= state << firstLeftShift;
    state ^= state >> rightShift;
    state ^= state << finalLeftShift;
    return state == 0U ? 1U : state;
}
} // namespace

void SyntheticClickEngine::prepare(double sampleRate) noexcept
{
    reset();
    currentSampleRate = std::isfinite(sampleRate) && sampleRate > 0.0 ? sampleRate : 0.0;
}

void SyntheticClickEngine::reset() noexcept
{
    for (auto &voice : voices)
        voice = {};

    nextNoiseSeed = 1;
}

void SyntheticClickEngine::trigger(ClickType type) noexcept
{
    const auto parameters = parametersFor(type);
    trigger(type, parameters.frequency, parameters.amplitude, parameters.decaySeconds);
}

void SyntheticClickEngine::triggerTripletSubdivision() noexcept
{
    trigger(ClickType::normal, tripletClick.frequency, tripletClick.amplitude, tripletClick.decaySeconds);
}

void SyntheticClickEngine::trigger(ClickType type, double frequency, float amplitude, double decaySeconds) noexcept
{
    if (currentSampleRate <= 0.0 || amplitude <= 0.0F || frequency <= 0.0 || decaySeconds <= 0.0)
        return;

    auto &voice = voiceForTrigger();
    const auto limitedFrequency = std::min(frequency, currentSampleRate * maximumFrequencyFractionOfSampleRate);
    const auto decaySamples = decaySeconds * currentSampleRate;

    voice.type = type;
    voice.phase = initialPhaseRadians;
    voice.phaseIncrement = twoPi * limitedFrequency / currentSampleRate;
    voice.amplitude = amplitude;
    voice.decay =
        decaySamples > 0.0 ? static_cast<float>(std::exp(std::log(decayTargetAmplitudeRatio) / decaySamples)) : 0.0F;
    voice.noiseState = nextNoiseSeed;
    voice.active = true;

    nextNoiseSeed = nextNoise(nextNoiseSeed);
}

void SyntheticClickEngine::render(float *output, int sampleCount) noexcept
{
    if (output == nullptr || sampleCount <= 0)
        return;

    for (int sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
    {
        float mixedSample = 0.0F;

        for (auto &voice : voices)
        {
            if (voice.active)
                mixedSample += renderVoice(voice);
        }

        output[sampleIndex] = std::clamp(output[sampleIndex] + mixedSample, -1.0F, 1.0F);
    }
}

SyntheticClickEngine::Voice &SyntheticClickEngine::voiceForTrigger() noexcept
{
    for (auto &voice : voices)
    {
        if (!voice.active)
            return voice;
    }

    return *std::min_element(voices.begin(), voices.end(),
                             [](const auto &left, const auto &right) { return left.amplitude < right.amplitude; });
}

float SyntheticClickEngine::renderVoice(Voice &voice) noexcept
{
    float waveform = 0.0F;

    if (voice.type == ClickType::wood)
    {
        voice.noiseState = nextNoise(voice.noiseState);
        const auto normalizedNoise = static_cast<float>(voice.noiseState) /
                                         static_cast<float>(std::numeric_limits<std::uint32_t>::max()) * 2.0F -
                                     1.0F;
        waveform = (woodNoiseWeight * normalizedNoise) + (woodToneWeight * static_cast<float>(std::sin(voice.phase)));
    }
    else
    {
        waveform = static_cast<float>(std::sin(voice.phase));
    }

    const auto sample = waveform * voice.amplitude;
    voice.phase += voice.phaseIncrement;
    if (voice.phase >= twoPi)
        voice.phase -= twoPi;

    voice.amplitude *= voice.decay;
    if (!std::isfinite(voice.amplitude) || voice.amplitude < silenceThreshold)
        voice.active = false;

    return sample;
}
} // namespace tempoflow::audio
