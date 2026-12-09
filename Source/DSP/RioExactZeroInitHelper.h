#pragma once

#include <cmath>

namespace rioaudio::dsp
{
inline float snapNearZero(float value, float epsilon = 0.05f) noexcept
{
    if (std::abs(value) < epsilon)
        return 0.0f;
    return value;
}

inline double snapNearZeroD(double value, double epsilon = 0.05) noexcept
{
    if (std::abs(value) < epsilon)
        return 0.0;
    return value;
}

inline float roundToOneDecimalClean(float value) noexcept
{
    const float snapped = snapNearZero(value, 0.04f);
    const float rounded = std::round(snapped * 10.0f) / 10.0f;
    return (std::abs(rounded) < 0.001f) ? 0.0f : rounded;
}
} // namespace rioaudio::dsp
