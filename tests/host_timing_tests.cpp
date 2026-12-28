#include "timing/BeatOrdinal.h"
#include "timing/BeatScheduler.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <string_view>

namespace
{
using tempoflow::timing::BeatScheduler;
using tempoflow::timing::HostTiming;

constexpr double defaultSampleRate = 48'000.0;
constexpr double defaultBpm = 120.0;
constexpr int defaultBlockSize = 512;
constexpr double secondsPerMinute = 60.0;

bool expect(bool condition, std::string_view message)
{
    if (condition)
        return true;

    std::cerr << message << '\n';
    return false;
}

HostTiming makeTiming(double ppqPosition, double lastBarStartPpq, std::int64_t samplePosition, int blockSize,
                      double sampleRate = defaultSampleRate, double bpm = defaultBpm, int numerator = 4,
                      int denominator = 4)
{
    return {true, bpm, numerator, denominator, ppqPosition, lastBarStartPpq, samplePosition, sampleRate, blockSize};
}

auto testCheckedOrdinalConversion() -> bool
{
    using tempoflow::timing::detail::tryCeilToInt64;
    using Int64Limits = std::numeric_limits<std::int64_t>;
    const auto upperBound = std::ldexp(1.0, Int64Limits::digits);
    const auto lowerBound = -upperBound;
    constexpr auto adjacentStep = std::int64_t{1} << (Int64Limits::digits - std::numeric_limits<double>::digits);
    constexpr double withinRoundingTolerance = 1.0e-10;
    constexpr double outsideRoundingTolerance = 1.0e-6;
    constexpr std::int64_t unchangedOutput = 42;

    struct AcceptedConversion
    {
        double input;
        std::int64_t expected;
    };
    const std::array accepted{
        AcceptedConversion{lowerBound, Int64Limits::min()},
        AcceptedConversion{std::nextafter(lowerBound, 0.0), Int64Limits::min() + adjacentStep},
        AcceptedConversion{std::nextafter(upperBound, 0.0), Int64Limits::max() - (adjacentStep - 1)},
        AcceptedConversion{2.0 + withinRoundingTolerance, 2},
        AcceptedConversion{2.0 - withinRoundingTolerance, 2},
        AcceptedConversion{2.0 + outsideRoundingTolerance, 3},
        AcceptedConversion{-2.0 - outsideRoundingTolerance, -2}};

    bool passed = true;
    for (const auto &test : accepted)
    {
        auto actual = unchangedOutput;
        const auto converted = tryCeilToInt64(test.input, actual);
        passed &= expect(converted && actual == test.expected, "A representable ordinal must convert exactly");
    }

    constexpr auto infinity = std::numeric_limits<double>::infinity();
    const std::array rejected{
        upperBound, std::nextafter(upperBound, infinity),    std::nextafter(lowerBound, -infinity), infinity,
        -infinity,  std::numeric_limits<double>::quiet_NaN()};
    for (const auto input : rejected)
    {
        auto actual = unchangedOutput;
        const auto converted = tryCeilToInt64(input, actual);
        passed &= expect(!converted && actual == unchangedOutput,
                         "A non-representable ordinal must be rejected without modifying the output");
    }

    return passed;
}

auto testExtremeHostPpqFailsSilentlyAndResetsContinuity() -> bool
{
    constexpr auto infinity = std::numeric_limits<double>::infinity();
    const auto upperBound = std::ldexp(1.0, std::numeric_limits<std::int64_t>::digits);
    const auto collapsedQuarterGrid = std::ldexp(1.0, std::numeric_limits<double>::digits);
    struct InvalidGrid
    {
        double position;
        double barStart;
        int subdivisions;
    };
    const std::array invalidGrids{InvalidGrid{upperBound, 0.0, 1},
                                  InvalidGrid{std::nextafter(upperBound, infinity), 0.0, 1},
                                  InvalidGrid{std::nextafter(upperBound, 0.0), 0.0, 1},
                                  InvalidGrid{upperBound, upperBound, 1},
                                  InvalidGrid{collapsedQuarterGrid, collapsedQuarterGrid, 1},
                                  InvalidGrid{collapsedQuarterGrid, collapsedQuarterGrid, 3},
                                  InvalidGrid{upperBound, 0.0, 3},
                                  InvalidGrid{infinity, 0.0, 1},
                                  InvalidGrid{-infinity, 0.0, 1},
                                  InvalidGrid{std::numeric_limits<double>::quiet_NaN(), 0.0, 1}};

    constexpr auto quarterNoteSamples = static_cast<int>(secondsPerMinute * defaultSampleRate / defaultBpm);
    bool passed = true;
    for (const auto &grid : invalidGrids)
    {
        BeatScheduler scheduler;
        const auto initial = scheduler.schedule(makeTiming(0.0, 0.0, 0, quarterNoteSamples));
        const auto rejected = scheduler.schedule(
            makeTiming(grid.position, grid.barStart, quarterNoteSamples, defaultBlockSize), grid.subdivisions);
        const auto recovered = scheduler.schedule(makeTiming(1.0, 0.0, quarterNoteSamples, defaultBlockSize));

        passed &= expect(initial.hostTimingValid && initial.beats.size() == 1, "The initial beat must be scheduled");
        passed &= expect(!rejected.hostTimingValid && rejected.beats.empty() && !rejected.beats.overflowed(),
                         "An extreme or non-representable PPQ grid must be rejected without events");
        passed &= expect(recovered.hostTimingValid && recovered.transportDiscontinuity && recovered.beats.size() == 1 &&
                             recovered.beats[0].sampleOffset == 0 && recovered.beats[0].beatNumber == 2,
                         "Valid timing must recover at its first beat after invalid PPQ");
    }

    // A neighboring representable quarter grid must not be rejected solely
    // because its absolute position is large.
    BeatScheduler scheduler;
    const auto representableGrid = std::nextafter(collapsedQuarterGrid, 0.0);
    const auto valid = scheduler.schedule(makeTiming(representableGrid, representableGrid, 0, defaultBlockSize));
    passed &= expect(valid.hostTimingValid && valid.beats.size() == 1 && valid.beats[0].sampleOffset == 0,
                     "A representable large quarter grid must still schedule a beat");

    return passed;
}

bool testStoppedAndInvalidTimingProduceNoEvents()
{
    BeatScheduler scheduler;
    auto stopped = makeTiming(0.0, 0.0, 0, defaultBlockSize);
    stopped.isPlaying = false;

    auto invalid = makeTiming(0.0, 0.0, 0, defaultBlockSize);
    invalid.bpm = std::numeric_limits<double>::quiet_NaN();

    const auto stoppedResult = scheduler.schedule(stopped);
    const auto invalidResult = scheduler.schedule(invalid);

    return expect(stoppedResult.beats.empty(), "Stopped transport must produce no beats") &&
           expect(!stoppedResult.hostTimingValid, "Stopped transport must not be accepted as valid timing") &&
           expect(invalidResult.beats.empty(), "Invalid host timing must produce no beats") &&
           expect(!invalidResult.hostTimingValid, "Invalid host timing must not be accepted");
}

bool testBeatAtBlockStart()
{
    BeatScheduler scheduler;
    const auto result = scheduler.schedule(makeTiming(0.0, 0.0, 0, defaultBlockSize));

    return expect(result.transportDiscontinuity, "The first playing block must be a transport discontinuity") &&
           expect(result.hostTimingValid, "Valid playing timing must be accepted") &&
           expect(result.beats.size() == 1, "A block starting on a beat must contain one beat") &&
           expect(result.beats[0].sampleOffset == 0, "The first beat must be at sample zero") &&
           expect(result.beats[0].beatNumber == 1, "The first beat must be beat one") &&
           expect(result.beats[0].isBarStart, "The first beat must start the bar");
}

bool testHalfOpenBlockBoundary()
{
    BeatScheduler scheduler;
    constexpr auto sampleRate = defaultSampleRate;
    constexpr auto bpm = defaultBpm;
    constexpr auto blockSize = 64;
    constexpr auto ppqPerSample = bpm / (secondsPerMinute * sampleRate);
    const auto firstBlockStart = 1.0 - (blockSize * ppqPerSample);

    constexpr std::int64_t firstSamplePosition = 10'000;
    const auto first =
        scheduler.schedule(makeTiming(firstBlockStart, 0.0, firstSamplePosition, blockSize, sampleRate, bpm));
    const auto second =
        scheduler.schedule(makeTiming(1.0, 0.0, firstSamplePosition + blockSize, blockSize, sampleRate, bpm));

    return expect(first.beats.empty(), "A beat at the exclusive block end must not be scheduled") &&
           expect(!second.transportDiscontinuity, "Adjacent blocks must be continuous") &&
           expect(second.beats.size() == 1, "The next block must contain the boundary beat") &&
           expect(second.beats[0].sampleOffset == 0, "The boundary beat must occur at sample zero") &&
           expect(second.beats[0].beatNumber == 2, "The boundary beat must be beat two");
}

bool testMultipleBeatsAndBarWrap()
{
    BeatScheduler scheduler;
    const auto result = scheduler.schedule(makeTiming(0.0, 0.0, 0, 260, 100.0, 120.0));

    bool passed = expect(result.beats.size() == 6, "The block must contain six beats");
    constexpr std::array expectedOffsets{0, 50, 100, 150, 200, 250};
    constexpr std::array expectedBeatNumbers{1, 2, 3, 4, 1, 2};

    for (std::size_t index = 0; index < result.beats.size(); ++index)
    {
        passed &= expect(result.beats[index].sampleOffset == expectedOffsets[index], "Unexpected beat sample offset");
        passed &= expect(result.beats[index].beatNumber == expectedBeatNumbers[index], "Unexpected beat number");
    }

    passed &= expect(result.beats[0].isBarStart, "Beat one must start a bar");
    passed &= expect(result.beats[4].isBarStart, "Wrapped beat one must start a bar");
    return passed;
}

bool testCompoundMeterUsesDenominatorBeatLength()
{
    BeatScheduler scheduler;
    const auto result = scheduler.schedule(makeTiming(0.0, 0.0, 0, 25'000, 48'000.0, 120.0, 6, 8));

    return expect(result.beats.size() == 3, "A 6/8 block must schedule eighth-note beats") &&
           expect(result.beats[0].sampleOffset == 0 && result.beats[0].beatNumber == 1,
                  "6/8 beat one must start at sample zero") &&
           expect(result.beats[1].sampleOffset == 12'000 && result.beats[1].beatNumber == 2,
                  "6/8 beat two must use an eighth-note interval") &&
           expect(result.beats[2].sampleOffset == 24'000 && result.beats[2].beatNumber == 3,
                  "6/8 beat three must use an eighth-note interval");
}

bool testThreeQuarterMeterWrapsToTheNextBarStart()
{
    BeatScheduler scheduler;
    const auto result = scheduler.schedule(makeTiming(0.0, 0.0, 0, 80'000, 48'000.0, 120.0, 3, 4));

    return expect(result.beats.size() == 4, "A 3/4 block that spans a bar boundary must include the next bar start") &&
           expect(result.beats[0].sampleOffset == 0 && result.beats[0].beatNumber == 1,
                  "The first beat of a 3/4 bar must start at sample zero") &&
           expect(result.beats[1].sampleOffset == 24'000 && result.beats[1].beatNumber == 2,
                  "The second beat of a 3/4 bar must fall on the second quarter-note") &&
           expect(result.beats[2].sampleOffset == 48'000 && result.beats[2].beatNumber == 3,
                  "The third beat of a 3/4 bar must be audible") &&
           expect(result.beats[3].sampleOffset == 72'000 && result.beats[3].beatNumber == 1,
                  "A 3/4 bar must wrap to the next bar start as beat one, never as a silent beat four");
}

bool testTripletSubdivisionsAreScheduledAtEvenSampleOffsets()
{
    BeatScheduler scheduler;
    const auto result = scheduler.schedule(makeTiming(0.0, 0.0, 0, 25'000), 3);

    constexpr std::array expectedOffsets{0, 8'000, 16'000, 24'000};
    constexpr std::array expectedBeats{1, 1, 1, 2};
    constexpr std::array expectedSubdivisionIndices{0, 1, 2, 0};
    bool passed = expect(result.beats.size() == expectedOffsets.size(),
                         "A triplet schedule must contain all events in the half-open block");

    for (std::size_t index = 0; index < result.beats.size(); ++index)
    {
        passed &= expect(result.beats[index].sampleOffset == expectedOffsets[index],
                         "A triplet event has the wrong sample offset");
        passed &= expect(result.beats[index].beatNumber == expectedBeats[index],
                         "A triplet event has the wrong host beat number");
        passed &= expect(result.beats[index].subdivisionIndex == expectedSubdivisionIndices[index],
                         "A triplet event has the wrong subdivision index");
    }

    return passed && expect(result.beats[0].isBarStart && !result.beats[1].isBarStart,
                            "Only the main pulse at the start of a bar may mark the bar start");
}

bool testTripletPulsesAtBlockBoundariesAreScheduledOnce()
{
    BeatScheduler scheduler;
    constexpr auto sampleRate = defaultSampleRate;
    constexpr auto bpm = defaultBpm;
    constexpr auto blockSize = 8'000;
    constexpr auto ppqPerSample = bpm / (secondsPerMinute * sampleRate);

    const auto first = scheduler.schedule(makeTiming(0.0, 0.0, 0, blockSize, sampleRate, bpm), 3);
    const auto second =
        scheduler.schedule(makeTiming(blockSize * ppqPerSample, 0.0, blockSize, blockSize, sampleRate, bpm), 3);
    const auto third =
        scheduler.schedule(makeTiming(2 * blockSize * ppqPerSample, 0.0, 2 * static_cast<std::int64_t>(blockSize),
                                      blockSize, sampleRate, bpm),
                           3);

    return expect(first.beats.size() == 1 && first.beats[0].sampleOffset == 0,
                  "The first triplet block must not include its exclusive end pulse") &&
           expect(!second.transportDiscontinuity && second.beats.size() == 1 && second.beats[0].sampleOffset == 0 &&
                      second.beats[0].subdivisionIndex == 1,
                  "A triplet pulse at a block start must be scheduled exactly once") &&
           expect(!third.transportDiscontinuity && third.beats.size() == 1 && third.beats[0].sampleOffset == 0 &&
                      third.beats[0].subdivisionIndex == 2,
                  "The next triplet pulse must remain continuous across blocks");
}

bool testMidBarStartAndSeek()
{
    BeatScheduler scheduler;
    const auto midBar = scheduler.schedule(makeTiming(1.25, 0.0, 20'000, 20'000));
    const auto seek = scheduler.schedule(makeTiming(0.0, 0.0, 500, defaultBlockSize));

    return expect(midBar.beats.size() == 1, "A mid-bar block must schedule its next beat") &&
           expect(midBar.beats[0].sampleOffset == 18'000, "The next mid-bar beat has the wrong sample offset") &&
           expect(midBar.beats[0].beatNumber == 3, "The next mid-bar beat must be beat three") &&
           expect(seek.transportDiscontinuity, "A non-contiguous sample position must be a seek") &&
           expect(seek.beats.size() == 1 && seek.beats[0].sampleOffset == 0,
                  "A seek to a beat boundary must schedule that beat");
}

bool testPpqJumpIsADiscontinuity()
{
    BeatScheduler scheduler;
    constexpr auto blockSize = defaultBlockSize;
    constexpr auto ppqPerSample = defaultBpm / (secondsPerMinute * defaultSampleRate);

    constexpr std::int64_t firstSamplePosition = 1'000;
    constexpr double jumpPpq = 2.0;
    constexpr double minimumMaterialJumpPpq = 0.1;
    static_cast<void>(scheduler.schedule(makeTiming(0.0, 0.0, firstSamplePosition, blockSize)));
    const auto loopJump = scheduler.schedule(makeTiming(jumpPpq, 0.0, firstSamplePosition + blockSize, blockSize));
    const auto expectedPpq = blockSize * ppqPerSample;

    return expect(std::abs(expectedPpq - jumpPpq) > minimumMaterialJumpPpq,
                  "The test must contain a material PPQ jump") &&
           expect(loopJump.transportDiscontinuity, "A PPQ jump must be a transport discontinuity");
}

bool testSampleRatesAndBlockSizes()
{
    constexpr std::array sampleRates{44'100.0, 48'000.0, 96'000.0};
    constexpr std::array blockSizes{32, 64, 128, 256, 512, 1'024};
    constexpr auto bpm = defaultBpm;
    bool passed = true;

    for (const auto sampleRate : sampleRates)
    {
        for (const auto blockSize : blockSizes)
        {
            BeatScheduler scheduler;
            const auto samplesPerPpq = secondsPerMinute * sampleRate / bpm;
            const auto expectedOffset = blockSize / 2;
            const auto blockStartPpq = 1.0 - (static_cast<double>(expectedOffset) / samplesPerPpq);
            const auto result = scheduler.schedule(makeTiming(blockStartPpq, 0.0, 0, blockSize, sampleRate, bpm));

            passed &= expect(result.beats.size() == 1, "The matrix block must contain one beat");
            passed &=
                expect(result.beats[0].sampleOffset == expectedOffset, "The matrix beat has the wrong sample offset");
            passed &= expect(result.beats[0].beatNumber == 2, "The matrix beat must be beat two");
        }
    }

    return passed;
}

bool testTempoAndMeterChangesApplyImmediately()
{
    BeatScheduler scheduler;
    const auto first = scheduler.schedule(makeTiming(0.0, 0.0, 0, 12'000, 48'000.0, 120.0, 4, 4));
    const auto meterChange = scheduler.schedule(makeTiming(0.5, 0.0, 12'000, 48'000, 48'000.0, 60.0, 6, 8));

    return expect(first.beats.size() == 1 && first.beats[0].beatNumber == 1,
                  "The initial block must start with beat one") &&
           expect(!meterChange.transportDiscontinuity, "A boundary tempo or meter change must remain continuous") &&
           expect(meterChange.beats.size() == 2, "The changed block must use its new tempo") &&
           expect(meterChange.beats[0].sampleOffset == 0 && meterChange.beats[0].beatNumber == 2,
                  "The changed block must use the new 6/8 beat grid immediately") &&
           expect(meterChange.beats[1].sampleOffset == 24'000 && meterChange.beats[1].beatNumber == 3,
                  "The changed block must use the new tempo immediately");
}

bool testStopResetsContinuity()
{
    BeatScheduler scheduler;
    constexpr auto blockSize = defaultBlockSize;
    constexpr auto ppqPerSample = defaultBpm / (secondsPerMinute * defaultSampleRate);

    static_cast<void>(scheduler.schedule(makeTiming(0.0, 0.0, 0, blockSize)));

    auto stopped = makeTiming(blockSize * ppqPerSample, 0.0, blockSize, blockSize);
    stopped.isPlaying = false;
    static_cast<void>(scheduler.schedule(stopped));

    const auto restartSamplePosition = 2 * static_cast<std::int64_t>(blockSize);
    const auto restarted =
        scheduler.schedule(makeTiming(2.0 * blockSize * ppqPerSample, 0.0, restartSamplePosition, blockSize));
    return expect(restarted.transportDiscontinuity, "Restarting after stop must reset scheduler continuity");
}

auto makeCapacityOverflowTiming() -> HostTiming
{
    constexpr int blockSize = 1'000;
    constexpr double sampleRate = 1.0;
    constexpr double bpm = 300.0;
    constexpr int numerator = 4;
    constexpr int denominator = 16;
    return makeTiming(0.0, 0.0, 0, blockSize, sampleRate, bpm, numerator, denominator);
}

bool testFixedCapacityReportsOverflow()
{
    BeatScheduler scheduler;
    const auto result = scheduler.schedule(makeCapacityOverflowTiming());

    return expect(result.beats.size() == tempoflow::timing::ScheduledBeatBuffer::capacity,
                  "The fixed beat buffer must stop at its capacity") &&
           expect(result.beats.overflowed(), "Capacity exhaustion must be reported");
}

bool testTripletScheduleReportsCapacityOverflow()
{
    BeatScheduler scheduler;
    const auto result = scheduler.schedule(makeCapacityOverflowTiming(), 3);

    return expect(result.beats.size() == tempoflow::timing::ScheduledBeatBuffer::capacity,
                  "A triplet schedule must stop at the fixed event capacity") &&
           expect(result.beats.overflowed(), "A triplet schedule capacity exhaustion must be reported");
}

bool testUnsupportedSubdivisionCountProducesNoEvents()
{
    BeatScheduler scheduler;
    const auto result = scheduler.schedule(makeTiming(0.0, 0.0, 0, defaultBlockSize), 2);

    return expect(result.beats.empty(), "An unsupported subdivision count must produce no events") &&
           expect(!result.hostTimingValid, "An unsupported subdivision count must not be accepted");
}
} // namespace

int main()
{
    const bool passed = testCheckedOrdinalConversion() && testExtremeHostPpqFailsSilentlyAndResetsContinuity() &&
                        testStoppedAndInvalidTimingProduceNoEvents() && testBeatAtBlockStart() &&
                        testHalfOpenBlockBoundary() && testMultipleBeatsAndBarWrap() &&
                        testCompoundMeterUsesDenominatorBeatLength() && testThreeQuarterMeterWrapsToTheNextBarStart() &&
                        testMidBarStartAndSeek() && testTripletSubdivisionsAreScheduledAtEvenSampleOffsets() &&
                        testTripletPulsesAtBlockBoundariesAreScheduledOnce() && testPpqJumpIsADiscontinuity() &&
                        testSampleRatesAndBlockSizes() && testTempoAndMeterChangesApplyImmediately() &&
                        testStopResetsContinuity() && testFixedCapacityReportsOverflow() &&
                        testTripletScheduleReportsCapacityOverflow() &&
                        testUnsupportedSubdivisionCountProducesNoEvents();

    if (!passed)
        return 1;

    std::cout << "TempoFlow host timing tests passed\n";
    return 0;
}
