// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of the course of a calibration (meter/cal_core.h) and its JSON (meter/cal_json.h).
// With the EZO: test_probe.cpp.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "meter/cal_json.h"

using namespace meter::cal;
using Action = Request::Action;
using Celsius = Request::Celsius;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

static bool near(float a, double b, double tolerance = 0.002) { return std::fabs(static_cast<double>(a) - b) <= tolerance; }

// ---------------------------------------------------------------------------
// A run with its time. The tick counter starts again at 0 in the middle of every test.
struct Bench {
    Run run;
    uint32_t now = UINT32_MAX - 100000;
    Kind kind = Kind::Ph;
    int points = 0;
    bool has_sensor = true;
    float celsius = 21;

    Error ask(Request r) { return run.request(r, kind, points, now); }
    Error ask(Action a) { return ask(Request{.action = a}); }
    Error start(uint8_t which = 0) { return ask({.action = Action::Start, .points = which}); }
    Error store(float value) {
        return ask({.action = Action::Store, .has_value = true, .value = value});
    }
    // Readings every 2 s
    void read(float value, int seconds) {
        for (int i = 0; i < seconds; i += 2) {
            now += 2000;
            run.sensor(has_sensor, celsius, now);
            run.tick(now);
            run.add(value, now);
        }
    }
    // Started, and the calibration of the EZO is saved
    static Bench waiting(uint8_t which = 0, bool can_restore = true, Kind kind = Kind::Ph) {
        Bench b;
        b.kind = kind;
        b.points = 2;
        CHECK(b.start(which) == Error::None && b.run.state() == State::Preparing);
        b.run.prepared(can_restore);
        CHECK(b.run.state() == State::Waiting);
        return b;
    }
};

static std::string steps(const Run& r) {
    std::string s;
    for (int i = 0; i < r.count(); ++i) {
        char text[32];
        std::snprintf(text, sizeof(text), "%s %.2f%s", meter::ezo::point_name(r.step(i).point),
                      static_cast<double>(r.step(i).value), r.step(i).stored ? "*" : "");
        s += (i ? ", " : "") + std::string(text);
    }
    return s;
}

static void test_names() {
    std::string names;
    for (State s : {State::Idle, State::Preparing, State::Waiting, State::Storing, State::Done, State::Restoring, State::Clearing})
        names += std::string(state_name(s)) + " ";
    CHECK(names == "idle preparing waiting storing done restoring clearing ");
    names.clear();
    for (Failure f : {Failure::NotStored, Failure::NotRestored, Failure::NotCleared, Failure::Forgotten, Failure::Interrupted})
        names += std::string(failure_name(f)) + " ";
    CHECK(names == "not_stored not_restored not_cleared forgotten interrupted " && !failure_name(Failure::None));

    std::set<std::string> codes;
    for (int e = 1; e <= static_cast<int>(Error::WrongSolution); ++e) {
        const ErrorText t = error_text(static_cast<Error>(e));
        CHECK(*t.message && *t.code && std::string(t.code).find_first_not_of("abcdefghijklmnopqrstuvwxyz_") == std::string::npos);
        CHECK((t.code == std::string("invalid_param")) == is_invalid(static_cast<Error>(e)));
        codes.insert(t.code);
    }
    CHECK(codes.size() == static_cast<size_t>(Error::WrongSolution) - 2);  // the three invalid ones have the same
}

static void test_steady() {
    std::printf("Calibrating: steady values\n");
    Steady s;
    CHECK(s.ms() == 0);
    uint32_t t = UINT32_MAX - 5000;
    for (float v : {7.000f, 7.004f, 6.996f, 7.001f, 7.005f}) s.add(v, 0.01f, t += 2000);
    CHECK(s.ms() == 8000);
    s.add(7.007f, 0.01f, t += 2000);  // 0.011 above the lowest: it starts again from here
    CHECK(s.ms() == 0);
    s.add(7.000f, 0.01f, t += 2000);
    CHECK(s.ms() == 2000);
    // slowly on, always less than the band from one to the next
    for (int i = 1; i <= 20; ++i) s.add(7.0f + 0.004f * static_cast<float>(i), 0.01f, t += 2000);
    CHECK(s.ms() <= 4000);
    s.clear();
    CHECK(s.ms() == 0);
    s.add(4, 0.01f, t += 2000);
    CHECK(s.ms() == 0);
}

static void test_start() {
    std::printf("Calibrating: points\n");
    Kind kind = Kind::Ph;
    const auto points = [&](Request r, int calibrated = 0) {
        Bench b;
        b.kind = kind;
        b.points = calibrated;
        const Error e = b.ask(r);
        CHECK((e == Error::None) == (b.run.state() == State::Preparing));
        return e == Error::None ? steps(b.run) : std::string(error_text(e).code) + " " + error_text(e).message;
    };
    CHECK(points({}) == "mid 7.00, high 10.00");
    CHECK(points({.water = Water::Fresh}) == "mid 7.00, low 4.00");
    constexpr uint8_t mid = bit(Point::Mid), low = bit(Point::Low), high = bit(Point::High);
    CHECK(points({.points = high | low | mid, .water = Water::Fresh}) == "mid 7.00, low 4.00, high 10.00");
    CHECK(points({.points = mid}) == "mid 7.00");
    // the other points without pH 7 only change a calibration that is already there
    CHECK(points({.points = high}) == "invalid_param points" && points({.points = high}, 1) == "high 10.00");
    CHECK(points({.points = low | high}, 2) == "low 4.00, high 10.00");
    for (Point p : {Point::Dry, Point::Single})
        CHECK(points({.points = static_cast<uint8_t>(mid | bit(p))}, 2) == "invalid_param points");
    CHECK(points({.k = 1}) == "invalid_param k");

    // conductivity
    kind = Kind::Ec;
    constexpr uint8_t dry = bit(Point::Dry), single = bit(Point::Single);
    CHECK(points({}) == "dry 0.00, single 53000.00");
    CHECK(points({.water = Water::Fresh, .k = 0.1f}) == "dry 0.00, single 1413.00");
    CHECK(points({.points = high | low | dry, .k = 10}) == "dry 0.00, low 12880.00, high 80000.00");
    CHECK(points({.points = dry | low | high, .water = Water::Fresh}) == "dry 0.00, low 84.00, high 1413.00");
    // without the dry probe only when it is calibrated, and then with the same cell constant
    CHECK(points({.points = single}) == "invalid_param points" && points({.points = single}, 1) == "single 53000.00");
    CHECK(points({.points = low | high}) == "invalid_param points");
    CHECK(points({.points = low | high}, 1) == "low 12880.00, high 80000.00");
    CHECK(points({.points = single, .k = 1}, 1) == "invalid_param k");
    // one solution or two, and none of those for pH
    for (int p : {+dry, +low, +high, dry | low, dry | high, low | single, dry | low | high | single, +mid, mid | high, mid | dry | single})
        CHECK(points({.points = static_cast<uint8_t>(p)}, 2) == "invalid_param points");

    Bench b;
    for (Kind k : {Kind::None, Kind::Other}) {
        b.kind = k;
        CHECK(b.start() == Error::NoEzo && b.ask(Action::Clear) == Error::NoEzo && b.run.state() == State::Idle);
    }
    for (Action a : {Action::Set, Action::Store, Action::Cancel, Action::Finish}) CHECK(b.ask(a) == Error::NotRunning);
    b.kind = Kind::Ph;
    CHECK(b.start() == Error::None && b.start() == Error::Running && b.ask(Action::Clear) == Error::Running);
}

static void test_course() {
    std::printf("Calibrating: course\n");
    Bench b;
    CHECK(b.start() == Error::None);
    for (Action a : {Action::Set, Action::Store, Action::Finish}) CHECK(b.ask(a) == Error::Busy);
    b.read(7.1f, 20);
    CHECK(!b.run.has_reading());  // nothing counts before it is saved
    b.run.prepared(true);
    CHECK(b.run.state() == State::Waiting && b.run.can_restore() && b.run.at() == 0);
    CHECK(b.ask(Action::Finish) == Error::PointsMissing);

    b.read(7.12f, 6);
    CHECK(!b.run.has_reading() && !b.run.fits() && b.store(7) == Error::NotSteady);
    b.read(7.12f, 2);
    CHECK(b.run.has_reading() && near(b.run.reading(), 7.12) && b.run.fits() && b.run.steady_percent() == 0);
    b.read(7.12f, 28);
    CHECK(b.run.steady_percent() == 93 && b.store(7) == Error::NotSteady && b.run.state() == State::Waiting);
    b.read(7.12f, 2);
    CHECK(b.run.steady_percent() == 100);
    CHECK(b.store(5.99f) == Error::InvalidValue && b.store(8.01f) == Error::InvalidValue && b.store(NAN) == Error::InvalidValue);
    CHECK(b.store(7.02f) == Error::None && b.run.state() == State::Storing && steps(b.run) == "mid 7.02, high 10.00");
    for (Action a : {Action::Set, Action::Store, Action::Cancel, Action::Finish}) CHECK(b.ask(a) == Error::Busy);
    b.read(9, 40);  // a reading that was on its way
    b.run.stored(true);
    CHECK(b.run.state() == State::Waiting && b.run.at() == 1 && steps(b.run) == "mid 7.02*, high 10.00");
    CHECK(!b.run.has_reading() && b.run.steady_percent() == 0);

    // still in the first solution
    b.read(7.02f, 60);
    CHECK(b.run.steady_percent() == 100 && !b.run.fits() && b.store(10) == Error::WrongSolution);
    b.read(9.75f, 10);  // it only settles
    CHECK(b.run.steady_percent() < 100 && b.ask(Action::Store) == Error::NotSteady);
    b.read(9.75f, 60);
    CHECK(b.ask({.action = Action::Set, .has_value = true, .value = 10.05f}) == Error::None);
    CHECK(b.ask(Action::Store) == Error::None);  // with the value that was set
    b.run.stored(true);
    CHECK(b.run.state() == State::Done && b.run.at() == 2 && steps(b.run) == "mid 7.02*, high 10.05*");
    CHECK(b.store(10) == Error::AllStored && b.ask(Action::Set) == Error::AllStored);
    b.read(8.2f, 10);
    CHECK(near(b.run.reading(), 8.2) && b.run.failure() == Failure::None);
    CHECK(b.ask(Action::Finish) == Error::None && b.run.state() == State::Idle && b.run.failure() == Failure::None);
}

static void test_temperature() {
    std::printf("Calibrating: temperature of the solution\n");
    Bench b = Bench::waiting();
    b.has_sensor = false;
    b.read(7.1f, 60);
    // only the reading has to stand still, then the temperature has to be typed in
    CHECK(!b.run.has_celsius() && near(b.run.compensation(), 25) && b.run.steady_percent() == 100);
    CHECK(b.store(7) == Error::NoTemperature);
    CHECK(b.ask({.action = Action::Set, .source = Celsius::Typed, .celsius = 19.5f}) == Error::None);
    CHECK(b.run.has_celsius() && b.run.typed() && near(b.run.celsius(), 19.5) && near(b.run.compensation(), 19.5));
    CHECK(b.ask({.action = Action::Set, .source = Celsius::None}) == Error::None && !b.run.has_celsius());
    CHECK(b.ask({.action = Action::Store, .source = Celsius::Typed, .celsius = 19.5f}) == Error::None);
    b.run.stored(true);
    CHECK(near(b.run.compensation(), 19.5));  // the next solution usually has the same

    // a sensor in the solution has to stand still as well
    b = Bench::waiting();
    for (int i = 0; i < 40; ++i) {
        b.celsius = 25 - 0.02f * static_cast<float>(i);
        b.read(7.1f, 2);
    }
    CHECK(near(b.run.celsius(), 24.22) && !b.run.typed() && b.run.steady_percent() < 50 && b.store(7) == Error::NotSteady);
    b.read(7.1f, 32);
    CHECK(b.run.steady_percent() == 100);
    // as long as it is there nothing else counts
    CHECK(b.ask({.action = Action::Set, .source = Celsius::Typed, .celsius = 22}) == Error::None);
    CHECK(near(b.run.celsius(), 24.22) && !b.run.typed());
    b.has_sensor = false;  // it fails
    b.read(7.1f, 2);
    CHECK(near(b.run.celsius(), 22) && b.run.typed() && b.run.steady_percent() == 100);
    b.has_sensor = true;
    b.read(7.1f, 2);
    CHECK(near(b.run.celsius(), 24.22) && !b.run.typed());
}

static void test_bottles() {
    std::printf("Calibrating: what is on the bottles\n");
    // pH at 10, 15, 20, 25, 30 and 35 °C, from the tables of Reagecon, Yokogawa and AppliChem
    const struct {
        int bottle;
        double ph[6];
    } kTables[] = {
        {25, {1.670, 1.672, 1.675, 1.679, 1.682, 1.688}},       {25, {3.997, 3.998, 4.001, 4.005, 4.011, 4.018}},
        {25, {6.923, 6.900, 6.881, 6.865, 6.853, 6.844}},       {25, {7.059, 7.036, 7.016, 7.000, 6.987, 6.977}},
        {25, {9.332, 9.276, 9.225, 9.180, 9.139, 9.102}},       {25, {10.179, 10.118, 10.062, 10.012, 9.966, 9.925}},
        {25, {13.003, 12.810, 12.627, 12.454, 12.289, 12.133}}, {25, {7.07, 7.05, 7.02, 7.00, 6.99, 6.98}},
        {25, {10.19, 10.12, 10.06, 10.00, 9.94, 9.90}},         {20, {7.05, 7.02, 7.00, 6.98, 6.98, 6.96}},
        {20, {9.11, 9.05, 9.00, 8.95, 8.91, 8.88}},             {20, {10.11, 10.05, 10.00, 9.94, 9.89, 9.84}},
    };
    for (const auto& t : kTables) {
        const auto value = static_cast<float>(t.ph[t.bottle / 5 - 2]), bottle = static_cast<float>(t.bottle);
        for (int i = 0; i < 6; ++i) {
            const int celsius = 10 + 5 * i;
            CHECK(near(at_celsius(Kind::Ph, value, bottle, static_cast<float>(celsius)), t.ph[i], celsius < 15 || celsius > 30 ? 0.02 : 0.015));
        }
        CHECK(at_celsius(Kind::Ph, value, bottle, bottle) == value);
    }
    // conductivity: the tables on bottles of 1413 and 12,880 µS/cm (Atlas Scientific), and sea water with 35 PSU,
    // for which 42.914 mS/cm at 15 °C are part of the definition of its salinity
    const float kConductivity[][3] = {{15, 1147, 10480}, {20, 1278, 11670}, {25, 1413, 12880}, {30, 1548, 14120}, {35, 1711, 15550}};
    for (const auto& b : kConductivity) {
        CHECK(near(at_celsius(Kind::Ec, 1413, 25, b[0]) / b[1], 1, 0.01) && near(at_celsius(Kind::Ec, 12880, 25, b[0]) / b[2], 1, 0.01));
    }
    CHECK(near(at_celsius(Kind::Ec, 53065, 25, 15), 42914, 5) && near(at_celsius(Kind::Ec, 42914, 15, 25), 53065, 5));
    CHECK(near(at_celsius(Kind::Ec, 53000, 25, 22), 49896, 5));

    // the EZO gets what the solution has now, and the value of the bottle stays as it is
    Bench b = Bench::waiting();
    b.celsius = 20;
    CHECK(near(b.run.expected(), 7));  // no temperature yet
    b.read(7.1f, 60);
    CHECK(near(b.run.expected(), 7.016) && near(b.run.current().value, 7) && b.run.current().bottle == 25);
    // the next bottle is from the same maker, unless it is said again
    CHECK(b.ask({.action = Action::Store, .bottle = 20}) == Error::None && near(b.run.expected(), 7));
    b.run.stored(true);
    b.read(9.8f, 60);
    CHECK(b.run.current().bottle == 20 && near(b.run.expected(), 10));
    CHECK(b.ask({.action = Action::Set, .bottle = 25}) == Error::None && near(b.run.expected(), 10.054));
    CHECK(b.run.step(0).bottle == 20 && b.run.step(1).bottle == 25);
    CHECK(b.ask({.action = Action::Set, .has_value = true, .value = 9}) == Error::None && near(b.run.expected(), 9.046));
    b = {};
    CHECK(b.ask({.action = Action::Start, .bottle = 20}) == Error::None && b.run.step(0).bottle == 20 && b.run.step(1).bottle == 20);
}

static void test_solutions() {
    std::printf("Calibrating: right and wrong solutions\n");
    // the reading in a solution, and whether it can be the one that is expected
    constexpr uint8_t mid = bit(Point::Mid), low = bit(Point::Low), high = bit(Point::High);
    const struct {
        uint8_t point;
        float value, reading;
        bool fits;
    } kCases[] = {
        {mid, 7, 7.95f, true},      {mid, 7, 6.05f, true},    {mid, 7, 8.2f, false},    // sea water
        {mid, 7, 4.3f, false},      {mid, 7, 9.7f, false},    {high, 10, 9.76f, true},  // 92 % slope
        {high, 10, 9.12f, true},    {high, 10, 9.0f, false},  {high, 10, 8.2f, false},  // sea water
        {high, 10, 7.02f, false},   {high, 10, 4.2f, false},  {high, 9, 8.85f, true},
        {high, 9, 8.3f, false},     {high, 9, 9.8f, false},   {low, 4, 4.24f, true},
        {low, 4, 4.88f, true},      {low, 4, 7.0f, false},    {low, 4, 9.76f, false},
        {low, 4, 3.2f, false},
    };
    for (const auto& c : kCases) {
        Bench b = Bench::waiting(c.point);
        b.celsius = 25;
        CHECK(b.ask({.action = Action::Set, .has_value = true, .value = c.value}) == Error::None);
        b.read(c.reading, 60);
        CHECK(b.run.fits() == c.fits);
        CHECK(b.ask(Action::Store) == (c.fits ? Error::None : Error::WrongSolution));
    }

    // what the EZO has to show afterwards; at 5 °C one with old firmware is 0.2 off in pH 10
    Bench b = Bench::waiting(high);
    b.celsius = 25;
    b.read(9.7f, 2);
    CHECK(b.run.confirms(10.09f) && b.run.confirms(9.91f) && !b.run.confirms(10.11f) && !b.run.confirms(9.7f));
    b.celsius = 5;
    b.read(9.7f, 2);
    CHECK(near(b.run.expected(), 10.238));
    CHECK(b.run.confirms(10.50f) && b.run.confirms(9.98f) && !b.run.confirms(10.58f) && !b.run.confirms(9.90f) && !b.run.confirms(NAN));
}

static void test_conductivity() {
    std::printf("Calibrating: conductivity\n");
    // dry: the temperature does not matter, and there is none
    Bench b = Bench::waiting(0, true, Kind::Ec);
    b.has_sensor = false;
    b.read(40, 10);
    b.read(4, 20);
    CHECK(b.run.fits() && b.run.steady_percent() < 50 && b.ask(Action::Store) == Error::NotSteady);
    b.read(4, 60);
    CHECK(b.store(5) == Error::InvalidValue && b.ask(Action::Store) == Error::None && near(b.run.expected(), 0));
    CHECK(b.run.confirms(0) && b.run.confirms(50) && !b.run.confirms(51));
    b.run.stored(true);

    // the EZO shows what the solution has now, not what it would have at 25 °C
    b.read(58000, 60);
    CHECK(b.ask(Action::Store) == Error::NoTemperature);
    CHECK(b.ask({.action = Action::Set, .source = Celsius::Typed, .celsius = 22}) == Error::None);
    CHECK(near(b.run.compensation(), 25) && near(b.run.celsius(), 22) && near(b.run.expected(), 49896, 5));
    b.read(58200, 20);  // 0.34 % more: still steady
    CHECK(b.run.steady_percent() == 100);
    b.read(58600, 20);
    CHECK(b.run.steady_percent() < 100);
    b.read(58600, 60);
    CHECK(b.store(9.99f) == Error::InvalidValue && b.store(500000.5f) == Error::InvalidValue);
    CHECK(b.ask({.action = Action::Set, .has_value = true, .value = 53000}) == Error::None);
    CHECK(b.ask(Action::Store) == Error::None);
    CHECK(b.run.confirms(49896 * 1.049f) && b.run.confirms(49896 * 0.951f) && !b.run.confirms(53000) && !b.run.confirms(47000));
    b.run.stored(true);
    CHECK(b.run.state() == State::Done && steps(b.run) == "dry 0.00*, single 53000.00*");

    // up to 50 % off before it is calibrated, but no other solution and not in the air
    const struct {
        float value, reading;
        bool fits;
    } kCases[] = {{53000, 78000, true}, {53000, 27000, true}, {53000, 12880, false}, {53000, 3, false},
                  {1413, 1990, true},   {1413, 850, true},    {1413, 12880, false},  {12880, 53000, false},
                  {53000, 5300, false} /* another cell constant */};
    for (const auto& c : kCases) {
        b = Bench::waiting(bit(Point::Single), true, Kind::Ec);
        b.celsius = 25;
        CHECK(b.ask({.action = Action::Set, .has_value = true, .value = c.value}) == Error::None);
        b.read(c.reading, 60);
        CHECK(b.run.fits() == c.fits && b.ask(Action::Store) == (c.fits ? Error::None : Error::WrongSolution));
    }
    b = Bench::waiting(0, true, Kind::Ec);
    b.read(100, 60);
    CHECK(b.run.fits());
    b.read(150, 60);
    CHECK(!b.run.fits() && b.ask(Action::Store) == Error::WrongSolution);  // it is wet

    // two solutions: only the second one changes what the EZO shows. The probe shows 40 % too much
    // in both, then it is the right one also without knowing that.
    b = Bench::waiting(bit(Point::Low) | bit(Point::High), true, Kind::Ec);
    b.celsius = 25;
    b.read(18000, 60);
    CHECK(b.store(12880) == Error::None && b.run.confirms(18000));
    b.run.stored(true);
    CHECK(b.store(25000) == Error::InvalidValue);  // less than twice as much as the first one
    CHECK(b.ask({.action = Action::Set, .has_value = true, .value = 25760}) == Error::None);
    b.read(18000, 60);
    CHECK(!b.run.fits() && b.ask(Action::Store) == Error::WrongSolution);  // still in the first one
    b.read(36000, 60);
    CHECK(b.run.fits() && b.store(80000) == Error::WrongSolution);
    b.read(111000, 60);
    CHECK(b.store(80000) == Error::None && b.run.confirms(80500) && !b.run.confirms(111000));
    b.run.stored(true);
    CHECK(b.run.state() == State::Done && steps(b.run) == "low 12880.00*, high 80000.00*");
}

static void test_giving_up() {
    std::printf("Calibrating: giving up\n");
    const auto store = [](Bench& b, float reading) {
        b.read(reading, 60);
        CHECK(b.ask(Action::Store) == Error::None);
    };
    // nothing has been stored yet: there is nothing to give back
    Bench b;
    CHECK(b.start() == Error::None && b.ask(Action::Cancel) == Error::None && b.run.state() == State::Idle);
    b.run.prepared(true);  // it was still reading it out
    CHECK(b.run.state() == State::Idle);
    b = Bench::waiting();
    CHECK(b.ask(Action::Cancel) == Error::None && b.run.state() == State::Idle && b.run.failure() == Failure::None);

    // with one point, and with all of them
    for (int n : {1, 2}) {
        for (bool ok : {true, false}) {
            b = Bench::waiting();
            store(b, 7.1f);
            b.run.stored(true);
            if (n == 2) store(b, 9.8f), b.run.stored(true);
            CHECK(b.run.state() == (n == 2 ? State::Done : State::Waiting));
            CHECK(b.ask(Action::Cancel) == Error::None && b.run.state() == State::Restoring);
            CHECK(b.ask(Action::Cancel) == Error::Busy && b.start() == Error::Running);
            b.run.restored(ok);
            CHECK(b.run.state() == State::Idle && b.run.failure() == (ok ? Failure::None : Failure::NotRestored));
        }
    }
    // an EZO with old firmware has lost what it had
    b = Bench::waiting(0, false);
    store(b, 7.1f);
    b.run.stored(true);
    CHECK(b.ask(Action::Cancel) == Error::None && b.run.state() == State::Idle && b.run.failure() == Failure::NotRestored);
    CHECK(b.start() == Error::None && b.run.failure() == Failure::None);

    // the EZO refuses a point: once more, or give up. It may have lost its points nevertheless.
    b = Bench::waiting();
    store(b, 7.1f);
    b.run.stored(false);
    CHECK(b.run.state() == State::Waiting && b.run.failure() == Failure::NotStored && b.run.at() == 0 && !b.run.has_reading());
    store(b, 7.1f);
    CHECK(b.run.failure() == Failure::None);
    b.run.stored(false);
    CHECK(b.ask(Action::Cancel) == Error::None && b.run.state() == State::Restoring && b.run.failure() == Failure::None);

    // one or two answers are missing now and then, or the EZO is gone
    b = Bench::waiting();
    for (int i = 0; i < 8; ++i) {
        b.read(7.1f, 8);
        b.run.no_reading(), b.run.no_reading();
    }
    CHECK(b.run.has_reading() && b.run.steady_percent() == 100);
    b.run.no_reading();
    CHECK(!b.run.has_reading() && b.run.steady_percent() == 0 && b.ask(Action::Store) == Error::NotSteady);

    // nobody goes on for half an hour
    constexpr int kMinute = 60;
    b = Bench::waiting();
    b.read(7.1f, 29 * kMinute);
    CHECK(b.store(9) == Error::InvalidValue);  // also a request that is refused shows that somebody is there
    b.read(7.1f, 30 * kMinute - 2);
    CHECK(b.run.state() == State::Waiting);
    b.read(7.1f, 2);
    CHECK(b.run.state() == State::Idle && b.run.failure() == Failure::Forgotten);
    b = Bench::waiting();
    store(b, 7.1f);
    b.run.stored(true);
    b.read(7.1f, 30 * kMinute);
    CHECK(b.run.state() == State::Restoring);
    b.run.restored(true);
    CHECK(b.run.state() == State::Idle && b.run.failure() == Failure::Forgotten);
    b = Bench::waiting(bit(Point::Mid));  // with all points it keeps them
    store(b, 7.1f);
    b.run.stored(true);
    b.read(8.2f, 30 * kMinute);
    CHECK(b.run.state() == State::Idle && b.run.failure() == Failure::None);

    // after a power cut
    Run r;
    r.resume();
    CHECK(r.state() == State::Restoring && r.failure() == Failure::Interrupted);
    CHECK(!r.busy());  // updates are still possible, the EZO may be gone for good
    r.tick(Run::kForgottenMs * 3);
    CHECK(r.state() == State::Restoring);
    r.restored(true);
    CHECK(r.state() == State::Idle && r.failure() == Failure::Interrupted);
}

// When an update has to wait
static void test_busy() {
    std::printf("Calibrating: busy\n");
    Bench b;
    CHECK(!b.run.busy() && b.start() == Error::None && b.run.busy());  // preparing
    b.run.prepared(true);
    CHECK(b.run.state() == State::Waiting && b.run.busy());
    for (bool all : {false, true}) {
        b.read(all ? 9.8f : 7.1f, 60);
        CHECK(b.ask(Action::Store) == Error::None && b.run.state() == State::Storing && b.run.busy());
        b.run.stored(true);
        CHECK(b.run.state() == (all ? State::Done : State::Waiting) && b.run.busy());
    }
    CHECK(b.ask(Action::Cancel) == Error::None && b.run.state() == State::Restoring && !b.run.busy());
    b.run.restored(true);
    CHECK(!b.run.busy() && b.ask(Action::Clear) == Error::None && b.run.state() == State::Clearing && b.run.busy());
    b.run.cleared(true);
    CHECK(!b.run.busy());
}

static void test_clear() {
    Bench b;
    for (bool ok : {false, true}) {
        CHECK(b.ask(Action::Clear) == Error::None && b.run.state() == State::Clearing);
        CHECK(b.ask(Action::Cancel) == Error::NotRunning && b.start() == Error::Running);
        b.run.cleared(ok);
        CHECK(b.run.state() == State::Idle && b.run.failure() == (ok ? Failure::None : Failure::NotCleared));
    }
    // what the EZO has done only counts when it was asked for
    b = Bench::waiting();
    b.run.stored(true), b.run.restored(false), b.run.cleared(false), b.run.prepared(false);
    CHECK(b.run.state() == State::Waiting && b.run.at() == 0 && b.run.can_restore() && b.run.failure() == Failure::None);
}

// ---------------------------------------------------------------------------
static std::string json(const Run& r) {
    lgal::Json j;
    j.obj();
    write(j, r);
    j.end();
    return j.str();
}

static void test_json() {
    std::printf("Calibrating: JSON\n");
    Bench b;
    CHECK(json(b.run) == R"({"state":"idle","failure":null})");
    CHECK(b.start() == Error::None);
    b.has_sensor = false;
    b.run.prepared(false);
    CHECK(json(b.run) ==
          R"({"state":"waiting","failure":null,"kind":"ph","can_restore":false,"steps":[)"
          R"({"point":"mid","value":7.00,"bottle_celsius":25,"stored":false},{"point":"high","value":10.00,"bottle_celsius":25,"stored":false}],"step":0,"expected":7.00,"reading":null,"steady":0,"fits":null,)"
          R"("solution":{"celsius":null,"source":null}})");
    CHECK(b.ask({.action = Action::Set, .source = Celsius::Typed, .celsius = 21.5f}) == Error::None);
    b.read(7.1234f, 26);
    CHECK(json(b.run).find(R"("expected":7.01,"reading":7.123,"steady":60,"fits":true,"solution":{"celsius":21.50,"source":"typed"}})") !=
          std::string::npos);
    b.read(7.1234f, 12);
    CHECK(b.ask(Action::Store) == Error::None);
    b.run.stored(false);
    CHECK(json(b.run).find(R"({"state":"waiting","failure":"not_stored",)") == 0);

    b = Bench::waiting(bit(Point::Mid));
    b.read(7, 60);
    CHECK(b.ask(Action::Store) == Error::None);
    b.run.stored(true);
    b.read(8.2f, 20);
    CHECK(json(b.run) ==
          R"({"state":"done","failure":null,"kind":"ph","can_restore":true,"steps":[{"point":"mid","value":7.00,"bottle_celsius":25,"stored":true}],)"
          R"("step":null,"expected":null,"reading":8.200,"steady":null,"fits":null,"solution":{"celsius":21.00,"source":"sensor"}})");
    b.run.resume();
    CHECK(json(b.run).find(R"({"state":"restoring","failure":"interrupted","kind":null,"can_restore":true,"steps":[],"step":null,)") == 0);

    // conductivity with as many digits as the EZO gives, and none for the dry probe
    b = Bench::waiting(0, true, Kind::Ec);
    b.celsius = 22;
    b.read(4.2f, 60);
    CHECK(json(b.run).find(R"("step":0,"expected":null,"reading":4.20,"steady":100,"fits":true,)") != std::string::npos);
    CHECK(b.ask(Action::Store) == Error::None);
    b.run.stored(true);
    b.read(58012.3f, 20);
    CHECK(json(b.run) ==
          R"({"state":"waiting","failure":null,"kind":"ec","can_restore":true,"steps":[)"
          R"({"point":"dry","value":null,"bottle_celsius":null,"stored":true},{"point":"single","value":53000,"bottle_celsius":25,"stored":false}],"step":1,"expected":49896,"reading":58012,"steady":40,"fits":true,)"
          R"("solution":{"celsius":22.00,"source":"sensor"}})");
}

// The request, or the member that is refused
static std::string request(const char* body, Water water = Water::Sea) {
    lgal::JsonToken tok[24];
    lgal::JsonReader doc;
    CHECK(doc.parse(body, std::strlen(body), tok, 24));
    Request r;
    r.points = 77;
    r.water = water;
    const char* field = nullptr;
    if (!parse(doc.root(), &r, &field)) {
        CHECK(r.points == 77 && field);
        return field ? field : "";
    }
    CHECK(!field);
    char text[96];
    std::snprintf(text, sizeof(text), "%d points %02x %s value %s%.2f celsius %d %.2f", static_cast<int>(r.action), r.points,
                  r.water == Water::Sea ? "sea" : "fresh", r.has_value ? "" : "none ", static_cast<double>(r.value),
                  static_cast<int>(r.source), static_cast<double>(r.celsius));
    return text + (r.k > 0 ? " k " + std::to_string(r.k).substr(0, 4) : "") + (r.bottle ? " bottle " + std::to_string(r.bottle) : "");
}

static void test_requests() {
    CHECK(request(R"({"action":"start"})") == "0 points 00 sea value none 0.00 celsius 0 0.00");
    CHECK(request(R"({"action":"start","water":"fresh"})") == "0 points 00 fresh value none 0.00 celsius 0 0.00");
    // the water of the settings, unless the request has its own
    CHECK(request(R"({"action":"start"})", Water::Fresh) == "0 points 00 fresh value none 0.00 celsius 0 0.00");
    CHECK(request(R"({"action":"start","water":"sea"})", Water::Fresh) == "0 points 00 sea value none 0.00 celsius 0 0.00");
    CHECK(request(R"({"action":"start","water":"sea","points":["high","mid","mid"]})") ==
          "0 points 05 sea value none 0.00 celsius 0 0.00");
    CHECK(request(R"({"action":"start","points":["low","dry","single"]})") == "0 points 1a sea value none 0.00 celsius 0 0.00");
    CHECK(request(R"({"action":"start","k":0.1})") == "0 points 00 sea value none 0.00 celsius 0 0.00 k 0.10");
    CHECK(request(R"({"action":"start","k":10})") == "0 points 00 sea value none 0.00 celsius 0 0.00 k 10.0");
    CHECK(request(R"({"action":"set","value":10.055,"celsius":0})") == "1 points 00 sea value 10.06 celsius 2 0.00");
    CHECK(request(R"({"action":"store","value":7,"celsius":21.5})") == "2 points 00 sea value 7.00 celsius 2 21.50");
    CHECK(request(R"({"action":"set","celsius":null})") == "1 points 00 sea value none 0.00 celsius 1 0.00");
    CHECK(request(R"({"action":"store","value":10,"bottle_celsius":20})") == "2 points 00 sea value 10.00 celsius 0 0.00 bottle 20");
    CHECK(request(R"({"action":"start","bottle_celsius":25})") == "0 points 00 sea value none 0.00 celsius 0 0.00 bottle 25");
    CHECK(request(R"({"action":"cancel"})")[0] == '3' && request(R"({"action":"finish"})")[0] == '4');
    CHECK(request(R"({"action":"clear","other":[1,2]})")[0] == '5');

    for (const char* body : {"{}", "[]", "7", R"({"action":"stop"})", R"({"action":1})", R"({"action":null})"})
        CHECK(request(body) == "action");
    for (const char* v : {"[]", "\"mid\"", "[\"mid\",\"top\"]", "[7]", "[[\"mid\"]]", "null", "{\"mid\":1}"})
        CHECK(request((std::string(R"({"action":"start","points":)") + v + "}").c_str()) == "points");
    for (const char* v : {"\"tap\"", "1", "null"})
        CHECK(request((std::string(R"({"action":"start","water":)") + v + "}").c_str()) == "water");
    for (const char* v : {"0", "0.09", "10.01", "-1", "\"1\"", "null"})
        CHECK(request((std::string(R"({"action":"start","k":)") + v + "}").c_str()) == "k");
    for (const char* v : {"\"7\"", "null", "1e1", "true"})
        CHECK(request((std::string(R"({"action":"store","value":)") + v + "}").c_str()) == "value");
    for (const char* v : {"0", "21", "20.5", "276", "-25", "\"25\"", "null"})
        CHECK(request((std::string(R"({"action":"set","bottle_celsius":)") + v + "}").c_str()) == "bottle_celsius");
    for (const char* v : {"-0.01", "50.01", "\"21\"", "false"})
        CHECK(request((std::string(R"({"action":"set","celsius":)") + v + "}").c_str()) == "celsius");
}

int main() {
    test_names();
    test_steady();
    test_start();
    test_course();
    test_temperature();
    test_bottles();
    test_solutions();
    test_conductivity();
    test_giving_up();
    test_busy();
    test_clear();
    test_json();
    test_requests();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
