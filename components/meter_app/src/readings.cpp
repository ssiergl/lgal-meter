// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/readings.h"

#include "lgal/supply.h"
#include "lgal/timesync.h"
#include "meter/condition.h"
#include "meter/config.h"

namespace meter {

Readings readings() {
    Readings r;
    r.probe = probe::status();
    r.temperature = temperature::status();
    r.temperature.state = temperature::of_water(r.temperature.state, r.probe.state == probe::State::Calibrating);
    r.limits = limits::status();
    r.calibration.at = condition::calibrated_at(r.probe.ezo.kind, r.probe.points);
    lgal::tz::Zone zone;
    lgal::tz::parse(lgal::timesync::timezone(), &zone);
    r.calibration.due_at = condition::due_at(r.probe.ezo.kind, r.calibration.at, config::get().remind_months, zone);
    const auto time = lgal::timesync::status();
    r.calibration.due = r.calibration.due_at && time.valid && time.utc >= r.calibration.due_at;
    return r;
}

alarms::Output alarms_of(const Readings& r) {
    const auto time = lgal::timesync::status();
    return alarms::evaluate({lgal::supply::state(), time.valid, time.rtc_ok, r.probe.state, r.temperature.state, r.limits});
}

}  // namespace meter
