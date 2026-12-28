// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/cal_core.h"

#include <cmath>

namespace meter::cal {

namespace {
// Points in the order in which the EZO wants them, with the usual solution and what is possible
struct Solution {
    Point point;
    float value, min, max;
};
constexpr Solution kPh[] = {
    {Point::Mid, 7, 6, 8},
    {Point::Low, 4, 1, 6},
    {Point::High, 10, 8, 13},
};

const Solution* solution(Point p) {
    for (const auto& s : kPh)
        if (s.point == p) return &s;
    return nullptr;
}

constexpr float kBandPh = 0.01f, kBandCelsius = 0.1f;
}  // namespace

const char* state_name(State s) {
    switch (s) {
        case State::Idle: return "idle";
        case State::Preparing: return "preparing";
        case State::Waiting: return "waiting";
        case State::Storing: return "storing";
        case State::Done: return "done";
        case State::Restoring: return "restoring";
        case State::Clearing: return "clearing";
    }
    return "idle";
}

const char* failure_name(Failure f) {
    switch (f) {
        case Failure::None: return nullptr;
        case Failure::NotStored: return "not_stored";
        case Failure::NotRestored: return "not_restored";
        case Failure::NotCleared: return "not_cleared";
        case Failure::Forgotten: return "forgotten";
        case Failure::Interrupted: return "interrupted";
    }
    return nullptr;
}

ErrorText error_text(Error e) {
    switch (e) {
        case Error::None: break;
        case Error::InvalidPoints: return {"invalid_param", "points"};
        case Error::InvalidValue: return {"invalid_param", "value"};
        case Error::NoEzo: return {"no_ezo", "There is no EZO that can be calibrated"};
        case Error::Running: return {"calibration_running", "A calibration is running"};
        case Error::NotRunning: return {"no_calibration", "No calibration is running"};
        case Error::Busy: return {"busy", "The EZO is still working on the last request"};
        case Error::PointsMissing: return {"points_missing", "Not all points are stored yet"};
        case Error::AllStored: return {"all_stored", "All points are stored"};
        case Error::NoTemperature: return {"no_temperature", "No sensor: give the temperature of the solution (celsius)"};
        case Error::NotSteady: return {"not_steady", "The reading is still moving"};
        case Error::WrongSolution: return {"wrong_solution", "The reading is too far from the value of the solution"};
    }
    return {"", ""};
}

void Steady::add(float v, float band, uint32_t now_ms) {
    low_ = std::fmin(low_, v);
    high_ = std::fmax(high_, v);
    if (!any_ || high_ - low_ > band) {
        any_ = true;
        low_ = high_ = v;
        since_ = now_ms;
    }
    last_ = now_ms;
}

Error Run::request(const Request& r, Kind kind, int points, uint32_t now_ms) {
    using Action = Request::Action;
    request_ms_ = now_ms;
    if (r.action == Action::Start || r.action == Action::Clear) {
        if (state_ != State::Idle) return Error::Running;
        if (kind != Kind::Ph) return Error::NoEzo;
        if (r.action == Action::Start) return start(r, kind, points);
        *this = {};
        state_ = State::Clearing;
        kind_ = kind;
        return Error::None;
    }
    if (state_ == State::Idle || state_ == State::Clearing) return Error::NotRunning;
    // until the first point is stored nothing has happened to the EZO
    if (state_ != State::Waiting && state_ != State::Done && !(r.action == Action::Cancel && state_ == State::Preparing))
        return Error::Busy;
    if (r.action == Action::Cancel) {
        give_up(Failure::None);
        return Error::None;
    }
    if (r.action == Action::Finish) {
        if (state_ != State::Done) return Error::PointsMissing;
        state_ = State::Idle;
        return Error::None;
    }
    if (state_ == State::Done) return Error::AllStored;
    return r.action == Action::Set ? set(r) : store(r);
}

Error Run::start(const Request& r, Kind kind, int points) {
    const uint8_t wanted = r.points ? r.points : bit(Point::Mid) | bit(r.water == Water::Sea ? Point::High : Point::Low);
    // the EZO starts from pH 7; after that a single point can be repeated
    if (!(wanted & bit(Point::Mid)) && points < 1) return Error::InvalidPoints;
    Run next;
    uint8_t known = 0;
    for (const auto& s : kPh) {
        known |= bit(s.point);
        if (wanted & bit(s.point)) next.steps_[next.count_++] = {s.point, s.value, false};
    }
    if (wanted & ~known) return Error::InvalidPoints;
    next.state_ = State::Preparing;
    next.kind_ = kind;
    next.request_ms_ = request_ms_;
    *this = next;
    return Error::None;
}

Error Run::set(const Request& r) {
    if (r.has_value) {
        const Solution* s = solution(current().point);
        if (!s || !(r.value >= s->min && r.value <= s->max)) return Error::InvalidValue;
        steps_[at_].value = r.value;
    }
    if (r.source != Request::Celsius::Unchanged) typed_ = r.source == Request::Celsius::Typed;
    if (r.source == Request::Celsius::Typed) typed_celsius_ = r.celsius;
    return Error::None;
}

Error Run::store(const Request& r) {
    if (const Error e = set(r); e != Error::None) return e;
    if (!has_celsius()) return Error::NoTemperature;
    if (!has_reading() || (!r.force && steady_percent() < 100)) return Error::NotSteady;
    if (!fits()) return Error::WrongSolution;
    failure_ = Failure::None;
    changed_ = true;
    state_ = State::Storing;
    return Error::None;
}

void Run::resume() {
    *this = {};
    state_ = State::Restoring;
    failure_ = Failure::Interrupted;
    can_restore_ = true;
}

void Run::give_up(Failure why) {
    failure_ = why;
    state_ = State::Idle;
    if (!changed_) return;
    if (can_restore_) state_ = State::Restoring;
    else failure_ = Failure::NotRestored;
}

void Run::prepared(bool can_restore) {
    if (state_ != State::Preparing) return;
    can_restore_ = can_restore;
    state_ = State::Waiting;
    next_solution();
}

void Run::stored(bool ok) {
    if (state_ != State::Storing) return;
    if (ok) steps_[at_++].stored = true;
    else failure_ = Failure::NotStored;
    state_ = at_ == count_ ? State::Done : State::Waiting;
    next_solution();
}

void Run::restored(bool ok) {
    if (state_ != State::Restoring) return;
    state_ = State::Idle;
    if (!ok) failure_ = Failure::NotRestored;
}

void Run::cleared(bool ok) {
    if (state_ != State::Clearing) return;
    state_ = State::Idle;
    if (!ok) failure_ = Failure::NotCleared;
}

void Run::next_solution() {
    value_.clear();
    steady_.clear();
    missing_ = 0;
}

void Run::add(float reading, uint32_t now_ms) {
    if (state_ != State::Waiting && state_ != State::Done) return;
    missing_ = 0;
    value_.add(reading);
    if (has_reading()) steady_.add(value_.value(), kBandPh, now_ms);
}

void Run::no_reading() {
    if (++missing_ >= kConfirm) next_solution();
}

void Run::sensor(bool valid, float celsius, uint32_t now_ms) {
    sensor_ = valid;
    if (!valid) return;
    sensor_celsius_ = celsius;
    steady_celsius_.add(celsius, kBandCelsius, now_ms);
}

void Run::tick(uint32_t now_ms) {
    if (now_ms - request_ms_ < kForgottenMs) return;
    if (state_ == State::Done) state_ = State::Idle;
    if (state_ == State::Preparing || state_ == State::Waiting) give_up(Failure::Forgotten);
}

int Run::steady_percent() const {
    uint32_t ms = steady_.ms();
    if (!typed_ && steady_celsius_.ms() < ms) ms = steady_celsius_.ms();
    return ms >= kSteadyMs ? 100 : static_cast<int>(ms * 100 / kSteadyMs);
}

// In pH 7 a probe shows up to 1 pH too much or too little. On both sides of it the slope counts:
// no probe that can still be used has less than 70 % of the ideal one, and none has much more.
bool Run::fits(float reading) const {
    const float value = current().value;
    if (current().point == Point::Mid) return std::fabs(reading - value) <= 1;
    const float slope = (reading - 7) / (value - 7);
    return slope >= 0.7f && slope <= 1.2f;
}

// Before firmware 2.13 an EZO pH takes every buffer for one of 25 °C, then it is a little off
bool Run::confirms(float reading) const {
    const float value = current().value;
    return std::fabs(reading - value) <= 0.1f + std::fabs((value - 7) * (compensation() - 25)) / 298;
}

}  // namespace meter::cal
