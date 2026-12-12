#include "../TravelerWoW112Dll/turning_math.h"
#include <cassert>
#include <iostream>

int main() {
    const float degree = TurningMath::tau / 360.0f;
    const float limit = 0.6f * degree;
    float angle = 0;
    for (int i = 0; i < 25; ++i) {
        const float next = TurningMath::advance(angle, 15 * degree, 0.020f);
        assert(std::fabs(TurningMath::difference(next, angle)) <= limit + 0.000001f);
        angle = next;
    }
    assert(std::fabs(angle - 15 * degree) < 0.00001f);
    const float wrapped = TurningMath::advance(359 * degree, degree, 0.020f);
    assert(TurningMath::difference(wrapped, 359 * degree) > 0);
    const float reverse = TurningMath::advance(degree, 359 * degree, 0.020f);
    assert(TurningMath::difference(reverse, degree) < 0);
    assert(TurningMath::advance(angle, angle, 0.020f) == angle);
    assert(TurningMath::advance(angle, 0, 0) == angle);
    assert(std::fabs(TurningMath::difference(TurningMath::advance(0, 3, 5), 0)) <= limit + 0.000001f);
    const float shortTick = TurningMath::advance(0, 3, 0.005f);
    assert(std::fabs(shortTick - 0.15f * degree) < 0.000001f);
    std::cout << "Turning math checks passed\n";
    for (float speed : {30.0f, 60.0f, 90.0f}) {
        float value = 0;
        for (int i = 0; i < 50; ++i) value = TurningMath::advance(value, 90 * degree, 0.020f, speed);
        assert(std::fabs(value - speed * degree) < 0.0001f);
    }
}
