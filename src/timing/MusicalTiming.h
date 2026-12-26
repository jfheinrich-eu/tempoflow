#pragma once

#include <cstdint>

namespace tempoflow::timing
{
inline constexpr int halfNoteDenominator = 2;
inline constexpr int quarterNoteDenominator = 4;
inline constexpr int eighthNoteDenominator = 8;
inline constexpr int sixteenthNoteDenominator = 16;
inline constexpr double quarterNotesPerWholeNote = 4.0;
inline constexpr double secondsPerMinute = 60.0;
inline constexpr int unsubdividedPartsPerBeat = 1;
inline constexpr int tripletPartsPerBeat = 3;

[[nodiscard]] constexpr bool isSupportedDenominator(std::int64_t denominator) noexcept
{
    return denominator == halfNoteDenominator || denominator == quarterNoteDenominator ||
           denominator == eighthNoteDenominator || denominator == sixteenthNoteDenominator;
}

[[nodiscard]] constexpr bool isSupportedSubdivisionCount(std::int64_t subdivisionsPerBeat) noexcept
{
    return subdivisionsPerBeat == unsubdividedPartsPerBeat || subdivisionsPerBeat == tripletPartsPerBeat;
}
} // namespace tempoflow::timing
