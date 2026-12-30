// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// All that the meter knows right now about the water and its probe, for whoever shows it.

#include <cstdint>

#include "meter/alarms.h"
#include "meter/limits.h"
#include "meter/probe.h"
#include "meter/temperature.h"

namespace meter {

struct Calibration {
    int64_t at = 0;      // UTC, 0 = not known
    int64_t due_at = 0;  // the next one, 0 = never or not known
    bool due = false;    // its time has come
};

struct Readings {
    probe::Status probe;
    Calibration calibration;
    temperature::Status temperature;
    limits::Status limits;
};

Readings readings();  // any task

// What there is to report about them, for the light, Home Assistant and the web UI
alarms::Output alarms_of(const Readings& r);

}  // namespace meter
