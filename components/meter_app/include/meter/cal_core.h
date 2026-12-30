// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Course of a calibration (docs/technical.md 7.2): which point comes next, whether the reading
// stands still and fits the solution, and what the EZO has to do now. Pure logic, host-tested
// (tests/host/test_cal.cpp); cal.h runs it on the device, cal_json.h has its JSON.

#include <cstdint>

#include "meter/ezo_core.h"
#include "meter/trimmed_mean.h"

namespace meter::cal {

using ezo::Kind;
using ezo::Point;

enum class State : uint8_t {
    Idle,
    Preparing,  // the calibration that the EZO has is read out, to be able to give it back
    Waiting,    // for the probe in the solution of the next point, then for the user
    Storing,    // the EZO takes over this point
    Done,       // it has all points, the probe goes back into the water
    Restoring,  // given up: the EZO gets back what it had
    Clearing,   // without a calibration: only deletes the one that the EZO has
};
// "idle", "preparing", "waiting", "storing", "done", "restoring", "clearing"
const char* state_name(State s);

// Water of the tank: it says which side of pH 7 has to be right, and how much salt a solution has
enum class Water : uint8_t { Sea, Fresh };

constexpr uint8_t bit(Point p) { return static_cast<uint8_t>(1u << static_cast<unsigned>(p)); }

struct Request {
    enum class Action : uint8_t { Start, Set, Store, Cancel, Finish, Clear };
    Action action = Action::Start;
    // Start: bits of the points, or 0 for those that fit the water
    uint8_t points = 0;
    Water water = Water::Sea;
    float k = 0;  // cell constant of the conductivity probe, 0: as it is
    // Set, Store: what the bottle says, and the temperature of the solution when no sensor is in it
    enum class Celsius : uint8_t { Unchanged, Sensor, Typed };
    bool has_value = false;
    float value = 0;
    Celsius source = Celsius::Unchanged;
    float celsius = 0;
    bool force = false;  // Store: do not wait until the reading stands still
};

enum class Error : uint8_t {
    None,
    InvalidPoints,  // not for this EZO, or without the first one although the EZO is not calibrated
    InvalidValue,   // no solution for this point
    InvalidK,       // not for this EZO, or without a new calibration from the beginning
    NoEzo,
    Running,
    NotRunning,
    Busy,      // the EZO still works on the last request
    Updating,  // a firmware update is running
    PointsMissing,
    AllStored,
    NoTemperature,
    NotSteady,
    WrongSolution,  // the reading is too far from the value
};
struct ErrorText {
    const char* code;
    const char* message;  // with "invalid_param" the member that is wrong
};
ErrorText error_text(Error e);
constexpr bool is_invalid(Error e) { return e >= Error::InvalidPoints && e <= Error::InvalidK; }  // the request itself

// Why the last calibration did not come to its end, or what went wrong with the last point
enum class Failure : uint8_t {
    None,
    NotStored,    // the EZO did not take over the point
    NotRestored,  // given up, but the EZO could not get back what it had
    NotCleared,
    Forgotten,    // nobody went on for half an hour
    Interrupted,  // the device was restarted in the middle
};
// "not_stored", "not_restored", "not_cleared", "forgotten", "interrupted"; nullptr for None
const char* failure_name(Failure f);

// Conductivity of a solution at this temperature, from the one at 25 °C that is on its bottle
float at_celsius(float us_cm, float celsius);

struct Step {
    Point point = Point::Mid;
    float value = 0;  // of the solution: pH at its temperature, or conductivity at 25 °C in µS/cm
    bool stored = false;
};

// For how long has a value been within a narrow band?
class Steady {
public:
    void add(float v, float band, uint32_t now_ms);
    void clear() { any_ = false; }
    uint32_t ms() const { return any_ ? last_ - since_ : 0; }

private:
    bool any_ = false;
    float low_ = 0, high_ = 0;
    uint32_t since_ = 0, last_ = 0;
};

class Run {
public:
    static constexpr int kSteps = 3;
    static constexpr int kFirst = 4;                          // readings before there is a value
    static constexpr int kConfirm = 3;                        // so many missing in a row and it is gone
    static constexpr uint32_t kSteadyMs = 30 * 1000;          // the reading has to stand still for so long
    static constexpr uint32_t kForgottenMs = 30 * 60 * 1000;  // then it ends by itself

    // From the user. kind: the EZO that is ready, None = there is none; points: how many it has
    Error request(const Request& r, Kind kind, int points, uint32_t now_ms);
    // After a restart in the middle of a calibration: the EZO gets back what it had
    void resume();

    // What the EZO has done
    void prepared(bool can_restore);
    void stored(bool ok);
    void restored(bool ok);
    void cleared(bool ok);
    void add(float reading, uint32_t now_ms);
    void no_reading();
    // The temperature sensor. It only counts when the user has not typed in a temperature
    void sensor(bool valid, float celsius, uint32_t now_ms);
    void tick(uint32_t now_ms);  // gives up when nobody goes on

    State state() const { return state_; }
    Kind kind() const { return kind_; }
    Failure failure() const { return failure_; }
    bool can_restore() const { return can_restore_; }
    // Somebody is calibrating, and a restart would cost the points. When the EZO gets its old calibration
    // back it does not: that goes on after it, and it can take for ever when the EZO is gone.
    bool busy() const { return state_ != State::Idle && state_ != State::Restoring; }
    int count() const { return count_; }  // steps
    int at() const { return at_; }        // the current one; count() when all are stored
    const Step& step(int i) const { return steps_[i]; }
    const Step& current() const { return steps_[at_ < kSteps ? at_ : kSteps - 1]; }

    float k() const { return k_; }  // to be stored with the dry probe, 0: as it is
    // What the solution of the current point has at its temperature. This is the value for the EZO.
    float expected() const;

    bool has_reading() const { return value_.count() >= kFirst; }
    float reading() const { return value_.value(); }
    bool fits() const { return has_reading() && fits(reading()); }
    bool fits(float reading) const;  // can it be one of the current solution?
    int steady_percent() const;      // 100: it stands still
    bool has_celsius() const { return typed_ || sensor_; }
    bool typed() const { return typed_; }
    float celsius() const { return typed_ ? typed_celsius_ : sensor_celsius_; }

    // The temperature that the EZO works with. An EZO EC has to calibrate without compensation.
    float compensation() const { return has_celsius() && kind_ != Kind::Ec ? celsius() : 25; }
    // Is this what the EZO has to show when it has taken over the current point?
    bool confirms(float reading) const;

private:
    Error start(const Request& r, Kind kind, int points);
    Error set(const Request& r);
    Error store(const Request& r);
    void give_up(Failure why);
    void next_solution();
    bool dry() const { return current().point == Point::Dry; }
    float band() const;

    State state_ = State::Idle;
    Kind kind_ = Kind::None;
    Failure failure_ = Failure::None;
    Step steps_[kSteps];
    int count_ = 0, at_ = 0;
    float k_ = 0;
    float low_ratio_ = 1;  // reading to expected value in the solution of Point::Low
    bool can_restore_ = false;
    bool changed_ = false;  // the EZO no longer has what it had
    uint32_t request_ms_ = 0;
    TrimmedMean value_;
    int missing_ = 0;  // readings in a row
    Steady steady_, steady_celsius_;
    bool typed_ = false, sensor_ = false;
    float typed_celsius_ = 0, sensor_celsius_ = 0;
};

}  // namespace meter::cal
