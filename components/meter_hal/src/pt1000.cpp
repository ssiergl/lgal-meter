// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/pt1000.h"

#include <algorithm>
#include <cmath>

namespace meter::pt1000 {
namespace {
// About 30 mV of 512 mV across the reference resistor. A PT-1000 leaves more than 350 mV there, below
// this the loop has more than 100 kohm.
constexpr int16_t kNoCurrent = 2000;
}  // namespace

Reading evaluate(int16_t sensor, int16_t reference, const Divider& d) {
    const bool beyond = sensor == INT16_MAX;
    if (reference < kNoCurrent) return {beyond ? State::Open : State::Implausible, kUnknown};
    if (beyond || reference == INT16_MAX) return {State::Implausible, kUnknown};
    // a short circuit may read slightly below 0
    float ohm = d.reference_ohm * static_cast<float>(std::max<int16_t>(sensor, 0)) / static_cast<float>(reference);
    // The converter loads the resistor it reads. For two equal resistors that cancels out, otherwise
    // this share remains (0.1 ohm at 25 °C, 0.03 °C).
    ohm *= 1 + d.series_ohm * (ohm - d.reference_ohm) / (d.load_ohm * (d.series_ohm + ohm + d.reference_ohm));
    return {ohm >= kMinOhm && ohm <= kMaxOhm ? State::Ok : State::Implausible, ohm};
}

float celsius(float ohm) {
    constexpr float kA = 3.9083e-3f, kB = -5.775e-7f, kC = -4.183e-12f;
    const float r = ohm / 1000 - 1;
    // r = A t + B t², solved without the difference of two almost equal numbers
    float t = 2 * r / (kA + std::sqrt(kA * kA + 4 * kB * r));
    if (r >= 0) return t;
    // below 0 °C the standard adds C (t - 100) t³: small, two steps of Newton's method are plenty
    for (int i = 0; i < 2; ++i) {
        const float f = t * (kA + t * (kB + kC * t * (t - 100))) - r;
        t -= f / (kA + t * (2 * kB + kC * t * (4 * t - 300)));
    }
    return t;
}

}  // namespace meter::pt1000
