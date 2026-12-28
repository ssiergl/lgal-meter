// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Settings of the meter: what is connected to this device. Pure logic, host-tested
// (tests/host/test_config.cpp) and fuzzed (tests/fuzz); config.h stores them.

#include <cstdint>

#include "lgal/json.h"
#include "lgal/json_reader.h"

namespace meter::config {

// Where the EZO gets the temperature of the water from
enum class Source : uint8_t { Sensor, Fixed };

struct Config {
    bool temperature_only = false;  // LGAL Meter Temp: there is no EZO
    Source source = Source::Sensor;
    float fixed_celsius = 25;       // for Source::Fixed, and when the sensor fails
    uint8_t remind_months = 12;     // to calibrate a pH probe again, 0 = no reminder
};

inline constexpr float kMinCelsius = 0, kMaxCelsius = 50;
inline constexpr int kMaxMonths = 24;

constexpr bool uses_probe(const Config& c) { return !c.temperature_only; }
constexpr bool uses_sensor(const Config& c) { return c.temperature_only || c.source == Source::Sensor; }

bool valid(const Config& c);
// Applies the members present in v onto *out (start with the current settings). On failure *out
// stays as it is and *field names the member that is wrong.
bool parse(const lgal::JsonValue& v, Config* out, const char** field);
// Members into the open object
void write(lgal::Json& j, const Config& c);

}  // namespace meter::config
