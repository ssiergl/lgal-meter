// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/display/feed.h"

#include <string_view>
#include <utility>

#include "meter/condition_core.h"

namespace meter::display {
namespace {

Model::Kind kind_of(Variant v, ezo::Kind found) {
    if (v == Variant::Temp) return Model::Kind::Temp;
    if (v == Variant::Ph || (v == Variant::Unknown && found == ezo::Kind::Ph)) return Model::Kind::Ph;
    if (v == Variant::Ec || (v == Variant::Unknown && found == ezo::Kind::Ec)) return Model::Kind::Ec;
    return Model::Kind::Unknown;
}

Model::Probe state_of(probe::State s) {
    switch (s) {
        case probe::State::Off: return Model::Probe::Off;
        case probe::State::Starting: return Model::Probe::Starting;
        case probe::State::Calibrating: return Model::Probe::Calibrating;
        case probe::State::Ok: return Model::Probe::Ok;
        case probe::State::Uncalibrated: return Model::Probe::Uncalibrated;
        default: return Model::Probe::Fault;
    }
}

Model::Condition condition_of(const probe::Status& s) {
    if (!s.has_slope) return Model::Condition::Unknown;
    switch (condition::rate(s.slope)) {
        case condition::Rating::Good: return Model::Condition::Good;
        case condition::Rating::Aging: return Model::Condition::Aging;
        case condition::Rating::Worn: return Model::Condition::Worn;
        case condition::Rating::Doubtful: return Model::Condition::Doubtful;
        default: return Model::Condition::Unknown;
    }
}

Calibrating calibrating(const cal::Run& r) {
    Calibrating c;
    switch (r.state()) {
        case cal::State::Idle: return c;
        case cal::State::Preparing: c.state = Calibrating::State::Preparing; break;
        case cal::State::Waiting: c.state = Calibrating::State::Waiting; break;
        case cal::State::Storing: c.state = Calibrating::State::Storing; break;
        case cal::State::Done: c.state = Calibrating::State::Done; break;
        case cal::State::Restoring: c.state = Calibrating::State::Restoring; break;
        case cal::State::Clearing: c.state = Calibrating::State::Clearing; break;
    }
    c.step = r.at(), c.steps = r.count();
    c.dry = r.current().point == ezo::Point::Dry;
    c.solution = r.current().value;
    if (r.has_reading()) c.reading = r.reading();
    if (r.has_celsius()) c.celsius = r.celsius();
    c.steady = r.steady_percent();
    c.fits = r.fits();
    c.refused = r.failure() == cal::Failure::NotStored;
    c.can_restore = r.can_restore();
    return c;
}

}  // namespace

void fill(Model* m, Variant variant, const config::Config& c, const Readings& r, const alarms::Output& a, const cal::Run& run) {
    const probe::Status& p = r.probe;
    const bool ec = p.ezo.kind == ezo::Kind::Ec, there = probe::has_value(p.state);
    const std::string_view compared = r.limits.value;  // of the probe
    const auto reading = [&](const char* name, bool known, float value, const config::Range& limits, limits::Side side) {
        return Reading{known ? value : NAN, limits.low, limits.high, side != limits::Side::Within && (!*name || compared == name)};
    };
    m->kind = kind_of(variant, p.ezo.kind);
    m->fresh = c.water == config::Water::Fresh;
    m->probe = state_of(p.state);
    m->ph = reading("ph", there && !ec, p.value.value, c.limits.ph, r.limits.probe);
    m->salinity = reading("salinity", there && ec, p.value.salinity, c.limits.salinity, r.limits.probe);
    m->conductivity = reading("conductivity", there && ec, p.value.value, c.limits.conductivity, r.limits.probe);
    m->celsius = reading("", r.temperature.state == temperature::State::Ok, r.temperature.celsius, c.limits.celsius, r.limits.temperature);
    m->has_sensor = config::uses_sensor(c, variant);
    m->conditions = a.conditions;
    m->alarms = a.alarms;
    m->condition = condition_of(p);
    // a side that was not calibrated has exactly 100 %
    m->slope_acid = p.has_slope && p.slope.acid != 100 ? p.slope.acid : NAN;
    m->slope_base = p.has_slope && p.slope.base != 100 ? p.slope.base : NAN;
    m->offset_mv = p.has_slope && p.slope.has_offset ? p.slope.offset : NAN;
    m->k = p.k > 0 ? p.k : NAN;
    m->due = r.calibration.due;
    m->cal = calibrating(run);
}

void Day::Step::add(float v) {
    if (std::isnan(v)) return;
    sum += v, ++count;
    low = std::fmin(low, v), high = std::fmax(high, v);
}

void Day::add(int64_t utc, const history::Values& v) {
    const int64_t i = (utc - from_) * Curve::kPoints / history::kDay;
    if (utc < from_ || i >= Curve::kPoints) return;
    if (v.kind == kind_) value_[i].add(v.value), salinity_[i].add(v.salinity);
    celsius_[i].add(v.celsius);
}

void Day::write(Model* m) const {
    for (int i = 0; i < Curve::kPoints; ++i) {
        m->probe_curve.points[i] = value_[i].point();
        m->salinity_curve.points[i] = salinity_[i].point();
        m->celsius_curve.points[i] = celsius_[i].point();
    }
}

cal::Request request(const Command& c, config::Water water) {
    using Action = cal::Request::Action;
    cal::Request r;
    r.water = water;
    switch (c.what) {
        case Command::What::Store: r.action = Action::Store; break;
        case Command::What::Finish: r.action = Action::Finish; break;
        case Command::What::Cancel: r.action = Action::Cancel; break;
        default: r.action = Action::Start; break;
    }
    for (const auto& [there, point] : {std::pair{c.dry, ezo::Point::Dry}, {c.single, ezo::Point::Single}, {c.low, ezo::Point::Low},
                                       {c.mid, ezo::Point::Mid}, {c.high, ezo::Point::High}}) {
        if (there) r.points |= cal::bit(point);
    }
    return r;
}

}  // namespace meter::display
