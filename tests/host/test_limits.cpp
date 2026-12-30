// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of the limits (meter/limits_core.h): when a value counts as beyond them and when it does not any more
#include <cmath>
#include <cstdio>
#include <string>

#include "meter/limits_core.h"

using namespace meter::limits;
using meter::config::Config;
using meter::config::Range;
using meter::config::Water;
namespace ezo = meter::ezo;
using ezo::Kind;
using Probe = meter::probe::State;
using Temperature = meter::temperature::State;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

constexpr uint32_t kSecond = 1000, kDelay = Watch::kDelayMs;

// A watch and its clock
struct Tank {
    Watch watch = {};
    uint32_t now = 0xFFFFF000;  // the clock starts again at 0 on the way
    Range range;
    bool known = true;

    Side at(float value, uint32_t ms = 0) {
        now += ms;
        return watch.update(known, value, range, 0.05f, now);
    }
    // so long at this value, asked twice a second
    Side stay(float value, uint32_t ms) {
        Side s = at(value);
        for (uint32_t t = 0; t < ms; t += 500) s = at(value, 500);
        return s;
    }
};

static void test_delay() {
    std::printf("Limits: for a while\n");
    Tank t{.range = {7.8f, 8.6f}};
    CHECK(t.stay(8.2f, 10 * kDelay) == Side::Within);
    CHECK(t.stay(8.7f, kDelay - 500) == Side::Within && t.at(8.7f, 500) == Side::High);
    CHECK(t.stay(8.2f, 0) == Side::Within);
    // a short way back starts it anew
    CHECK(t.stay(7.7f, kDelay - kSecond) == Side::Within && t.at(7.85f, 500) == Side::Within);
    CHECK(t.stay(7.7f, kDelay - 500) == Side::Within && t.at(7.7f, 500) == Side::Low);
    // from one side to the other: that is what is reported next
    CHECK(t.stay(8.9f, 0) == Side::Within && t.stay(8.9f, kDelay) == Side::High);
    // the limits themselves are fine
    Tank edge{.range = {7.8f, 8.6f}};
    CHECK(edge.stay(7.8f, 2 * kDelay) == Side::Within && edge.stay(8.6f, 2 * kDelay) == Side::Within);
}

static void test_back() {
    std::printf("Limits: the way back\n");
    Tank t{.range = {7.8f, 8.6f}};
    CHECK(t.stay(8.7f, kDelay) == Side::High);
    CHECK(t.stay(8.59f, 10 * kDelay) == Side::High && t.stay(8.61f, kSecond) == Side::High && t.at(8.549f) == Side::Within);
    CHECK(t.stay(7.7f, kDelay) == Side::Low);
    CHECK(t.stay(7.81f, 10 * kDelay) == Side::Low && t.at(7.851f) == Side::Within);
    // limits closer together than the way back: it still ends on the other side
    Tank narrow{.range = {8.2f, 8.22f}};
    CHECK(narrow.stay(8.1f, kDelay) == Side::Low && narrow.at(8.21f) == Side::Low);
    CHECK(narrow.at(8.24f) == Side::Low && narrow.stay(8.24f, kDelay) == Side::High);
}

static void test_one_limit() {
    std::printf("Limits: only one, or none\n");
    Tank none;
    CHECK(none.stay(-100, 2 * kDelay) == Side::Within && none.stay(1e6f, 2 * kDelay) == Side::Within);
    Tank low{.range = {.low = 24}};
    CHECK(low.stay(99, 2 * kDelay) == Side::Within && low.stay(23, kDelay) == Side::Low && low.at(24.1f) == Side::Within);
    Tank high{.range = {.high = 27}};
    CHECK(high.stay(0, 2 * kDelay) == Side::Within && high.stay(28, kDelay) == Side::High && high.at(26.9f) == Side::Within);
}

static void test_no_value() {
    std::printf("Limits: without a value\n");
    Tank t{.range = {7.8f, 8.6f}};
    CHECK(t.stay(9, kDelay) == Side::High);
    t.known = false;
    CHECK(t.at(9) == Side::Within && t.stay(9, 2 * kDelay) == Side::Within);
    t.known = true;  // and then it takes its time again
    CHECK(t.stay(9, kDelay - 500) == Side::Within && t.at(9, 500) == Side::High);
}

static void test_other_limits() {
    std::printf("Limits: changed\n");
    Tank t{.range = {7.8f, 8.6f}};
    CHECK(t.stay(8.62f, kDelay) == Side::High);
    t.range.high = 8.61f;  // still beyond it: no pause
    CHECK(t.at(8.62f) == Side::High);
    t.range.high = 8.63f;  // within it, if only just
    CHECK(t.at(8.62f) == Side::Within && t.stay(8.62f, 2 * kDelay) == Side::Within);
    t.range.high = 8.6f;  // the value has not moved, but it is beyond the new one
    CHECK(t.stay(8.62f, kDelay - 500) == Side::Within && t.at(8.62f, 500) == Side::High);
    t.range = {};
    CHECK(t.at(8.62f) == Side::Within);
}

// "ph low, temperature high" after a minute with these values
static std::string after(const Config& c, Kind kind, const ezo::Reading& value, float celsius, Probe probe = Probe::Ok,
                         Temperature temperature = Temperature::Ok) {
    Watches w;
    w.update(c, kind, probe, value, temperature, celsius, 0);
    const Status s = w.update(c, kind, probe, value, temperature, celsius, kDelay);
    const auto side = [](Side x) { return std::string(side_name(x) ? side_name(x) : "ok"); };
    return s.value + (" " + side(s.probe)) + ", temperature " + side(s.temperature);
}

static void test_values() {
    std::printf("Limits: which value\n");
    const Config c = {.limits = {.ph = {7.8f, 8.6f}, .salinity = {33, 36}, .conductivity = {300, 500}, .celsius = {24, 27}}};
    Config fresh = c;
    fresh.water = Water::Fresh;
    CHECK(after(c, Kind::Ph, {8.2f, 0}, 25) == "ph ok, temperature ok");
    CHECK(after(c, Kind::Ph, {7.7f, 0}, 28) == "ph low, temperature high");
    CHECK(after(fresh, Kind::Ph, {8.7f, 0}, 23) == "ph high, temperature low");
    // in sea water the salinity counts, in fresh water the conductivity
    CHECK(after(c, Kind::Ec, {53000, 35}, 25) == "salinity ok, temperature ok");
    CHECK(after(c, Kind::Ec, {400, 32.9f}, 25) == "salinity low, temperature ok");
    CHECK(after(fresh, Kind::Ec, {400, 0.2f}, 25) == "conductivity ok, temperature ok");
    CHECK(after(fresh, Kind::Ec, {501, 35}, 25) == "conductivity high, temperature ok");
    // no value, or none to rely on
    for (const Probe s : {Probe::Off, Probe::Starting, Probe::Uncalibrated, Probe::Implausible, Probe::WrongEzo, Probe::NoEzo})
        CHECK(after(c, Kind::Ph, {5, 0}, 30, s) == "ph ok, temperature high");
    CHECK(after(c, Kind::Ph, {5, 0}, 30, Probe::Calibrating) == "ph ok, temperature ok");  // both are in a solution
    for (const Temperature s : {Temperature::Off, Temperature::Starting, Temperature::NoSensor, Temperature::Implausible, Temperature::NoConverter})
        CHECK(after(c, Kind::Ph, {5, 0}, 30, Probe::Ok, s) == "ph low, temperature ok");
    CHECK(after(c, Kind::None, {0, 0}, 30, Probe::Off) == "ph ok, temperature high");  // LGAL Meter Temp
    CHECK(after({}, Kind::Ph, {0, 0}, 0) == "ph ok, temperature ok");
    // back by 0.05 pH, 0.3 PSU, 1 % of the conductivity and 0.2 °C
    Watches w;
    const auto ends = [&w](const Config& on, Kind kind, ezo::Reading bad, ezo::Reading still, ezo::Reading good) {
        w = {};
        w.update(on, kind, Probe::Ok, bad, Temperature::Off, 0, 0);
        return w.update(on, kind, Probe::Ok, bad, Temperature::Off, 0, kDelay).probe != Side::Within &&
               w.update(on, kind, Probe::Ok, still, Temperature::Off, 0, kDelay).probe != Side::Within &&
               w.update(on, kind, Probe::Ok, good, Temperature::Off, 0, kDelay).probe == Side::Within;
    };
    CHECK(ends(c, Kind::Ph, {8.7f, 0}, {8.56f, 0}, {8.54f, 0}));
    CHECK(ends(c, Kind::Ec, {0, 32}, {0, 33.29f}, {0, 33.31f}));
    CHECK(ends(fresh, Kind::Ec, {520, 0}, {496, 0}, {494, 0}));
    w = {};
    const auto celsius = [&w, &c](float t, uint32_t ms) { return w.update(c, Kind::Ph, Probe::Ok, {8.2f, 0}, Temperature::Ok, t, ms).temperature; };
    CHECK(celsius(28, 0) == Side::Within && celsius(28, kDelay) == Side::High && celsius(26.81f, kDelay) == Side::High && celsius(26.79f, kDelay) == Side::Within);
}

int main() {
    test_delay();
    test_back();
    test_one_limit();
    test_no_value();
    test_other_limits();
    test_values();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
