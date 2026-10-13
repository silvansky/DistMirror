#pragma once
#include <cmath>

namespace mirror
{
// One reflection only: large excursions can cross zero and exceed unity.
// threshold is a positive linear amplitude; strength is in [0, 2].
inline float process(float input, float threshold, float strength) noexcept
{
    if (input > threshold)
        return threshold - strength * (input - threshold);
    if (input < -threshold)
        return -threshold - strength * (input + threshold);
    return input;
}

// Apply strength once, then reflect at unity until inside [-threshold, threshold].
// The triangle-wave remainder is equivalent to any number of unity reflections,
// with bounded work even for very large inputs and very small thresholds.
inline float processRepeated(float input, float threshold, float strength) noexcept
{
    const double magnitude = std::abs(static_cast<double>(input));
    const double limit = threshold;
    if (magnitude <= limit) return input;
    const double reflected = limit - strength * (magnitude - limit);
    double folded = std::fmod(std::abs(reflected), 4.0 * limit);
    if (folded > 3.0 * limit) folded -= 4.0 * limit;
    else if (folded > limit) folded = 2.0 * limit - folded;
    if (reflected < 0.0) folded = -folded;
    if (input < 0.0f) folded = -folded;
    return static_cast<float>(folded);
}
}
