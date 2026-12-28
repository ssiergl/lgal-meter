// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of pH and conductivity: the steady value with its states and the temperature for the
// compensation (meter/probe_core.h), its JSON (meter/state_json.h), and the task that measures
// (components/meter_app/src/probe.cpp) with a simulated EZO circuit.
#include <cmath>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

#include "ezo_sim.h"
#include "freertos/task.h"
#include "meter/config.h"
#include "meter/probe.h"
#include "meter/state_json.h"
#include "meter/temperature.h"

using namespace meter::probe;
using meter::ezo::Kind;
using Source = Compensation::Source;
namespace ezo = meter::ezo;
namespace temperature = meter::temperature;

bool g_log_verbose = false;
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
static void good(Filter& f, std::initializer_list<float> values) {
    for (float v : values) f.add({v, v / 10});
}

static void test_filter() {
    std::printf("Probe: value and states\n");
    Filter f;
    CHECK(f.state() == State::Starting);
    f.found(Kind::Ph, 2);
    good(f, {8.2f, 8.1f, 8.3f});
    CHECK(f.state() == State::Starting);
    good(f, {4.0f});  // one that does not fit
    CHECK(f.state() == State::Ok && near(f.value(), 8.15) && near(f.salinity(), 0.815));

    f.failed();
    good(f, {14.0f});
    CHECK(f.state() == State::Ok && near(f.value(), 8.15));
    good(f, {8.15f});
    good(f, {14.0f, 14.0f});
    CHECK(f.state() == State::Ok);
    good(f, {14.0f});
    CHECK(f.state() == State::Implausible);
    good(f, {7.0f, 7.0f, 7.0f});  // in a buffer now: nothing of the tank is left in the value
    CHECK(f.state() == State::Implausible);
    good(f, {7.0f});
    CHECK(f.state() == State::Ok && near(f.value(), 7));

    f.found(Kind::Ph, 0);  // it starts again from the beginning
    CHECK(f.state() == State::Starting);
    good(f, {8.0f, 8.0f, 8.0f});
    CHECK(f.state() == State::Starting);
    good(f, {8.0f});
    CHECK(f.state() == State::Uncalibrated && near(f.value(), 8));
    for (int i = 0; i < Filter::kConfirm; ++i) f.failed();
    CHECK(f.state() == State::NoEzo);
    Filter none;
    none.lost();  // at once: the search takes long enough
    CHECK(none.state() == State::NoEzo);
    f.found(Kind::Other, 0);
    CHECK(f.state() == State::WrongEzo);
    f.lost();
    CHECK(f.state() == State::NoEzo);
}

static void test_plausible() {
    for (float ph : {2.0f, 4.0f, 7.0f, 8.2f, 10.06f, 12.0f}) CHECK(plausible(Kind::Ph, ph));
    for (float ph : {0.0f, 1.99f, 12.01f, 14.0f, -1.2f}) CHECK(!plausible(Kind::Ph, ph));
    for (float ec : {0.07f, 84.0f, 1413.0f, 53000.0f, 111900.0f}) CHECK(plausible(Kind::Ec, ec));
    CHECK(!plausible(Kind::Ec, 0));
}

static void test_names() {
    constexpr State kAll[] = {State::Off,          State::Starting, State::Ok,   State::Uncalibrated,
                              State::Implausible, State::WrongEzo, State::NoEzo};
    std::string names, faults, values;
    for (State s : kAll) {
        names += std::string(state_name(s)) + " ";
        if (is_fault(s)) faults += std::string(state_name(s)) + " ";
        if (has_value(s)) values += std::string(state_name(s)) + " ";
    }
    CHECK(names == "off starting ok uncalibrated implausible wrong_ezo no_ezo ");
    CHECK(faults == "uncalibrated implausible wrong_ezo no_ezo ");
    CHECK(values == "ok uncalibrated ");
    CHECK(std::string(source_name(Source::Sensor)) + source_name(Source::Last) + source_name(Source::Fixed) == "sensorlastfixed");
}

static void test_compensation() {
    std::printf("Probe: temperature for the compensation\n");
    constexpr uint32_t kStart = UINT32_MAX - 60000;  // the counter starts again at 0 in between
    meter::config::Config cfg;
    Compensation c;
    CHECK(c.source() == Source::Fixed && near(c.celsius(), 25));
    cfg.fixed_celsius = 22;
    c.update(cfg, false, 0, kStart);  // no sensor since the start
    CHECK(c.source() == Source::Fixed && near(c.celsius(), 22));
    c.update(cfg, true, 18.5f, kStart);
    CHECK(c.source() == Source::Sensor && near(c.celsius(), 18.5));
    c.update(cfg, false, 0, kStart + 1);
    CHECK(c.source() == Source::Last && near(c.celsius(), 18.5));
    c.update(cfg, false, 0, kStart + Compensation::kHoldMs);
    CHECK(c.source() == Source::Last && near(c.celsius(), 18.5));
    c.update(cfg, false, 0, kStart + Compensation::kHoldMs + 1);
    CHECK(c.source() == Source::Fixed && near(c.celsius(), 22));
    c.update(cfg, false, 0, kStart + 10);  // much later, the counter is there again
    CHECK(c.source() == Source::Fixed);
    c.update(cfg, true, 26, 5);
    CHECK(c.source() == Source::Sensor && near(c.celsius(), 26));

    cfg.source = meter::config::Source::Fixed;  // at once, and whatever a sensor says
    c.update(cfg, true, 26, 6);
    CHECK(c.source() == Source::Fixed && near(c.celsius(), 22));
    cfg.fixed_celsius = 24;
    c.update(cfg, false, 0, 7);
    CHECK(c.source() == Source::Fixed && near(c.celsius(), 24));
    cfg.source = meter::config::Source::Sensor;  // back: the old value does not count any more
    c.update(cfg, false, 0, 8);
    CHECK(c.source() == Source::Fixed);
}

// ---------------------------------------------------------------------------
static std::string json(const Status& s) {
    lgal::Json j;
    j.obj();
    meter::write_probe(j, s);
    j.end();
    return j.str();
}

static void test_json() {
    std::printf("Probe: JSON\n");
    CHECK(json({}) == R"({"probe":{"state":"off","kind":null}})");
    Status s;
    s.state = State::Ok;
    s.ezo = {Kind::Ph, "2.17"};
    s.points = 3;
    s.value = {8.2134f, 0};
    s.compensation = 25.43f;
    s.source = Source::Sensor;
    CHECK(json(s) == R"({"probe":{"state":"ok","kind":"ph","ph":8.213,"calibrated_points":3,)"
                     R"("compensation":{"celsius":25.43,"source":"sensor"},"firmware":"2.17"}})");
    s.state = State::Implausible;
    CHECK(json(s).find(R"("ph":null)") != std::string::npos);

    s.ezo.kind = Kind::Ec;
    CHECK(json(s).find(R"("kind":"ec","us_cm":null,"psu":null)") != std::string::npos);
    s.state = State::Uncalibrated;
    const struct {
        float us_cm;
        const char* text;
    } kDigits[] = {{0.07f, "0.07"}, {99.97f, "99.97"}, {413.04f, "413.0"}, {1413.2f, "1413"}, {53060, "53060"}};
    for (const auto& d : kDigits) {
        s.value = {d.us_cm, 35.02f};
        CHECK(json(s).find(std::string(R"("us_cm":)") + d.text + R"(,"psu":35.02,)") != std::string::npos);
    }

    s = {};
    s.state = State::WrongEzo;
    s.ezo = {Kind::Other, "1.5"};
    CHECK(json(s) == R"({"probe":{"state":"wrong_ezo","kind":"other","firmware":"1.5"}})");
}

// ---------------------------------------------------------------------------
// The task runs on in one go. When it waits, the steps whose time has come are taken.
struct Step {
    double seconds;  // after the step before
    std::function<void()> action;
};
struct ScriptIsOver {};
static std::vector<Step> g_steps;
static size_t g_next = 0;
static double g_next_at = 0;
static TaskFunction_t g_task = nullptr;
static temperature::Status g_sensor;
static meter::config::Config g_config;

namespace meter {
temperature::Status temperature::status() { return g_sensor; }
config::Config config::get() { return g_config; }
}  // namespace meter

BaseType_t xTaskCreate(TaskFunction_t fn, const char*, uint32_t, void*, int, void*) {
    g_task = fn;
    return pdPASS;
}
TickType_t xTaskGetTickCount() { return static_cast<TickType_t>(static_cast<uint64_t>(ezosim::g_now)); }
void vTaskDelay(TickType_t ticks) {
    const double until = ezosim::g_now + ticks;
    while (g_next_at <= until) {
        ezosim::g_now = std::fmax(ezosim::g_now, g_next_at);
        g_steps[g_next].action();
        if (++g_next == g_steps.size()) throw ScriptIsOver{};
        g_next_at += g_steps[g_next].seconds * 1000;
    }
    ezosim::g_now = until;
}

static void play(std::vector<Step> steps) {
    g_steps = std::move(steps);
    g_next = 0;
    g_next_at = ezosim::g_now + g_steps[0].seconds * 1000;
    try {
        g_task(nullptr);
    } catch (const ScriptIsOver&) {
    }
}

static void sensor(float celsius) { g_sensor = {temperature::State::Ok, celsius, 1100}; }
static bool shows(State s, double value) { return status().state == s && near(status().value.value, value); }

static void test_task() {
    std::printf("Probe: task\n");
    auto& ph = ezosim::g_ezo;
    CHECK(status().state == State::Off);
    start();
    CHECK(g_task && status().state == State::Starting && status().ezo.kind == Kind::None);

    static int readings = 0, written = 0;
    ph.plugged_in = false;
    play({
        {6, [&] {
             CHECK(status().state == State::NoEzo && status().ezo.kind == Kind::None);
             ph.plugged_in = true;
             ph.power_on();
             ph.points = 2;
             ph.value = 8.2f;
             sensor(24.5f);
         }},
        {15, [&] {
             CHECK(shows(State::Ok, 8.2) && status().points == 2 && status().ezo.kind == Kind::Ph);
             CHECK(near(ph.temperature, 24.5) && near(status().compensation, 24.5) && status().source == Source::Sensor);
             readings = ph.readings;
             written = ph.written;
             ph.value = 8.0f;
         }},
        {60, [&] {
             CHECK(shows(State::Ok, 8.0) && ph.readings - readings == 30);
             // the temperature sensor fails
             g_sensor = {temperature::State::NoSensor, 0, -1};
         }},
        {600, [&] {
             CHECK(shows(State::Ok, 8.0) && status().source == Source::Last && near(ph.temperature, 24.5));
         }},
        {400, [&] {
             CHECK(shows(State::Ok, 8.0) && status().source == Source::Fixed && near(ph.temperature, 25));
             sensor(26);
         }},
        {5, [&] {
             CHECK(status().source == Source::Sensor && near(ph.temperature, 26));
             ph.cut_at = ezosim::g_now + 500;  // its supply fails for a moment
         }},
        {5, [&] { CHECK(shows(State::Ok, 8.0) && near(ph.temperature, 26)); }},
        {20, [&] {
             CHECK(ph.written == written);
             ph.value = 14;  // the cable is pulled out
         }},
        {8, [&] {
             CHECK(status().state == State::Implausible);
             ph.value = 7;
         }},
        {10, [&] {
             CHECK(shows(State::Ok, 7));
             ph.plugged_in = false;
         }},
        {10, [&] {
             CHECK(status().state == State::NoEzo && status().ezo.kind == Kind::Ph);
             ph.plugged_in = true;
             ph.power_on();
             ph.points = 0;
         }},
        {20, [&] {
             CHECK(shows(State::Uncalibrated, 7) && status().points == 0);
             ph.plugged_in = false;  // an EZO EC as delivered instead
         }},
        {10, [&] {
             ph = ezosim::Circuit{};
             ph.type = "EC";
             ph.firmware = "2.16";
             ph.points = 2;
             ph.value = 53060;
             ph.power_on();
         }},
        {20, [&] {
             CHECK(shows(State::Ok, 53060) && near(status().value.salinity, 35) && status().ezo.kind == Kind::Ec);
             CHECK(std::string(status().ezo.firmware) == "2.16" && near(ph.temperature, 26));
             ph.value = 0;  // taken out of the water
         }},
        {8, [&] {
             CHECK(status().state == State::Implausible);
             ph.plugged_in = false;
         }},
        {10, [&] {
             ph = ezosim::Circuit{};
             ph.type = "ORP";
             ph.power_on();
         }},
        {20, [&] {
             CHECK(status().state == State::WrongEzo && status().ezo.kind == Kind::Other);
             g_config.temperature_only = true;  // nothing is reported, and nobody asks the EZO
         }},
        {5, [&] {
             CHECK(status().state == State::Off && status().ezo.kind == Kind::None);
             ph.last_command = "";
         }},
        {20, [&] {
             CHECK(status().state == State::Off && ph.last_command.empty());
             g_config = {false, meter::config::Source::Fixed, 21};
             ph = ezosim::Circuit{};
             ph.power_on();
         }},
        {20, [&] {
             CHECK(shows(State::Uncalibrated, 7.5) && near(ph.temperature, 21) && status().source == Source::Fixed);
             g_config = {};
         }},
        {5, [&] {
             CHECK(status().source == Source::Sensor);
             g_config.temperature_only = true;
         }},
        {5, [&] {
             ph = ezosim::Circuit{};  // meanwhile another one: it is looked for again
             ph.type = "EC";
             ph.value = 1413;
             ph.power_on();
             g_config = {};
         }},
        {20, [&] { CHECK(status().ezo.kind == Kind::Ec && shows(State::Uncalibrated, 1413)); }},
    });

    // an hour with noise on the line, about one byte of 500 is wrong: readings are lost or have a
    // wrong digit, the value stays. In the middle of it the tick counter starts again at 0, as it
    // does every 49.7 days.
    ezosim::g_now = 0x1p32 - 1800e3;
    ph = ezosim::Circuit{};
    ph.power_on();
    ph.points = 1;
    ph.value = 8.2f;
    ezosim::g_disturbed = 500;
    std::vector<Step> steps = {{30, [] {}}};
    for (int i = 0; i < 1800; ++i) steps.push_back({2, [] { CHECK(shows(State::Ok, 8.2)); }});
    play(std::move(steps));

    // much more of it: the EZO is lost now and then and found again, but nothing wrong is reported
    ph.points = 3;
    ezosim::g_disturbed = 40;
    static int found = 0;
    steps = {{30, [] {}}};
    for (int i = 0; i < 1800; ++i)
        steps.push_back({2, [] {
                             const State s = status().state;
                             CHECK(s == State::Starting || s == State::Ok || s == State::NoEzo);
                             found += s == State::Ok;
                         }});
    play(std::move(steps));
    CHECK(found > 1700 && found < 1800);
    ezosim::g_disturbed = 0;
}

int main() {
    test_filter();
    test_plausible();
    test_names();
    test_compensation();
    test_json();
    test_task();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
