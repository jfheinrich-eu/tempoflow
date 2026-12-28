#include "timing/BeatScheduler.h"
#include "timing/BeatOrdinal.h"
#include "timing/MusicalTiming.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace tempoflow::timing
{
namespace
{
constexpr double positionTolerance = 1.0e-9;
constexpr double sampleTolerance = 1.0e-7;
constexpr double continuityToleranceInSamples = 0.5;

bool isValid(const HostTiming &timing) noexcept
{
    return timing.isPlaying && std::isfinite(timing.bpm) && timing.bpm > 0.0 && timing.timeSignatureNumerator > 0 &&
           isSupportedDenominator(timing.timeSignatureDenominator) && std::isfinite(timing.ppqPosition) &&
           timing.ppqPosition >= 0.0 && std::isfinite(timing.ppqPositionOfLastBarStart) &&
           timing.ppqPositionOfLastBarStart >= 0.0 &&
           timing.ppqPositionOfLastBarStart <= timing.ppqPosition + positionTolerance &&
           std::isfinite(timing.samplePosition) && timing.samplePosition >= 0 && std::isfinite(timing.sampleRate) &&
           timing.sampleRate > 0.0 && timing.blockSize > 0;
}

bool trySampleOffset(double value, int &result) noexcept
{
    if (!std::isfinite(value))
    {
        return false;
    }

    const auto nearestInteger = std::round(value);
    const auto adjusted = std::abs(value - nearestInteger) <= sampleTolerance ? nearestInteger : std::ceil(value);

    if (adjusted < static_cast<double>(std::numeric_limits<int>::min()) ||
        adjusted > static_cast<double>(std::numeric_limits<int>::max()))
    {
        return false;
    }

    result = static_cast<int>(adjusted);
    return true;
}

int positiveModulo(std::int64_t value, int divisor) noexcept
{
    const auto remainder = value % divisor;
    return static_cast<int>(remainder < 0 ? remainder + divisor : remainder);
}

} // namespace

namespace detail
{
auto tryCeilToInt64(double value, std::int64_t &result) noexcept -> bool
{
    if (!std::isfinite(value))
    {
        return false;
    }

    const auto nearestInteger = std::round(value);
    const auto adjusted = std::abs(value - nearestInteger) <= positionTolerance ? nearestInteger : std::ceil(value);

    // INT64_MAX rounds up to 2^63 in binary64, including MSVC long double.
    // The exclusive upper bound and inclusive lower bound are exact.
    constexpr double int64ExclusiveUpperBound = 9223372036854775808.0;
    constexpr double int64LowerBound = -int64ExclusiveUpperBound;
    if (adjusted < int64LowerBound || adjusted >= int64ExclusiveUpperBound)
    {
        return false;
    }

    result = static_cast<std::int64_t>(adjusted);
    return true;
}
} // namespace detail

std::size_t ScheduledBeatBuffer::size() const noexcept
{
    return beatCount;
}

bool ScheduledBeatBuffer::empty() const noexcept
{
    return beatCount == 0;
}

bool ScheduledBeatBuffer::overflowed() const noexcept
{
    return didOverflow;
}

const ScheduledBeat &ScheduledBeatBuffer::operator[](std::size_t index) const noexcept
{
    return beats[index];
}

bool ScheduledBeatBuffer::add(ScheduledBeat beat) noexcept
{
    if (beatCount >= beats.size())
    {
        return false;
    }

    beats[beatCount++] = beat;
    return true;
}

void ScheduledBeatBuffer::markOverflow() noexcept
{
    didOverflow = true;
}

BeatSchedule BeatScheduler::schedule(const HostTiming &timing, int subdivisionsPerBeat) noexcept
{
    BeatSchedule result;

    if (!isValid(timing) || !isSupportedSubdivisionCount(subdivisionsPerBeat))
    {
        reset();
        return result;
    }

    if (timing.samplePosition > std::numeric_limits<std::int64_t>::max() - timing.blockSize)
    {
        reset();
        return result;
    }

    const auto ppqPerSample = timing.bpm / (secondsPerMinute * timing.sampleRate);
    const auto nextPpqPosition = timing.ppqPosition + (static_cast<double>(timing.blockSize) * ppqPerSample);
    if (!std::isfinite(ppqPerSample) || !std::isfinite(nextPpqPosition))
    {
        reset();
        return result;
    }

    const auto ppqContinuityTolerance = std::max(positionTolerance, ppqPerSample * continuityToleranceInSamples);
    result.transportDiscontinuity = !wasPlaying || timing.samplePosition != expectedNextSamplePosition ||
                                    std::abs(timing.ppqPosition - expectedNextPpqPosition) > ppqContinuityTolerance;

    wasPlaying = true;
    expectedNextSamplePosition = timing.samplePosition + timing.blockSize;
    expectedNextPpqPosition = nextPpqPosition;
    result.hostTimingValid = true;

    const auto beatLengthPpq = quarterNotesPerWholeNote / static_cast<double>(timing.timeSignatureDenominator);
    const auto subdivisionLengthPpq = beatLengthPpq / static_cast<double>(subdivisionsPerBeat);
    const auto relativePpq = timing.ppqPosition - timing.ppqPositionOfLastBarStart;

    std::int64_t subdivisionOrdinal = 0;
    if (!detail::tryCeilToInt64(relativePpq / subdivisionLengthPpq, subdivisionOrdinal))
    {
        reset();
        return {};
    }

    // At extreme PPQ positions, adjacent subdivisions can collapse to the
    // same floating-point position even if the ordinal itself fits in int64_t.
    const auto nextRepresentablePpq = std::nextafter(nextPpqPosition, std::numeric_limits<double>::infinity());
    if (nextRepresentablePpq - nextPpqPosition > subdivisionLengthPpq)
    {
        reset();
        return {};
    }

    const auto samplesPerPpq = secondsPerMinute * timing.sampleRate / timing.bpm;

    while (true)
    {
        const auto beatOrdinal = subdivisionOrdinal / subdivisionsPerBeat;
        const auto subdivisionIndex = static_cast<int>(subdivisionOrdinal % subdivisionsPerBeat);
        const auto beatPpq = timing.ppqPositionOfLastBarStart + (static_cast<double>(beatOrdinal) * beatLengthPpq) +
                             (static_cast<double>(subdivisionIndex) * subdivisionLengthPpq);
        const auto samplePositionInBlock = (beatPpq - timing.ppqPosition) * samplesPerPpq;

        int sampleOffset = 0;
        if (!trySampleOffset(samplePositionInBlock, sampleOffset))
        {
            result.beats.markOverflow();
            break;
        }

        if (sampleOffset >= timing.blockSize)
        {
            break;
        }

        if (sampleOffset >= 0)
        {
            const auto beatIndex = positiveModulo(beatOrdinal, timing.timeSignatureNumerator);
            if (!result.beats.add(
                    {sampleOffset, beatIndex + 1, subdivisionIndex == 0 && beatIndex == 0, subdivisionIndex}))
            {
                result.beats.markOverflow();
                break;
            }
        }

        if (subdivisionOrdinal == std::numeric_limits<std::int64_t>::max())
        {
            result.beats.markOverflow();
            break;
        }

        ++subdivisionOrdinal;
    }

    return result;
}

void BeatScheduler::reset() noexcept
{
    wasPlaying = false;
    expectedNextSamplePosition = 0;
    expectedNextPpqPosition = 0.0;
}
} // namespace tempoflow::timing
