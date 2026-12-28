// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/probe_core.h"

namespace meter::probe {

const char* state_name(State s) {
    switch (s) {
        case State::Off: return "off";
        case State::Starting: return "starting";
        case State::Calibrating: return "calibrating";
        case State::Ok: return "ok";
        case State::Uncalibrated: return "uncalibrated";
        case State::Implausible: return "implausible";
        case State::WrongEzo: return "wrong_ezo";
        case State::NoEzo: return "no_ezo";
    }
    return "off";
}

bool plausible(ezo::Kind kind, float value) {
    // buffers go from pH 4 to 10; an open or broken input drifts to an end of the scale
    if (kind == ezo::Kind::Ph) return value >= 2 && value <= 12;
    return value > 0;  // conductivity of a dry or missing probe is 0
}

void Filter::found(ezo::Kind kind, int points) {
    kind_ = kind;
    calibrated_ = points > 0;
    faults_ = 0;
    value_.clear();
    salinity_.clear();
    state_ = kind == ezo::Kind::Other ? State::WrongEzo : State::Starting;
}

void Filter::add(const ezo::Reading& r) {
    if (!plausible(kind_, r.value)) return fault(State::Implausible);
    faults_ = 0;
    value_.add(r.value);
    salinity_.add(r.salinity);
    if (value_.count() >= kFirst) state_ = calibrated_ ? State::Ok : State::Uncalibrated;
}

void Filter::failed() { fault(State::NoEzo); }

void Filter::lost() {
    faults_ = kConfirm;
    fault(State::NoEzo);
}

void Filter::fault(State s) {
    if (faults_ < kConfirm) ++faults_;
    if (faults_ < kConfirm) return;
    value_.clear();
    salinity_.clear();
    state_ = s;
}

void Compensation::update(const config::Config& c, bool valid, float celsius, uint32_t now_ms) {
    if (!config::uses_sensor(c)) {
        source_ = Source::Fixed;
    } else if (valid) {
        celsius_ = celsius;
        last_ms_ = now_ms;
        source_ = Source::Sensor;
    } else if (source_ == Source::Sensor) {
        source_ = Source::Last;
    }
    if (source_ == Source::Last && now_ms - last_ms_ > kHoldMs) source_ = Source::Fixed;
    if (source_ == Source::Fixed) celsius_ = c.fixed_celsius;
}

const char* source_name(Compensation::Source s) {
    switch (s) {
        case Compensation::Source::Sensor: return "sensor";
        case Compensation::Source::Last: return "last";
        case Compensation::Source::Fixed: return "fixed";
    }
    return "fixed";
}

}  // namespace meter::probe
