// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Temperature channel of board m1v1, calculated from its schematic (hardware/m1v1/pcb/v1.0,
// docs/technical.md 6.4): what reaches the inputs of the A/D converter.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rtd {

constexpr double kOpen = 1e12;  // nothing connected

constexpr double parallel(double a, double b) { return a * b / (a + b); }

struct Raw {
    int16_t sensor, reference;
};

// Steps of the converter (range ±0.512 V) with this resistance at the sockets. It loads the resistor
// it reads with its input (typically 710 kohm) behind two filter resistors (1 kohm each).
inline Raw read(double sensor, double supply = 3.3, double input = 710e3) {
    constexpr double kFilter = 100, kSeries = 6800, kReference = 1000;  // R201, R202, R203
    const double load = input + 2 * 1000, share = input / load;         // R204-R207
    const auto raw = [](double volts) {
        return static_cast<int16_t>(std::clamp(std::round(volts / 0.512 * 32768), -32768.0, 32767.0));
    };
    const double s = parallel(sensor, load), r = parallel(kReference, load);
    return {raw(supply * s / (kFilter + kSeries + s + kReference) * share),
            raw(supply * r / (kFilter + kSeries + sensor + r) * share)};
}

}  // namespace rtd
