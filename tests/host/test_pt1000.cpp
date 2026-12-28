// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests for the PT-1000 (meter/pt1000.h) with the values of board m1v1: the table of the
// standard, and readings of the A/D converter calculated from the circuit.
#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "meter/pins.h"
#include "meter/pt1000.h"
#include "rtd_circuit.h"

using namespace meter::pt1000;
constexpr Divider kBoard = meter::pins::kPt1000;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

// Reading with this resistance at the sockets of the board
static Reading measure(double sensor, double supply = 3.3, double input = 710e3) {
    const rtd::Raw raw = rtd::read(sensor, supply, input);
    return evaluate(raw.sensor, raw.reference, kBoard);
}

static bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

// IEC 60751, ten times the values of a PT-100
struct Point {
    double celsius, ohm;
};
constexpr Point kTable[] = {{-50, 803.063}, {-20, 921.599}, {-10, 960.859}, {0, 1000.0},   {10, 1039.025}, {20, 1077.935},
                            {25, 1097.347}, {30, 1116.729}, {40, 1155.408}, {50, 1193.971}, {100, 1385.055}};

static void test_table() {
    for (const Point& p : kTable) {
        CHECK(near(celsius(static_cast<float>(p.ohm)), p.celsius, 0.002));
    }
    // no step where the two branches meet
    CHECK(near(celsius(1000.01f) - celsius(999.99f), 0.02 / 3.9083, 0.001));
    float before = celsius(kMinOhm);
    for (float r = kMinOhm + 1; r <= kMaxOhm; r += 1) {
        const float t = celsius(r);
        CHECK(t > before && t - before < 0.28f);
        before = t;
    }
}

static void test_circuit() {
    for (const Point& p : kTable) {
        for (double supply : {3.2, 3.3, 3.4}) {
            const Reading r = measure(p.ohm, supply);
            CHECK(r.state == State::Ok);
            // one step of the converter is 0.011 °C, two readings are rounded
            CHECK(near(celsius(r.ohm), p.celsius, 0.015));
        }
        // another input resistance than the typical one shifts the result by a few hundredths at most
        for (double input : {500e3, 1e6}) CHECK(near(celsius(measure(p.ohm, 3.3, input).ohm), p.celsius, 0.06));
    }
}

static void test_faults() {
    CHECK(measure(rtd::kOpen).state == State::Open);
    CHECK(measure(1e6).state == State::Open);  // dirt or water in the plug
    CHECK(measure(rtd::kOpen).ohm == kUnknown);

    const Reading shorted = measure(0.3);
    CHECK(shorted.state == State::Implausible && near(shorted.ohm, 0.3, 0.1));
    const Reading two = measure(rtd::parallel(1097, 1097));  // sensors at both sockets
    CHECK(two.state == State::Implausible && near(two.ohm, 548.5, 0.5));
    CHECK(measure(109.7).state == State::Implausible);  // PT-100
    CHECK(measure(10000).state == State::Implausible);  // NTC
    CHECK(measure(10000).ohm == kUnknown);              // beyond the range of the converter
    CHECK(measure(790).state == State::Implausible);
    CHECK(measure(810).state == State::Ok);
    CHECK(measure(1390).state == State::Ok);
    CHECK(measure(1410).state == State::Implausible);
}

static void test_readings() {
    // no combination of readings gives an invalid number, and "ok" always means a sensible value
    for (int s = INT16_MIN; s <= INT16_MAX; s += 331) {
        for (int r = INT16_MIN; r <= INT16_MAX; r += 331) {
            const Reading v = evaluate(static_cast<int16_t>(s), static_cast<int16_t>(r), kBoard);
            const bool known = v.ohm >= 0;
            if (!std::isfinite(v.ohm) || (!known && v.ohm != kUnknown)) CHECK(false);
            if (v.state == State::Ok && !(v.ohm >= kMinOhm && v.ohm <= kMaxOhm)) CHECK(false);
        }
    }
    CHECK(evaluate(-3, 27000, kBoard).state == State::Implausible);  // offset of the converter with a short
    CHECK(evaluate(-3, 27000, kBoard).ohm == 0);
    CHECK(evaluate(INT16_MAX, 0, kBoard).state == State::Open);
    CHECK(evaluate(INT16_MAX, -2, kBoard).state == State::Open);
    CHECK(evaluate(0, 0, kBoard).state == State::Implausible);  // no voltage at the divider
    CHECK(evaluate(25000, INT16_MAX, kBoard).state == State::Implausible);
}

int main() {
    std::printf("PT-1000\n");
    test_table();
    test_circuit();
    test_faults();
    test_readings();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
