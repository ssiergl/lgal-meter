// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// From single readings of the PT-1000 to a steady value with a state. Pure logic, host-tested
// (tests/host/test_temperature.cpp); temperature.cpp measures.

#include <cstdint>

#include "meter/pt1000.h"
#include "meter/trimmed_mean.h"

namespace meter::temperature {

enum class State : uint8_t {
    Off,          // not measured: no supply, or a fixed temperature is set
    Starting,     // no value yet
    Ok,
    Calibrating,  // the sensor is in a solution, together with the probe
    NoSensor,     // nothing connected or a broken wire
    Implausible,  // no resistance of a PT-1000 between -51 and 104 °C
    NoConverter,  // the A/D converter does not answer
};

const char* state_name(State s);  // "off", "starting", "ok", "calibrating", "no_sensor", "implausible", "no_converter"
// There should be a value, but there is none
constexpr bool is_fault(State s) { return s >= State::NoSensor; }
// What the state of the sensor means for the water of the tank: during a calibration it measures the solution
constexpr State of_water(State sensor, bool calibrating) { return calibrating && sensor == State::Ok ? State::Calibrating : sensor; }

// Steady value from the readings. A state only changes when several readings in a row say so.
class Filter {
public:
    static constexpr int kFirst = 4;    // good readings before there is a value
    static constexpr int kConfirm = 3;  // faulty ones in a row before the value is dropped

    void add(const pt1000::Reading& r);
    void failed();  // the converter did not answer

    State state() const { return state_; }
    float ohm() const { return ohm_; }  // Ok: the mean; Implausible: the last reading; or kUnknown

private:
    void fault(State s, float ohm);

    State state_ = State::Starting;
    float ohm_ = pt1000::kUnknown;
    TrimmedMean mean_;
    int faults_ = 0;
};

}  // namespace meter::temperature
