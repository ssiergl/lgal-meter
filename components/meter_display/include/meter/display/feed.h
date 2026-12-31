// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// From what the meter knows to what the pictures show, and from what the user wants to a request. Without
// ESP-IDF, host-tested (tests/host/test_display.cpp); show.cpp has the rest.

#include "meter/cal_core.h"
#include "meter/config_core.h"
#include "meter/display/model.h"
#include "meter/history_core.h"
#include "meter/readings.h"

namespace meter::display {

// All but the curves, the dates and what every device has
void fill(Model* m, Variant variant, const config::Config& c, const Readings& r, const alarms::Output& a, const cal::Run& run);

// The curves of the last 24 hours
class Day {
public:
    // kind: which values of a probe belong to it, there may be some of an earlier EZO of the other kind
    Day(int64_t now, Model::Kind kind) : from_(now - history::kDay), kind_(kind == Model::Kind::Ec ? ezo::Kind::Ec : ezo::Kind::Ph) {}
    int64_t from() const { return from_; }
    void add(int64_t utc, const history::Values& v);
    void write(Model* m) const;

private:
    struct Step {
        float sum = 0, low = NAN, high = NAN;
        int count = 0;
        void add(float v);
        Curve::Point point() const { return {count ? sum / count : NAN, low, high}; }
    };
    int64_t from_;
    ezo::Kind kind_;
    Step value_[Curve::kPoints], salinity_[Curve::kPoints], celsius_[Curve::kPoints];
};

// What a calibration needs to know; not for Command::What::None and Setup
cal::Request request(const Command& c, config::Water water);

}  // namespace meter::display
