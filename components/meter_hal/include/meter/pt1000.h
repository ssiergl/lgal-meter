// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// PT-1000 in series with a reference resistor: two readings of the A/D converter, one across each,
// give its resistance and with it the temperature. Supply voltage, series resistor and gain of the
// converter cancel out (docs/technical.md 5.2, 6.4). Pure logic, host-tested
// (tests/host/test_pt1000.cpp).

#include <cstdint>

namespace meter::pt1000 {

// Resistors of the channel on the board
struct Divider {
    float series_ohm;     // in the loop next to PT-1000 and reference: series and supply filter resistor
    float reference_ohm;  // the only one whose tolerance counts
    float load_ohm;       // in parallel to the resistor being read: converter input and filter resistors
};

enum class State : uint8_t {
    Ok,
    Open,         // nothing connected or a broken wire: no current
    Implausible,  // outside kMinOhm..kMaxOhm: short circuit, two sensors in parallel, another type
};

inline constexpr float kMinOhm = 800;   // -51 °C
inline constexpr float kMaxOhm = 1400;  // 104 °C, close to the end of the range of the converter

inline constexpr float kUnknown = -1;  // resistance that cannot be told from the readings

struct Reading {
    State state;
    float ohm;  // or kUnknown
};

// Readings across the PT-1000 and across the reference resistor, both in the same range; the largest
// value (INT16_MAX) means beyond the range
Reading evaluate(int16_t sensor, int16_t reference, const Divider& divider);

// Callendar-Van Dusen, IEC 60751, R0 = 1000 ohm
float celsius(float ohm);

}  // namespace meter::pt1000
