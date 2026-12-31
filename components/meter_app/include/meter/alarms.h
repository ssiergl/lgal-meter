// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// What the meter has to report: alarm (the light blinks red) or warning (yellow), and why. Home Assistant
// gets the same (lgal::start::status_light), and the web UI. Pure logic, host-tested (tests/host/test_alarms.cpp).

#include <string>
#include <vector>

#include "lgal/supply_core.h"
#include "meter/limits_core.h"
#include "meter/probe_core.h"
#include "meter/temperature_core.h"

namespace meter::alarms {

struct Input {
    lgal::supply::State supply = lgal::supply::State::Ok;
    bool time_valid = true;
    bool rtc_ok = true;  // the clock module answers
    probe::State probe = probe::State::Ok;
    temperature::State temperature = temperature::State::Ok;
    limits::Status limits = {};
};

struct Output {
    bool critical = false;
    bool warning = false;
    // "supply_missing", "supply_low", "rtc_fault" as in the doser, "time_invalid", the value that is beyond a limit:
    // "ph_low", "salinity_high", "conductivity_low", "temperature_high", and the name of the state of a faulty probe
    // or temperature: "probe_no_ezo", "temperature_no_sensor"
    std::vector<std::string> conditions;
    size_t alarms = 0;  // so many of them, at the front, are alarms, the others warnings
};

Output evaluate(const Input& in);

}  // namespace meter::alarms
