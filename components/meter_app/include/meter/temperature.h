// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Temperature from the PT-1000: a task reads sensor and reference resistor in turn, all the time.

#include "meter/temperature_core.h"

namespace meter::temperature {

struct Status {
    State state = State::Off;
    float celsius = 0;   // only with Ok, as adjust.h corrects it
    float measured = 0;  // the same without the adjustment
    float ohm = pt1000::kUnknown;
};

bool start();     // after lgal::i2c::init(). false: nothing measures, whatever is connected
Status status();  // any task

}  // namespace meter::temperature
