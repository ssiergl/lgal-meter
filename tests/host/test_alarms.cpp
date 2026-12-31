// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of what the meter reports with the light and in Home Assistant (meter/alarms.h)
#include <cstdio>
#include <string>

#include "meter/alarms.h"

using namespace meter::alarms;
using Supply = lgal::supply::State;
using Probe = meter::probe::State;
using Temperature = meter::temperature::State;
using meter::limits::Side;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_fail;                                                        \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                    \
    } while (0)

// "red+yellow supply_missing time_invalid", "" = nothing to report
static std::string report(const Input& in) {
    const Output o = evaluate(in);
    std::string s = o.critical ? "red" : "";
    if (o.warning) s += s.empty() ? "yellow" : "+yellow";
    for (const std::string& c : o.conditions) s += " " + c;
    CHECK(o.critical == (o.alarms > 0) && o.warning == (o.conditions.size() > o.alarms));
    return s;
}

static void test_one() {
    std::printf("Alarms: one at a time\n");
    CHECK(report({}).empty());
    CHECK(report({.supply = Supply::None}).empty());
    CHECK(report({.supply = Supply::Missing}) == "red supply_missing");
    CHECK(report({.supply = Supply::Low}) == "yellow supply_low");
    CHECK(report({.time_valid = false}) == "yellow time_invalid");
    CHECK(report({.rtc_ok = false}) == "yellow rtc_fault");
    for (const Probe s : {Probe::Off, Probe::Starting, Probe::Calibrating, Probe::Ok}) CHECK(report({.probe = s}).empty());
    CHECK(report({.probe = Probe::Uncalibrated}) == "yellow probe_uncalibrated");
    CHECK(report({.probe = Probe::Implausible}) == "yellow probe_implausible");
    CHECK(report({.probe = Probe::WrongEzo}) == "yellow probe_wrong_ezo");
    CHECK(report({.probe = Probe::NoEzo}) == "yellow probe_no_ezo");
    for (const Temperature s : {Temperature::Off, Temperature::Starting, Temperature::Ok, Temperature::Calibrating})
        CHECK(report({.temperature = s}).empty());
    CHECK(report({.temperature = Temperature::NoSensor}) == "yellow temperature_no_sensor");
    CHECK(report({.temperature = Temperature::Implausible}) == "yellow temperature_implausible");
    CHECK(report({.temperature = Temperature::NoConverter}) == "yellow temperature_no_converter");
}

static void test_limits() {
    std::printf("Alarms: a value beyond its limits\n");
    CHECK(report({.limits = {"ph", Side::Low}}) == "red ph_low");
    CHECK(report({.limits = {"salinity", Side::High}}) == "red salinity_high");
    CHECK(report({.limits = {"conductivity", Side::Low, Side::High}}) == "red conductivity_low temperature_high");
    CHECK(report({.limits = {"ph", Side::Within, Side::Low}}) == "red temperature_low");
    // the clock module is only expected to be off without the supply
    CHECK(report({.rtc_ok = false, .limits = {"ph", Side::High}}) == "red+yellow ph_high rtc_fault");
}

static void test_several() {
    std::printf("Alarms: several at once\n");
    // no supply: nothing is measured, and the clock module is off
    CHECK(report({.supply = Supply::Missing, .rtc_ok = false, .probe = Probe::Off, .temperature = Temperature::Off}) ==
          "red supply_missing");
    CHECK(report({.supply = Supply::Missing, .time_valid = false, .rtc_ok = false}) == "red+yellow supply_missing time_invalid");
    CHECK(report({Supply::Low, false, false, Probe::NoEzo, Temperature::NoSensor}) ==
          "yellow supply_low rtc_fault time_invalid probe_no_ezo temperature_no_sensor");
}

int main() {
    test_one();
    test_limits();
    test_several();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
