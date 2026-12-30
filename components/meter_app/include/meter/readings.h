// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// All that the meter knows right now about the water and its probe, for whoever shows it.

#include <cstdint>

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
};

Readings readings();  // any task

}  // namespace meter
