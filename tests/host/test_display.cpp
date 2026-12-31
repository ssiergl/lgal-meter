// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of what the display gets from the meter and gives to it (meter/display/feed.h). The pictures
// themselves: tests/display.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "meter/display/feed.h"

using namespace meter;
using namespace meter::display;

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
static bool none(float v) { return std::isnan(v); }

static Readings ph(float value = 8.21f, float celsius = 25.4f) {
    Readings r;
    r.probe.state = probe::State::Ok, r.probe.ezo.kind = ezo::Kind::Ph, r.probe.value = {value, 0};
    r.temperature.state = temperature::State::Ok, r.temperature.celsius = celsius;
    return r;
}
static Readings ec(float us_cm = 53000, float psu = 35.02f) {
    Readings r = ph();
    r.probe.ezo.kind = ezo::Kind::Ec, r.probe.value = {us_cm, psu};
    return r;
}
static Model of(const Readings& r, Variant v = Variant::Unknown, const config::Config& c = {}, const alarms::Output& a = {},
                const cal::Run& run = {}) {
    Model m;
    fill(&m, v, c, r, a, run);
    return m;
}

// ---------------------------------------------------------------------------
static void test_values() {
    std::printf("Values\n");
    Model m = of(ph(), Variant::Ph);
    CHECK(m.kind == Model::Kind::Ph && m.probe == Model::Probe::Ok && near(m.ph.value, 8.21) && near(m.celsius.value, 25.4));
    CHECK(none(m.salinity.value) && none(m.conductivity.value) && none(m.ph.low) && none(m.ph.high) && !m.ph.beyond && m.has_sensor);
    m = of(ec(), Variant::Ec);
    CHECK(m.kind == Model::Kind::Ec && near(m.salinity.value, 35.02) && near(m.conductivity.value, 53000) && none(m.ph.value) && !m.fresh);

    // which device it is: what is stored, without that the EZO it has
    CHECK(of(ec()).kind == Model::Kind::Ec && of(ph()).kind == Model::Kind::Ph && of({}).kind == Model::Kind::Unknown);
    CHECK(of({}, Variant::Ph).kind == Model::Kind::Ph && of(ph(), Variant::Temp).kind == Model::Kind::Temp);

    // without a value
    const std::pair<probe::State, Model::Probe> states[] = {
        {probe::State::Off, Model::Probe::Off},
        {probe::State::Starting, Model::Probe::Starting},
        {probe::State::Calibrating, Model::Probe::Calibrating},
        {probe::State::Implausible, Model::Probe::Fault},
        {probe::State::WrongEzo, Model::Probe::Fault},
        {probe::State::NoEzo, Model::Probe::Fault},
    };
    for (const auto& [state, shown] : states) {
        Readings r = ph();
        r.probe.state = state;
        CHECK(of(r).probe == shown && none(of(r).ph.value));
    }
    Readings r = ph();
    r.probe.state = probe::State::Uncalibrated;
    CHECK(of(r).probe == Model::Probe::Uncalibrated && near(of(r).ph.value, 8.21));
    r.temperature.state = temperature::State::NoSensor;
    CHECK(none(of(r).celsius.value));
    config::Config c;
    c.source = config::Source::Fixed;
    CHECK(!of(r, Variant::Ph, c).has_sensor && of(r, Variant::Temp, c).has_sensor);
}

static void test_limits() {
    std::printf("Limits\n");
    config::Config c;
    c.limits.ph = {7.8f, 8.5f}, c.limits.salinity = {33, NAN}, c.limits.conductivity = {NAN, 900}, c.limits.celsius = {24, 27};
    Readings r = ph(8.6f, 23.5f);
    r.limits = {"ph", limits::Side::High, limits::Side::Low};
    Model m = of(r, Variant::Ph, c);
    CHECK(near(m.ph.low, 7.8) && near(m.ph.high, 8.5) && m.ph.beyond && near(m.celsius.high, 27) && m.celsius.beyond);
    CHECK(!m.salinity.beyond && !m.conductivity.beyond);
    r = ec(1000, 0.5f);
    r.limits = {"conductivity", limits::Side::High, limits::Side::Within};
    c.water = config::Water::Fresh;
    m = of(r, Variant::Ec, c);
    CHECK(m.fresh && m.conductivity.beyond && !m.salinity.beyond && !m.ph.beyond && !m.celsius.beyond && none(m.salinity.high));
    m = of(r, Variant::Ec, c, {true, true, {"conductivity_high", "time_invalid"}, 1});
    CHECK(m.conditions.size() == 2 && m.alarms == 1);
}

static void test_probe() {
    std::printf("Probe\n");
    Readings r = ph();
    CHECK(of(r).condition == Model::Condition::Unknown && none(of(r).slope_base) && none(of(r).offset_mv) && none(of(r).k));
    r.probe.has_slope = true, r.probe.slope = {100, 97.3f, -4.2f, true};
    Model m = of(r);
    CHECK(m.condition == Model::Condition::Good && none(m.slope_acid) && near(m.slope_base, 97.3) && near(m.offset_mv, -4.2));
    const std::pair<ezo::Slope, Model::Condition> rated[] = {
        {{98.9f, 97.3f, -4.2f, true}, Model::Condition::Good},
        {{100, 88.1f, -12.6f, true}, Model::Condition::Aging},
        {{100, 79.4f, -33.0f, true}, Model::Condition::Worn},
        {{100, 106.8f, 3.1f, true}, Model::Condition::Doubtful},
    };
    for (const auto& [slope, condition] : rated) {
        r.probe.slope = slope;
        CHECK(of(r).condition == condition);
    }
    r.probe.slope.has_offset = false;
    r.calibration.due = true;
    CHECK(none(of(r).offset_mv) && of(r).due);
    r = ec();
    r.probe.k = 1.02f;
    CHECK(near(of(r).k, 1.02));
}

static void test_calibrating() {
    std::printf("Calibrating\n");
    using State = Calibrating::State;
    cal::Run run;
    CHECK(of(ph()).cal.state == State::Idle);
    uint32_t now = 1000;
    const auto shown = [&] { return of(ph(), Variant::Ph, {}, {}, run).cal; };
    CHECK(run.request(request({.what = Command::What::Start, .mid = true, .high = true}, config::Water::Sea), ezo::Kind::Ph, 2, now) ==
          cal::Error::None);
    CHECK(shown().state == State::Preparing && shown().steps == 2);
    run.prepared(true);
    Calibrating c = shown();
    CHECK(c.state == State::Waiting && c.step == 0 && near(c.solution, 7) && none(c.reading) && none(c.celsius) && c.steady == 0 && c.can_restore);
    const auto read = [&](float value) {
        for (int i = 0; i < 30; ++i) now += 2000, run.sensor(true, 21, now), run.add(value, now);
    };
    read(7.01f);
    c = shown();
    CHECK(near(c.reading, 7.01) && near(c.celsius, 21) && c.steady == 100 && c.fits && !c.dry);
    CHECK(run.request(request({.what = Command::What::Store}, config::Water::Sea), ezo::Kind::Ph, 2, now) == cal::Error::None);
    CHECK(shown().state == State::Storing && !shown().refused);
    run.stored(false);
    CHECK(shown().state == State::Waiting && shown().refused && shown().step == 0);
    read(7.01f);
    CHECK(run.request(request({.what = Command::What::Store}, config::Water::Sea), ezo::Kind::Ph, 2, now) == cal::Error::None && !shown().refused);
    run.stored(true);
    read(7.01f);  // still in the first solution
    c = shown();
    CHECK(c.state == State::Waiting && c.step == 1 && near(c.solution, 10) && !c.fits);
    read(10.02f);
    CHECK(shown().fits && run.request(request({.what = Command::What::Store}, config::Water::Sea), ezo::Kind::Ph, 2, now) == cal::Error::None);
    run.stored(true);
    CHECK(shown().state == State::Done);
    CHECK(run.request(request({.what = Command::What::Finish}, config::Water::Sea), ezo::Kind::Ph, 2, now) == cal::Error::None);
    CHECK(shown().state == State::Idle);

    // every choice of the menu is one that the meter takes
    const std::pair<Command, ezo::Kind> menu[] = {
        {{.what = Command::What::Start, .mid = true}, ezo::Kind::Ph},
        {{.what = Command::What::Start, .low = true, .mid = true}, ezo::Kind::Ph},
        {{.what = Command::What::Start, .low = true, .mid = true, .high = true}, ezo::Kind::Ph},
        {{.what = Command::What::Start, .dry = true, .single = true}, ezo::Kind::Ec},
        {{.what = Command::What::Start, .dry = true, .low = true, .high = true}, ezo::Kind::Ec},
    };
    for (const auto& [command, kind] : menu) {
        cal::Run other;
        CHECK(other.request(request(command, config::Water::Fresh), kind, 0, now) == cal::Error::None);
        other.prepared(false);
        CHECK(!of(ph(), Variant::Unknown, {}, {}, other).cal.can_restore);
        CHECK(of(ph(), Variant::Unknown, {}, {}, other).cal.dry == command.dry);
        CHECK(other.request(request({.what = Command::What::Cancel}, config::Water::Fresh), kind, 0, now) == cal::Error::None);
    }
}

static void test_day() {
    std::printf("Curves\n");
    constexpr int64_t kNow = 1767225600;
    Day day(kNow, Model::Kind::Ph), other(kNow, Model::Kind::Ec);
    CHECK(day.from() == kNow - 86400);
    day.add(kNow - 1, {ezo::Kind::Ph, 8.2f, NAN, 25});
    day.add(kNow - 60, {ezo::Kind::Ph, 8.4f, NAN, NAN});
    day.add(kNow, {ezo::Kind::Ph, 1, 1, 1});  // the next day,
    day.add(kNow - 86401, {ezo::Kind::Ph, 1, 1, 1});  // and the one before
    for (Day* d : {&day, &other}) d->add(kNow - 86400, {ezo::Kind::Ec, 53000, 35, 24});
    Model m;
    other.write(&m);
    CHECK(near(m.probe_curve.points[0].mean, 53000) && near(m.salinity_curve.points[0].mean, 35));
    day.write(&m);  // a pH probe, there was one for the conductivity before
    const Curve::Point last = m.probe_curve.points[95], first = m.probe_curve.points[0];
    CHECK(near(last.mean, 8.3) && near(last.low, 8.2) && near(last.high, 8.4) && near(m.celsius_curve.points[95].mean, 25));
    CHECK(none(first.mean) && none(m.salinity_curve.points[0].mean) && near(m.celsius_curve.points[0].mean, 24));
    CHECK(none(m.probe_curve.points[50].mean) && none(m.probe_curve.points[50].low));
}

int main() {
    test_values();
    test_limits();
    test_probe();
    test_calibrating();
    test_day();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
