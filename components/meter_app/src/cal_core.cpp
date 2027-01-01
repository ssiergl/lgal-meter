// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/cal_core.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace meter::cal {

namespace {
// Points in the order in which the EZO wants them, with the usual solutions and what is possible
struct Solution {
    Kind kind;
    Point point;
    float sea, fresh, min, max;
};
constexpr Solution kSolutions[] = {
    {Kind::Ph, Point::Mid, 7, 7, 6, 8},
    {Kind::Ph, Point::Low, 4, 4, 1, 6},
    {Kind::Ph, Point::High, 10, 10, 8, 13},
    {Kind::Ec, Point::Dry, 0, 0, 0, 0},
    {Kind::Ec, Point::Single, 53000, 1413, 10, 500000},  // 53 mS/cm: sea water with 35 PSU
    {Kind::Ec, Point::Low, 12880, 84, 10, 500000},
    {Kind::Ec, Point::High, 80000, 1413, 10, 500000},
};

// Sets of points that make a calibration. Without the first one they only change the one that is there.
bool possible(Kind kind, uint8_t wanted, bool calibrated) {
    const uint8_t first = kind == Kind::Ph ? bit(Point::Mid) : bit(Point::Dry);
    if (!(wanted & first) && !calibrated) return false;
    const uint8_t rest = wanted & static_cast<uint8_t>(~first), both = bit(Point::Low) | bit(Point::High);
    if (kind == Kind::Ph) return !(rest & static_cast<uint8_t>(~both));
    return rest == bit(Point::Single) || rest == both;
}

constexpr float kBandCelsius = 0.1f;
constexpr float kDry = 100;  // µS/cm, what a dry probe shows at most before it is calibrated

// How the pH of a solution changes with the temperature: with d °C more than 25 by a * d + b * d². Solutions with the
// same pH are mostly made of the same, so one curve does for all makers: at pH 4, 7, 9 and 10 the tables of Reagecon,
// Yokogawa and AppliChem are at most 0.015 beside it between 15 and 30 °C.
struct Buffer {
    float ph, a, b;
};
constexpr Buffer kBuffers[] = {
    {4.0f, 0.0010f, 0.00003f},   {7.0f, -0.0028f, 0.00010f},  {9.0f, -0.0085f, 0.00013f},
    {10.0f, -0.0105f, 0.00007f}, {12.5f, -0.0342f, 0.00017f},
};

float change(float ph, float celsius) {
    const Buffer* next = kBuffers + 1;
    while (next + 1 < std::end(kBuffers) && ph > next->ph) ++next;
    const Buffer& last = next[-1];
    const float part = std::clamp((ph - last.ph) / (next->ph - last.ph), 0.0f, 1.0f), d = celsius - 25;
    return d * (std::lerp(last.a, next->a, part) + d * std::lerp(last.b, next->b, part));
}

// Conductivity of sea water in relation to that at 15 °C, from the practical salinity scale (PSS-78). Solutions of
// potassium chloride differ from it by less than 1 % between 15 and 35 °C.
float to_15(float t) { return 0.6766097f + t * (2.00564e-2f + t * (1.104259e-4f + t * (-6.9698e-7f + t * 1.0031e-9f))); }
}  // namespace

float at_celsius(Kind kind, float value, float bottle, float celsius) {
    if (kind == Kind::Ph) return value + change(value, celsius) - change(value, bottle);
    return value * to_15(celsius) / to_15(bottle);
}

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
        case Error::InvalidK: return {"invalid_param", "k"};
        case Error::NoEzo: return {"no_ezo", "There is no EZO that can be calibrated"};
        case Error::Running: return {"calibration_running", "A calibration is running"};
        case Error::NotRunning: return {"no_calibration", "No calibration is running"};
        case Error::Busy: return {"busy", "The EZO is still working on the last request"};
        case Error::Updating: return {"ota_in_progress", "A firmware update is running"};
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
        if (kind != Kind::Ph && kind != Kind::Ec) return Error::NoEzo;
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
    const bool sea = r.water == Water::Sea;
    uint8_t wanted = r.points;
    if (!wanted && kind == Kind::Ph) wanted = bit(Point::Mid) | bit(sea ? Point::High : Point::Low);
    if (!wanted) wanted = bit(Point::Dry) | bit(Point::Single);
    if (!possible(kind, wanted, points > 0)) return Error::InvalidPoints;
    if (r.k > 0 && !(wanted & bit(Point::Dry))) return Error::InvalidK;
    Run next;
    for (const auto& s : kSolutions)
        if (s.kind == kind && wanted & bit(s.point))
            next.steps_[next.count_++] = {s.point, sea ? s.sea : s.fresh, false, r.bottle ? r.bottle : kBottle};
    next.state_ = State::Preparing;
    next.kind_ = kind;
    next.k_ = r.k;
    next.request_ms_ = request_ms_;
    *this = next;
    return Error::None;
}

Error Run::set(const Request& r) {
    const float value = r.has_value ? r.value : current().value;
    for (const auto& s : kSolutions) {
        if (s.kind != kind_ || s.point != current().point) continue;
        if (!(value >= s.min && value <= s.max)) return Error::InvalidValue;
    }
    // two conductivities close to each other make a bad line, and the probe could still be in the first one
    if (kind_ == Kind::Ec && current().point == Point::High && value < 2 * steps_[at_ - 1].value) return Error::InvalidValue;
    steps_[at_].value = value;
    for (int i = at_; r.bottle && i < count_; ++i) steps_[i].bottle = r.bottle;  // the next one is mostly from the same maker
    if (r.source != Request::Celsius::Unchanged) typed_ = r.source == Request::Celsius::Typed;
    if (r.source == Request::Celsius::Typed) typed_celsius_ = r.celsius;
    return Error::None;
}

Error Run::store(const Request& r) {
    if (const Error e = set(r); e != Error::None) return e;
    if (!has_celsius() && !dry()) return Error::NoTemperature;
    if (steady_percent() < 100) return Error::NotSteady;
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
    if (current().point == Point::Low) low_ratio_ = reading() / expected();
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
    if (has_reading()) steady_.add(value_.value(), band(), now_ms);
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

float Run::band() const {
    if (kind_ != Kind::Ec) return 0.01f;
    return dry() ? kDry / 10 : 0.005f * reading();
}

int Run::steady_percent() const {
    uint32_t ms = steady_.ms();
    if (sensor_ && !dry() && steady_celsius_.ms() < ms) ms = steady_celsius_.ms();
    return ms >= kSteadyMs ? 100 : static_cast<int>(ms * 100 / kSteadyMs);
}

float Run::expected() const {
    const Step& s = current();
    return has_celsius() ? at_celsius(kind_, s.value, s.bottle, celsius()) : s.value;
}

bool Run::fits(float reading) const {
    const Point p = current().point;
    if (p == Point::Dry) return reading <= kDry;
    if (kind_ == Kind::Ec) {
        // probe and EZO are up to 40 % off before they are calibrated, but the same in both solutions
        const float ratio = reading / expected();
        return p == Point::High ? std::fabs(ratio / low_ratio_ - 1) <= 0.25f : std::fabs(ratio - 1) <= 0.5f;
    }
    // In pH 7 a probe shows up to 1 pH too much or too little. On both sides of it the slope counts:
    // no probe that can still be used has less than 70 % of the ideal one, and none has much more.
    if (p == Point::Mid) return std::fabs(reading - expected()) <= 1;
    const float slope = (reading - 7) / (expected() - 7);
    return slope >= 0.7f && slope <= 1.2f;
}

bool Run::confirms(float reading) const {
    const float value = expected();
    if (dry()) return reading <= kDry / 2;
    if (kind_ == Kind::Ec)  // the first of two solutions only counts together with the second one
        return current().point == Point::Low || std::fabs(reading - value) <= 0.05f * value;
    // before firmware 2.13 an EZO pH takes every buffer for one of 25 °C, then it is a little off
    return std::fabs(reading - value) <= 0.1f + std::fabs((value - 7) * (compensation() - 25)) / 298;
}

}  // namespace meter::cal
