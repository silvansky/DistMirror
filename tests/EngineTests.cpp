#include "MirrorEngine.h"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

void near(float actual, float expected)
{
    if (!std::isfinite(actual) || std::abs(actual - expected) > 1.0e-6f)
    {
        std::cerr << "Expected " << expected << ", got " << actual << '\n';
        std::exit(1);
    }
}
int main()
{
    for (float sign : {-1.0f, 1.0f})
        for (float strength : {0.0f, 0.5f, 1.0f, 2.0f})
        {
            near(mirror::process(sign * 0.25f, 0.5f, strength), sign * 0.25f);
            near(mirror::process(sign * 0.5f, 0.5f, strength), sign * 0.5f);
            near(mirror::process(0, 0.5f, strength), 0);
        }
    for (float sign : {-1.0f, 1.0f})
    {
        near(mirror::process(sign * 0.75f, 0.5f, 0), sign * 0.5f);
        near(mirror::process(sign * 0.75f, 0.5f, 0.5f), sign * 0.375f);
        near(mirror::process(sign * 0.75f, 0.5f, 1), sign * 0.25f);
        near(mirror::process(sign, 0.5f, 1), 0);
        near(mirror::process(sign * 1.5f, 0.5f, 1), -sign * 0.5f);
        near(mirror::process(sign * 0.75f, 0.5f, 2), 0);
        near(mirror::process(sign * 8.0f, 0.5f, 2), -sign * 14.5f);
    }
    for (int i = -8000; i <= 8000; ++i)
    {
        const float x = static_cast<float>(i) / 1000.0f;
        near(mirror::process(x, 0.5f, 0), std::fmax(-0.5f, std::fmin(0.5f, x)));
        near(mirror::process(-x, 0.5f, 1.7f), -mirror::process(x, 0.5f, 1.7f));
    }
    // Compare the bounded implementation with literal repeated reflection.
    for (float threshold : {0.001f, 0.125f, 0.5f, 1.0f})
        for (float strength : {0.0f, 0.25f, 1.0f, 1.7f, 2.0f})
            for (int i = -128; i <= 128; ++i)
            {
                const float x = static_cast<float>(i) / 16.0f;
                double expected = x;
                if (expected > threshold) expected = threshold - strength * (expected - threshold);
                else if (expected < -threshold) expected = -threshold - strength * (expected + threshold);
                while (expected > threshold || expected < -threshold)
                    expected = expected > threshold ? 2.0 * threshold - expected : -2.0 * threshold - expected;
                const float actual = mirror::processRepeated(x, threshold, strength);
                near(actual, static_cast<float>(expected));
                near(mirror::processRepeated(-x, threshold, strength), -actual);
                if (std::abs(actual) > threshold) return 1;
            }
    for (float sign : {-1.0f, 1.0f})
    {
        near(mirror::processRepeated(sign * 1.25f, 0.5f, 1), -sign * 0.25f);
        near(mirror::processRepeated(sign * 2.25f, 0.5f, 1), sign * 0.25f);
        near(mirror::processRepeated(sign * 8, 0.5f, 2), -sign * 0.5f);
        for (float x : {0.5f, 1.5f, 2.5f, 3.5f})
            for (float adjacent : {std::nextafter(x, 0.0f), x, std::nextafter(x, 10.0f)})
            {
                const auto actual = mirror::processRepeated(sign * adjacent, 0.5f, 1);
                if (!std::isfinite(actual) || std::abs(actual) > 0.5f) return 1;
            }
        const auto huge = mirror::processRepeated(sign * std::numeric_limits<float>::max(), 0.001f, 2);
        if (!std::isfinite(huge) || std::abs(huge) > 0.001f) return 1;
    }
    std::cout << "Engine tests passed\n";
}
