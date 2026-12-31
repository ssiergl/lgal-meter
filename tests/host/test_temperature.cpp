// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests for the steady temperature value and its states (meter/temperature_core.h) and its JSON
// (meter/state_json.h).
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <string>

#include "meter/state_json.h"
#include "meter/temperature_core.h"

using namespace meter::temperature;
namespace pt1000 = meter::pt1000;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

static void good(Filter& f, std::initializer_list<float> ohms) {
    for (float o : ohms) f.add({pt1000::State::Ok, o});
}
static void open(Filter& f) { f.add({pt1000::State::Open, pt1000::kUnknown}); }
static bool near(float a, float b, float tolerance = 0.001f) { return std::fabs(a - b) <= tolerance; }

static void test_start() {
    Filter f;
    CHECK(f.state() == State::Starting && f.ohm() == pt1000::kUnknown);
    good(f, {1097, 1097, 1097});
    CHECK(f.state() == State::Starting);
    good(f, {1097});
    CHECK(f.state() == State::Ok && near(f.ohm(), 1097));
}

static void test_mean() {
    CHECK(meter::TrimmedMean().value() == 0);
    Filter f;
    good(f, {1098, 1200, 1090, 1096});  // the lowest and the highest do not count
    CHECK(near(f.ohm(), 1097));
    good(f, {1097, 1097, 1097, 1097});
    CHECK(near(f.ohm(), 1097));
    // a single disturbed reading in a steady series
    for (int i = 0; i < 20; ++i) good(f, {1097});
    good(f, {1350});
    CHECK(near(f.ohm(), 1097));
    // a real change is followed completely within one length of the filter
    for (int i = 0; i < meter::TrimmedMean::kSize; ++i) good(f, {1078});
    CHECK(near(f.ohm(), 1078));
}

static void test_faults() {
    Filter f;
    good(f, {1097, 1097, 1097, 1097});
    open(f);
    open(f);
    CHECK(f.state() == State::Ok && near(f.ohm(), 1097));  // a loose contact for a moment
    good(f, {1097});
    open(f);
    open(f);
    CHECK(f.state() == State::Ok);
    open(f);
    CHECK(f.state() == State::NoSensor && f.ohm() == pt1000::kUnknown);

    // back again: nothing of the time before is in the new value
    good(f, {1078, 1078, 1078});
    CHECK(f.state() == State::NoSensor);
    good(f, {1078});
    CHECK(f.state() == State::Ok && near(f.ohm(), 1078));

    for (int i = 0; i < Filter::kConfirm; ++i) f.add({pt1000::State::Implausible, 548.0f + static_cast<float>(i)});
    CHECK(f.state() == State::Implausible && near(f.ohm(), 550));  // the last reading, for the diagnosis
    f.failed();  // another fault follows at once
    CHECK(f.state() == State::NoConverter && f.ohm() == pt1000::kUnknown);

    // good readings between faults do not add up to a value
    for (int i = 0; i < 10; ++i) {
        good(f, {1097, 1097});
        for (int k = 0; k < Filter::kConfirm; ++k) open(f);
        CHECK(f.state() == State::NoSensor);
    }

    Filter dead;  // never answered since the start
    dead.failed();
    dead.failed();
    CHECK(dead.state() == State::Starting);
    dead.failed();
    CHECK(dead.state() == State::NoConverter);
}

static void test_names() {
    CHECK(std::string(state_name(State::Off)) == "off");
    CHECK(std::string(state_name(State::NoConverter)) == "no_converter");
    CHECK(!is_fault(State::Off) && !is_fault(State::Starting) && !is_fault(State::Ok) && !is_fault(State::Calibrating));
    CHECK(is_fault(State::NoSensor) && is_fault(State::Implausible) && is_fault(State::NoConverter));
}

static void test_calibrating() {
    std::printf("Temperature: in a solution\n");
    CHECK(of_water(State::Ok, false) == State::Ok && of_water(State::Ok, true) == State::Calibrating);
    CHECK(std::string(state_name(State::Calibrating)) == "calibrating");
    // without a value it does not matter where the sensor is
    for (const State s : {State::Off, State::Starting, State::NoSensor, State::Implausible, State::NoConverter})
        CHECK(of_water(s, true) == s && of_water(s, false) == s);
}

static std::string json(const Status& s) {
    lgal::Json j;
    j.obj();
    meter::write_temperature(j, s);
    j.end();
    return j.str();
}

static void test_json() {
    CHECK(json({State::Ok, 25.4321f, 25.2621f, 1098.36f}) == R"({"temperature":{"state":"ok","celsius":25.43,"measured":25.26,"limit":null,"ohms":1098.4}})");
    CHECK(json({State::Ok, -3.1f, -3.1f, 987.87f}) == R"({"temperature":{"state":"ok","celsius":-3.10,"measured":-3.10,"limit":null,"ohms":987.9}})");
    CHECK(json({}) == R"({"temperature":{"state":"off","celsius":null,"measured":null,"limit":null,"ohms":null}})");
    CHECK(json({State::NoSensor}) == R"({"temperature":{"state":"no_sensor","celsius":null,"measured":null,"limit":null,"ohms":null}})");
    CHECK(json({State::Implausible, 0, 0, 0}) == R"({"temperature":{"state":"implausible","celsius":null,"measured":null,"limit":null,"ohms":0.0}})");
}

int main() {
    std::printf("Temperature\n");
    test_start();
    test_mean();
    test_faults();
    test_names();
    test_calibrating();
    test_json();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
