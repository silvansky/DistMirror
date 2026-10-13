#include "MirrorEngine.h"
#include <cmath>
#include <cstdlib>
#include <iostream>

void near(float actual, float expected)
{
    if (std::abs(actual - expected) > 1.0e-6f)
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
    std::cout << "Engine tests passed\n";
}
