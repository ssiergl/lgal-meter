// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// pH or conductivity from the EZO: a task looks for it and takes a reading every 2 s, compensated
// with the temperature of temperature.h. It also carries out a calibration (cal.h). A device without
// an EZO (variant.h) has no such task, its state is always Off.

#include "meter/ezo.h"
#include "meter/probe_core.h"

namespace meter::probe {

struct Status {
    State state = State::Off;
    ezo::Info ezo;       // the last one found; a wrong one only as long as it is there
    int points = 0;      // calibrated
    bool has_slope = false;
    ezo::Slope slope;    // only a calibrated EZO pH has one
    float k = 0;         // cell constant, only an EZO EC has one
    ezo::Reading value;  // only with has_value(state)
    float compensation = 25;
    Compensation::Source source = Compensation::Source::Fixed;
};

bool start();     // false: nothing measures, whatever is connected
Status status();  // any task

}  // namespace meter::probe
