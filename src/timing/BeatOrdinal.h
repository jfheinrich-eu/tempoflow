#ifndef TEMPOFLOW_TIMING_BEAT_ORDINAL_H
#define TEMPOFLOW_TIMING_BEAT_ORDINAL_H

#include <cstdint>

namespace tempoflow::timing::detail
{
// Internal scheduler conversion; failure leaves the output unchanged.
[[nodiscard]] auto tryCeilToInt64(double value, std::int64_t &result) noexcept -> bool;
} // namespace tempoflow::timing::detail

#endif
