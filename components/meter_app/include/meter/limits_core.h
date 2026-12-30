// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Is a value beyond its limits? (docs/technical.md 7.4) Pure logic, host-tested (tests/host/test_limits.cpp);
// limits.h has what is so right now.

#include <cstdint>

#include "meter/config_core.h"
#include "meter/probe_core.h"
#include "meter/temperature_core.h"

namespace meter::limits {

enum class Side : uint8_t { Within, Low, High };
const char* side_name(Side s);  // nullptr, "low", "high"

struct Status {
    const char* value = "ph";  // what is compared of the probe: "ph", "salinity" or, in fresh water, "conductivity"
    Side probe = Side::Within;
    Side temperature = Side::Within;
};

// One value. It has to be beyond the limit for a while, so that a hand in the tank is no alarm, and to come
// back a little further than the limit, so that the alarm does not go on and off at it.
class Watch {
public:
    static constexpr uint32_t kDelayMs = 60 * 1000;

    // known: there is a value that can be relied on. back: how far within the limit the alarm ends
    Side update(bool known, float value, const config::Range& r, float back, uint32_t now_ms);

private:
    config::Range range_;
    Side side_ = Side::Within;     // what is reported
    Side beyond_ = Side::Within;   // where the value is,
    uint32_t since_ms_ = 0;        // and since when
};

// Those of the meter
class Watches {
public:
    Status update(const config::Config& c, ezo::Kind kind, probe::State probe, const ezo::Reading& value,
                  temperature::State temperature, float celsius, uint32_t now_ms);

private:
    Watch probe_, temperature_;
};

}  // namespace meter::limits
