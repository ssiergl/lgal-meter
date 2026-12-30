// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/temperature_core.h"

namespace meter::temperature {

const char* state_name(State s) {
    switch (s) {
        case State::Off: return "off";
        case State::Starting: return "starting";
        case State::Ok: return "ok";
        case State::Calibrating: return "calibrating";
        case State::NoSensor: return "no_sensor";
        case State::Implausible: return "implausible";
        case State::NoConverter: return "no_converter";
    }
    return "off";
}

void Filter::add(const pt1000::Reading& r) {
    if (r.state == pt1000::State::Open) return fault(State::NoSensor, r.ohm);
    if (r.state == pt1000::State::Implausible) return fault(State::Implausible, r.ohm);
    faults_ = 0;
    mean_.add(r.ohm);
    if (mean_.count() < kFirst) return;
    ohm_ = mean_.value();
    state_ = State::Ok;
}

void Filter::failed() { fault(State::NoConverter, pt1000::kUnknown); }

void Filter::fault(State s, float ohm) {
    if (faults_ < kConfirm) ++faults_;
    if (faults_ < kConfirm) return;
    mean_.clear();
    state_ = s;
    ohm_ = ohm;
}

}  // namespace meter::temperature
