// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// From single readings of the EZO to a steady value with a state, and the temperature it
// compensates with. Pure logic, host-tested (tests/host/test_probe.cpp); probe.cpp measures.

#include <cstdint>

#include "meter/config_core.h"
#include "meter/ezo_core.h"
#include "meter/trimmed_mean.h"

namespace meter::probe {

enum class State : uint8_t {
    Off,           // not measured: no supply, or a device without EZO
    Starting,      // no value yet
    Calibrating,   // the probe is not in the water (cal.h)
    Ok,
    Uncalibrated,  // there is a value, but the EZO has not been calibrated: do not trust it
    Implausible,   // no value of a probe in water: not connected, dry or broken
    WrongEzo,      // the EZO is not the one for this device (variant.h)
    NoEzo,         // no EZO answers
};

// "off", "starting", "calibrating", "ok", "uncalibrated", "implausible", "wrong_ezo", "no_ezo"
const char* state_name(State s);
constexpr bool has_ezo(State s) { return s != State::Off && s < State::WrongEzo; }  // one that it can use
constexpr bool has_value(State s) { return s == State::Ok || s == State::Uncalibrated; }
constexpr bool is_fault(State s) { return s >= State::Uncalibrated; }

// Could a probe in the water of an aquarium or in a calibration solution read this?
bool plausible(ezo::Kind kind, float value);

// Steady values from the readings. A state only changes when several readings in a row say so.
class Filter {
public:
    static constexpr int kFirst = 4;    // good readings before there is a value
    static constexpr int kConfirm = 3;  // faulty ones in a row before the value is dropped

    // An EZO was found, with so many calibrated points
    void found(ezo::Kind kind, int points);
    void add(const ezo::Reading& r);
    void failed();  // it gave no usable answer
    void lost();    // no EZO found
    void wrong() { state_ = State::WrongEzo; }  // one was found that is not for this device

    State state() const { return state_; }
    float value() const { return value_.value(); }  // these two only with has_value()
    float salinity() const { return salinity_.value(); }

private:
    void fault(State s);

    State state_ = State::Starting;
    ezo::Kind kind_ = ezo::Kind::None;
    bool calibrated_ = false;
    TrimmedMean value_, salinity_;
    int faults_ = 0;
};

// Temperature for the compensation (docs/technical.md 5.3): the sensor, for some time its last
// value when it fails, then the fixed one of the settings
class Compensation {
public:
    enum class Source : uint8_t { Sensor, Last, Fixed };
    static constexpr uint32_t kHoldMs = 15 * 60 * 1000;  // water changes slowly

    // valid: the sensor has a value
    void update(const config::Config& c, bool valid, float celsius, uint32_t now_ms);
    float celsius() const { return celsius_; }
    Source source() const { return source_; }

private:
    float celsius_ = config::Config{}.fixed_celsius;
    Source source_ = Source::Fixed;
    uint32_t last_ms_ = 0;
};
const char* source_name(Compensation::Source s);  // "sensor", "last", "fixed"

}  // namespace meter::probe
