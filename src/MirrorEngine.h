#pragma once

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
}
