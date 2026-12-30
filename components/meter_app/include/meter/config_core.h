// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Settings of the meter: what is connected to this device. Pure logic, host-tested
// (tests/host/test_config.cpp) and fuzzed (tests/fuzz); config.h stores them.

#include <cmath>
#include <cstdint>

#include "lgal/json.h"
#include "lgal/json_reader.h"
#include "meter/variant.h"

namespace meter::config {

// Where the EZO gets the temperature of the water from
enum class Source : uint8_t { Sensor, Fixed };
// Water of the tank: it says which side of pH 7 has to be right, and how much salt a solution has
enum class Water : uint8_t { Sea, Fresh };

// Limits of a value, NAN = none. Beyond them the meter gives an alarm (limits_core.h)
struct Range {
    float low = NAN, high = NAN;
};
// All that a meter can measure; a device only looks at its own
struct Limits {
    Range ph = {}, salinity = {}, conductivity = {}, celsius = {};
};

struct Config {
    Source source = Source::Sensor;
    float fixed_celsius = 25;    // for Source::Fixed, and when the sensor fails
    uint8_t remind_months = 12;  // to calibrate a pH probe again, 0 = no reminder
    Water water = Water::Sea;
    Limits limits = {};
};

inline constexpr float kMinCelsius = 0, kMaxCelsius = 50;
inline constexpr int kMaxMonths = 24;

// Without an EZO the temperature is all there is to measure, whatever the source says
constexpr bool uses_sensor(const Config& c, Variant v) { return v == Variant::Temp || c.source == Source::Sensor; }

bool valid(const Config& c);
// Applies the members present in v onto *out (start with the current settings). On failure *out
// stays as it is and *field names the member that is wrong.
bool parse(const lgal::JsonValue& v, Config* out, const char** field);
bool parse_water(const lgal::JsonValue& v, Water* out);  // "sea" or "fresh"
// Members into the open object
void write(lgal::Json& j, const Config& c);

}  // namespace meter::config
