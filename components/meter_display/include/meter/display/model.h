// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// All that the pictures show, and what the user can ask for with the two buttons. Plain values: on the device
// feed.cpp fills them from the meter, on a computer the preview from the answers of the mock.

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "lgal/display/device.h"

namespace meter::display {

struct Reading {
    float value = NAN;            // NAN: there is none
    float low = NAN, high = NAN;  // limits, NAN: none
    bool beyond = false;          // long enough to be an alarm
};

struct Curve {  // the last 24 hours
    static constexpr int kPoints = 96;
    struct Point {
        float mean = NAN, low = NAN, high = NAN;
    };
    Point points[kPoints];  // the newest one last
};

struct Date {
    int year = 0, month = 0, day = 0;  // year 0: not known
};

struct Calibrating {
    enum class State : uint8_t { Idle, Preparing, Waiting, Storing, Done, Restoring, Clearing };
    State state = State::Idle;
    int step = 0, steps = 0;  // from 0
    bool dry = false;
    float solution = NAN;  // what is on its bottle: pH, or µS/cm at 25 °C
    float reading = NAN, celsius = NAN;
    int steady = 0;  // percent, 100: it stands still
    bool fits = false;
    bool refused = false;  // the EZO did not store the last value
    bool can_restore = true;
};

struct Model {
    lgal::display::Device device;

    enum class Kind : uint8_t { Unknown, Ph, Ec, Temp } kind = Kind::Unknown;
    bool fresh = false;  // fresh water: only the conductivity counts, not the salinity
    enum class Probe : uint8_t { Off, Starting, Calibrating, Ok, Uncalibrated, Fault } probe = Probe::Starting;
    Reading ph, salinity, conductivity;  // PSU, µS/cm
    Reading celsius;
    bool has_sensor = true;  // false: it calculates with a fixed temperature
    Curve probe_curve, salinity_curve, celsius_curve;  // the first one: pH, or µS/cm

    // codes as in GET /api/v1/meter/state: first the alarms, then the warnings
    std::vector<std::string> conditions;
    size_t alarms = 0;

    enum class Condition : uint8_t { Unknown, Good, Aging, Worn, Doubtful } condition = Condition::Unknown;
    float slope_acid = NAN, slope_base = NAN, offset_mv = NAN, k = NAN;
    Date calibrated, next;
    bool due = false;

    Calibrating cal;
};

struct Command {
    enum class What : uint8_t { None, Start, Store, Cancel, Finish, Setup };
    What what = What::None;
    // Start: the points, as in the body of POST /api/v1/meter/cal
    bool dry = false, low = false, mid = false, high = false, single = false;
};

}  // namespace meter::display
