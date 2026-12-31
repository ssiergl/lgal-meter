// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/alarms.h"

#include <utility>

namespace meter::alarms {

Output evaluate(const Input& in) {
    using Supply = lgal::supply::State;
    Output o;
    const auto alarm = [&o](std::string code) {
        o.critical = true;
        ++o.alarms;
        o.conditions.push_back(std::move(code));
    };
    const auto warn = [&o](std::string code) {
        o.warning = true;
        o.conditions.push_back(std::move(code));
    };
    const auto limit = [&alarm](const char* value, limits::Side side) {
        if (side != limits::Side::Within) alarm(std::string(value) + "_" + limits::side_name(side));
    };
    if (in.supply == Supply::Missing) alarm("supply_missing");
    limit(in.limits.value, in.limits.probe);
    limit("temperature", in.limits.temperature);
    if (in.supply == Supply::Low) warn("supply_low");
    // without the supply the clock module is off, not faulty
    if (!in.rtc_ok && in.supply != Supply::Missing) warn("rtc_fault");
    if (!in.time_valid) warn("time_invalid");
    if (probe::is_fault(in.probe)) warn(std::string("probe_") + probe::state_name(in.probe));
    if (temperature::is_fault(in.temperature)) warn(std::string("temperature_") + temperature::state_name(in.temperature));
    return o;
}

}  // namespace meter::alarms
