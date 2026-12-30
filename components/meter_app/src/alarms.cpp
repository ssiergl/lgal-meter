// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/alarms.h"

#include <utility>

namespace meter::alarms {

Output evaluate(const Input& in) {
    using Supply = lgal::supply::State;
    Output o;
    const auto warn = [&o](std::string code) {
        o.warning = true;
        o.conditions.push_back(std::move(code));
    };
    if (in.supply == Supply::Missing) {
        o.critical = true;
        o.conditions.push_back("supply_missing");
    }
    if (in.supply == Supply::Low) warn("supply_low");
    // without the supply the clock module is off, not faulty
    if (!in.rtc_ok && !o.critical) warn("rtc_fault");
    if (!in.time_valid) warn("time_invalid");
    if (probe::is_fault(in.probe)) warn(std::string("probe_") + probe::state_name(in.probe));
    if (temperature::is_fault(in.temperature)) warn(std::string("temperature_") + temperature::state_name(in.temperature));
    return o;
}

}  // namespace meter::alarms
