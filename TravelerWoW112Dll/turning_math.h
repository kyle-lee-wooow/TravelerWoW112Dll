#pragma once
#include <cmath>
#include <algorithm>

namespace TurningMath {
constexpr float tau = 6.283185307179586f;
constexpr float radiansPerSecond = tau / 12.0f; // 30 degrees/second.

inline float difference(float target, float current) {
    return std::remainder(target - current, tau);
}

inline float advance(float current, float target, float seconds, float degreesPerSecond = 30.0f) {
    // A stalled dispatcher must not produce a large visible jump on recovery.
    const float elapsed = (std::max)(0.0f, (std::min)(seconds, 0.020f));
    const float limit = degreesPerSecond * tau / 360.0f * elapsed;
    const float step = (std::max)(-limit, (std::min)(difference(target, current), limit));
    float result = std::fmod(current + step, tau);
    if (result < 0) result += tau;
    if (result >= tau) result = 0;
    return result;
}
}
