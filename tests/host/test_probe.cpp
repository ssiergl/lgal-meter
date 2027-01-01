// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host tests of pH and conductivity: the steady value with its states and the temperature for the
// compensation (meter/probe_core.h), its JSON (meter/state_json.h), and the task that measures
// (components/meter_app/src/probe.cpp) and calibrates (cal.cpp) with a simulated EZO circuit.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

#include "ezo_sim.h"
#include "flash_sim.h"
#include "freertos/task.h"
#include "lgal/ota.h"
#include "lgal/settings.h"
#include "lgal/supply.h"
#include "lgal/timesync.h"
#include "meter/cal.h"
#include "meter/condition.h"
#include "meter/config.h"
#include "meter/history.h"
#include "meter/probe.h"
#include "meter/readings.h"
#include "meter/state_json.h"
#include "meter/temperature.h"

using namespace meter::probe;
using meter::Variant;
using meter::ezo::Kind;
using Source = Compensation::Source;
namespace cal = meter::cal;
namespace condition = meter::condition;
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
    f.wrong();  // at once as well
    CHECK(f.state() == State::WrongEzo);
    f.lost();
    CHECK(f.state() == State::NoEzo);
    f.found(Kind::Ec, 2);
    good(f, {1413, 1413, 1413, 1413});
    CHECK(f.state() == State::Ok);
    f.wrong();
    CHECK(f.state() == State::WrongEzo);
    f.found(Kind::Ec, 2);  // nothing is left of the one before
    CHECK(f.state() == State::Starting && f.value() == 0);
}

static void test_variant() {
    using meter::fits, meter::variant_of;
    CHECK(variant_of("ph") == Variant::Ph && variant_of("ec") == Variant::Ec && variant_of("temp") == Variant::Temp);
    for (const char* none : {"", "p", "pH", "phx", "orp"}) CHECK(variant_of(none) == Variant::Unknown);
    const struct {
        Variant variant;
        bool ph, ec;
    } kFits[] = {{Variant::Unknown, true, true}, {Variant::Ph, true, false}, {Variant::Ec, false, true}, {Variant::Temp, false, false}};
    for (const auto& f : kFits) {
        CHECK(fits(f.variant, Kind::Ph) == f.ph && fits(f.variant, Kind::Ec) == f.ec);
        CHECK(!fits(f.variant, Kind::Other) && !fits(f.variant, Kind::None));
    }
}

static void test_plausible() {
    for (float ph : {2.0f, 4.0f, 7.0f, 8.2f, 10.06f, 12.0f}) CHECK(plausible(Kind::Ph, ph));
    for (float ph : {0.0f, 1.99f, 12.01f, 14.0f, -1.2f}) CHECK(!plausible(Kind::Ph, ph));
    for (float ec : {0.07f, 84.0f, 1413.0f, 53000.0f, 111900.0f}) CHECK(plausible(Kind::Ec, ec));
    CHECK(!plausible(Kind::Ec, 0));
}

static void test_names() {
    constexpr State kAll[] = {State::Off,          State::Starting,    State::Calibrating, State::Ok,
                              State::Uncalibrated, State::Implausible, State::WrongEzo,    State::NoEzo};
    std::string names, faults, values, circuits;
    for (State s : kAll) {
        names += std::string(state_name(s)) + " ";
        if (is_fault(s)) faults += std::string(state_name(s)) + " ";
        if (has_value(s)) values += std::string(state_name(s)) + " ";
        if (has_ezo(s)) circuits += std::string(state_name(s)) + " ";
    }
    CHECK(names == "off starting calibrating ok uncalibrated implausible wrong_ezo no_ezo ");
    CHECK(circuits == "starting calibrating ok uncalibrated implausible ");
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
static std::string json(const Status& s, const meter::Calibration& c = {}, meter::limits::Side limit = {}) {
    lgal::Json j;
    j.obj();
    meter::write_probe(j, s, c, limit);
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
    CHECK(json(s) == R"({"probe":{"state":"ok","kind":"ph","ph":8.213,"condition":null,"limit":null,)"
                     R"("calibration":{"points":3,"calibrated_at":null,"due_at":null,"due":false},)"
                     R"("compensation":{"celsius":25.43,"source":"sensor"},"firmware":"2.17"}})");
    s.has_slope = true;
    s.slope = {91.3f, 92.1f, -9.4f, true};
    CHECK(json(s, {1798500000, 1801178400, true})
              .find(R"("condition":"good","limit":null,"calibration":{"points":3,"calibrated_at":1798500000,"due_at":1801178400,"due":true},)") !=
          std::string::npos);
    CHECK(json(s, {}, meter::limits::Side::High).find(R"("limit":"high",)") != std::string::npos);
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
    for (const Kind kind : {Kind::Ph, Kind::Ec}) {  // one for the other variant: nothing of it counts
        s.ezo = {kind, "2.16"};
        CHECK(json(s) == std::string(R"({"probe":{"state":"wrong_ezo","kind":")") + ezo::kind_name(kind) +
                             R"(","firmware":"2.16"}})");
    }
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
static Variant g_variant = Variant::Unknown;
static lgal::timesync::Status g_time{};
static bool g_updating = false;
static bool g_resetting = false;  // to the factory state
static void (*g_before_reset)() = nullptr;
static void (*g_after_erasing)() = nullptr;
static std::string g_history;  // "calibration:good restored: "

namespace meter {
temperature::Status temperature::status() { return g_sensor; }
config::Config config::get() { return g_config; }
Variant variant() { return g_variant; }
void history::note(const char* code, const char* what, history::By) { g_history += std::string(code) + ":" + what + " "; }
}  // namespace meter
meter::limits::Status meter::limits::status() { return {"ph", Side::Low, Side::High}; }
lgal::timesync::Status lgal::timesync::status() { return g_time; }
const char* lgal::timesync::timezone() { return "CET-1CEST,M3.5.0,M10.5.0/3"; }
lgal::supply::State lgal::supply::state() { return State::Low; }
bool lgal::ota::in_progress() { return g_updating; }
bool lgal::settings::resetting() { return g_resetting; }
void lgal::settings::set_factory_reset_hook(void (*prepare)(), void (*keep)()) {
    g_before_reset = prepare;
    g_after_erasing = keep;
}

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
    ezosim::g_alive = ezosim::g_now;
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
    g_variant = Variant::Temp;  // nobody looks for an EZO
    CHECK(start() && !g_task && status().state == State::Off);
    g_variant = Variant::Unknown;
    CHECK(start() && g_task && status().state == State::Starting && status().ezo.kind == Kind::None);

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
             ph.plugged_in = false;
         }},
        {10, [&] {
             CHECK(status().state == State::NoEzo && status().ezo.kind == Kind::None);  // it was of no use
             g_config = {meter::config::Source::Fixed, 21};
             ph = ezosim::Circuit{};
             ph.power_on();
         }},
        {20, [&] {
             CHECK(shows(State::Uncalibrated, 7.5) && near(ph.temperature, 21) && status().source == Source::Fixed);
             g_config = {};
         }},
        {5, [&] { CHECK(status().source == Source::Sensor); }},
    });

    // An LGAL Meter pH and an LGAL Meter EC with the EZO of the other one, then with the right one
    for (const Variant v : {Variant::Ph, Variant::Ec}) {
        g_variant = v;
        const Kind right = v == Variant::Ph ? Kind::Ph : Kind::Ec, wrong = v == Variant::Ph ? Kind::Ec : Kind::Ph;
        const auto plug_in = [&](Kind kind) {
            ph = ezosim::Circuit{};
            ph.type = kind == Kind::Ph ? "pH" : "EC";
            ph.value = kind == Kind::Ph ? 8.2f : 1413;
            ph.points = 2;
            ph.power_on();
        };
        plug_in(wrong);
        play({
            {20, [&] {
                 CHECK(status().state == State::WrongEzo && status().ezo.kind == wrong && ph.readings == 0);
                 CHECK(status().points == 0 && !status().has_slope && status().k == 0);
                 CHECK(cal::request({.action = cal::Request::Action::Start}) == cal::Error::NoEzo);
                 CHECK(cal::request({.action = cal::Request::Action::Clear}) == cal::Error::NoEzo);
                 ph.plugged_in = false;
             }},
            {10, [&] {
                 CHECK(status().state == State::NoEzo && status().ezo.kind == Kind::None);
                 plug_in(right);
             }},
            {20, [&] {
                 CHECK(shows(State::Ok, right == Kind::Ph ? 8.2 : 1413) && status().ezo.kind == right && status().points == 2);
                 ph.plugged_in = false;
             }},
            {10, [&] { CHECK(status().state == State::NoEzo && status().ezo.kind == right); }},
        });
    }
    g_variant = Variant::Unknown;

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

// ---------------------------------------------------------------------------
using Action = cal::Request::Action;
using CalState = cal::State;

static cal::Error ask(Action a) { return cal::request({.action = a}); }
static cal::Error start_cal(uint8_t points) { return cal::request({.action = Action::Start, .points = points}); }
static cal::Error store(float value) {
    return cal::request({.action = Action::Store, .has_value = true, .value = value});
}
static bool is(CalState s, cal::Failure f = cal::Failure::None) { return cal::status().state() == s && cal::status().failure() == f; }
static bool pending() {  // in the flash
    const auto it = flashsim::g_flash.find("cal_before");
    return it != flashsim::g_flash.end() && it->second.at(4);  // behind the version
}

// An EZO pH with a probe that has been in the tank for long. Its calibration is old, it shows 8.29
// instead of 8.2.
static void in_the_tank() {
    auto& ph = ezosim::g_ezo;
    ph = ezosim::Circuit{};
    ph.probe.connected = true;
    ph.probe.dip(8.2, 25, 0.01);
    ph.cal = {.offset = 0, .acid = 97, .base = 98};
    ph.points = 2;
    ph.power_on();
    sensor(25);
}
// As in the core, up to the restart
static void factory_reset() {
    g_resetting = true;
    g_before_reset();
    flashsim::g_flash.clear();
    g_after_erasing();
}
// The probe and the sensor, into another solution
static void dip(double solution, float celsius) {
    ezosim::g_ezo.probe.dip(solution, static_cast<double>(celsius));
    sensor(celsius);
}
// The next calibration is due after the months of the settings, and only a clock that is right can say so
static void reminds(int64_t calibrated_at) {
    const auto time = g_time;
    const meter::config::Config settings = g_config;
    const int64_t next = calibrated_at + 90 * 86400 - 3600;  // from 29 December to 29 March, then it is summer time
    const auto due = [](int64_t utc, bool valid) {
        g_time.utc = utc;
        g_time.valid = valid;
        return meter::readings().calibration.due;
    };
    g_config.remind_months = 3;
    CHECK(meter::readings().calibration.at == calibrated_at && meter::readings().calibration.due_at == next);
    CHECK(!due(next - 1, true) && due(next, true) && !due(next, false));
    g_config.remind_months = 0;
    CHECK(meter::readings().calibration.at == calibrated_at && meter::readings().calibration.due_at == 0 && !due(next, true));
    g_time = time;
    g_config = settings;
}

static void test_calibrating() {
    std::printf("Probe: calibrating\n");
    using cal::Error;
    using cal::Failure;
    constexpr uint8_t mid = cal::bit(ezo::Point::Mid), high = cal::bit(ezo::Point::High);
    auto& ph = ezosim::g_ezo;
    static int written = 0, commits = 0, readings = 0;
    in_the_tank();
    CHECK(is(CalState::Idle) && condition::records().count == 0);
    g_time = {.valid = true, .source = lgal::timesync::Source::Rtc, .utc = 1798500000, .last_ntp_sync = 0, .rtc_ok = true, .rtc_lost = false};
    play({
        {20, [&] {
             CHECK(shows(State::Ok, 8.29) && status().points == 2);
             CHECK(status().has_slope && near(status().slope.acid, 97) && near(status().slope.base, 98) && status().k == 0);
             written = ph.written;
             commits = flashsim::g_commits;
             g_updating = true;  // it ends in a restart
             CHECK(start_cal(0) == Error::Updating && ask(Action::Clear) == Error::Updating && is(CalState::Idle));
             CHECK(ask(Action::Cancel) == Error::NotRunning);
             g_updating = false;
             CHECK(!cal::busy() && start_cal(0) == Error::None && cal::busy());
             CHECK(is(CalState::Preparing) && start_cal(0) == Error::Running);
         }},
        {8, [&] {
             CHECK(is(CalState::Waiting) && cal::status().can_restore() && ph.written == written);
             CHECK(status().state == State::Calibrating && json(status()).find(R"("ph":null)") != std::string::npos);
             readings = ph.readings;
             dip(7.02, 20);  // what a solution with pH 7.00 at 25 °C has at 20 °C
         }},
        {90, [&] {
             CHECK(cal::status().fits() && cal::status().steady_percent() == 100 && near(ph.temperature, 20));
             CHECK(std::abs(ph.readings - readings - 45) <= 1);
             CHECK(flashsim::g_commits == commits && store(7) == Error::None && is(CalState::Storing));
         }},
        {8, [&] {
             CHECK(is(CalState::Waiting) && cal::status().at() == 1 && pending() && ph.points == 1);
             dip(10.05, 20);
         }},
        {90, [&] { CHECK(near(cal::status().reading(), 9.81, 0.01) && store(10) == Error::None); }},
        {8, [&] {
             CHECK(is(CalState::Done) && !pending() && ph.points == 2 && status().state == State::Calibrating);
             CHECK(ph.points_stored == "mid 7.02 in 7.02, high 10.05 in 10.05, ");
             CHECK(flashsim::g_commits == commits + 3);  // the old calibration, that it is over, and the new one
             CHECK(condition::records().count == 1 && condition::calibrated_at(Kind::Ph, 2) == 1798500000);
             const condition::Record r = condition::records().record[0];
             CHECK(r.kind == Kind::Ph && r.count == 2 && r.steps[1].point == ezo::Point::High && near(r.steps[1].value, 10));
             CHECK(r.has_slope && near(r.slope.acid, 100) && near(r.slope.base, 92.1, 0.2) && near(r.slope.offset, -9.4, 0.1));
             g_time.utc += 1000;
             dip(8.2, 25);
         }},
        {45, [&] {
             CHECK(near(cal::status().reading(), 8.2, 0.003));
             CHECK(ask(Action::Finish) == Error::None && is(CalState::Idle));
         }},
        {3, [&] { CHECK(!has_value(status().state)); }},
        {17, [&] {
             CHECK(status().state == State::Ok && near(status().value.value, 8.2, 0.003) && status().points == 2);
             CHECK(status().has_slope && near(status().slope.base, 92.1, 0.2));
         }},

        // given up in the middle: what it had before is there again
        {1, [&] { CHECK(start_cal(0) == Error::None); }},
        {8, [&] { dip(7, 21); }},
        {90, [&] { CHECK(store(7) == Error::None); }},
        {8, [&] { CHECK(ph.points == 1 && ask(Action::Cancel) == Error::None && is(CalState::Restoring) && pending()); }},
        {8, [&] {
             CHECK(is(CalState::Idle) && !pending() && ph.points == 2 && status().state != State::Calibrating);
             dip(8.2, 25);
         }},
        {45, [&] {
             CHECK(status().state == State::Ok && near(status().value.value, 8.2, 0.003) && status().points == 2);
             CHECK(condition::records().count == 1);
             reminds(1798500000);
         }},

        // one point again, with a solution from another maker
        {1, [&] { CHECK(start_cal(high) == Error::None && cal::status().step(0).bottle == 25); }},
        {8, [&] { dip(9.95, 25); }},
        {90, [&] { CHECK(cal::request({.action = Action::Store, .bottle = 20, .has_value = true, .value = 10}) == Error::None); }},
        {8, [&] {
             CHECK(is(CalState::Done) && status().state == State::Calibrating && condition::records().count == 2);
             CHECK(condition::records().record[0].utc == 1798501000 && condition::records().record[0].count == 1);
             CHECK(ph.points_stored.ends_with("high 9.95 in 9.95, "));
             CHECK(ask(Action::Finish) == Error::None);
             g_time.valid = false;
         }},
        {4, [&] {
             CHECK(is(CalState::Idle) && status().state == State::Starting);
             dip(8.2, 25);
         }},
        {40, [&] {
             CHECK(status().state == State::Ok && near(status().value.value, 8.2, 0.003));
             CHECK(ask(Action::Clear) == Error::None && is(CalState::Clearing));
         }},
        {15, [&] {
             CHECK(is(CalState::Idle) && ph.points == 0 && status().state == State::Uncalibrated);
             CHECK(!status().has_slope && condition::calibrated_at(Kind::Ph, 0) == 0);
             CHECK(ph.refused == 0);  // it never got a command that it does not know
             CHECK(start_cal(high) == Error::InvalidPoints);
             CHECK(start_cal(0) == Error::None && cal::status().step(1).bottle == 20);  // it is still on the shelf
             CHECK(ask(Action::Cancel) == Error::None && is(CalState::Idle));
             CHECK(g_history == "calibration:good calibration:good cleared: ");  // nothing of the one that was given up
         }},
    });

    // the power fails with half a calibration, and it does not come back with the EZO at first
    in_the_tank();
    play({
        {20, [&] {
             CHECK(shows(State::Ok, 8.29));
             CHECK(start_cal(0) == Error::None);
         }},
        {8, [&] { dip(7, 25); }},
        {90, [&] { CHECK(store(7) == Error::None); }},
        {8, [&] {
             CHECK(ph.points == 1 && pending());
             ph.plugged_in = false;
         }},
    });
    CHECK(ask(Action::Cancel) == Error::None);  // it is forgotten with the restart
    CHECK(condition::records().count == 2);
    flashsim::g_flash.erase("cal_records");
    g_variant = Variant::Temp;  // without an EZO for a while: the old calibration waits for it
    CHECK(start() && pending());
    g_variant = Variant::Unknown;
    start();
    CHECK(condition::records().count == 0);  // what is in the flash counts
    CHECK(is(CalState::Restoring, Failure::Interrupted) && status().state == State::Starting);
    play({
        {10, [&] {
             CHECK(is(CalState::Restoring, Failure::Interrupted) && status().state == State::NoEzo && !cal::busy());
             CHECK(ask(Action::Cancel) == Error::Busy && start_cal(0) == Error::Running && pending());
             dip(8.2, 25);
             ph.plugged_in = true;
             ph.power_on();
         }},
        {45, [&] {
             CHECK(is(CalState::Idle, Failure::Interrupted) && !pending() && ph.points == 2);
             CHECK(shows(State::Ok, 8.29) && status().points == 2);
             CHECK(start_cal(0) == Error::None);
         }},
        // the same with an EZO for something else afterwards: it does not get it, and an LGAL Meter pH
        // waits for the right one
        {8, [&] { dip(7, 25); }},
        {90, [&] { CHECK(store(7) == Error::None); }},
        {8, [&] {
             CHECK(pending() && ask(Action::Cancel) == Error::None);
             ph.plugged_in = false;
         }},
        {10, [&] {
             CHECK(is(CalState::Restoring) && pending());
             ph = ezosim::Circuit{};
             ph.type = "EC";
             ph.power_on();
             g_variant = Variant::Ph;
         }},
        {15, [&] {
             CHECK(is(CalState::Restoring) && pending() && status().ezo.kind == Kind::Ec);
             g_variant = Variant::Unknown;
         }},
        {15, [&] {
             CHECK(is(CalState::Idle, Failure::NotRestored) && !pending() && ph.last_command.find("Import") == std::string::npos);
             CHECK(status().ezo.kind == Kind::Ec);
         }},
    });

    // a factory reset erases the flash. With half a calibration in the EZO the old one outlasts it
    in_the_tank();
    play({
        {20, [&] {
             factory_reset();
             CHECK(flashsim::g_flash.empty());
             g_resetting = false;
             CHECK(start_cal(0) == Error::None);
         }},
        {8, [&] { dip(7, 25); }},
        {90, [&] { CHECK(store(7) == Error::None); }},
        {8, [&] {
             CHECK(is(CalState::Waiting) && ph.points == 1);
             dip(10, 25);
         }},
        {90, [&] {
             CHECK(store(10) == Error::None);
             factory_reset();
             CHECK(flashsim::g_flash.size() == 1 && pending());
         }},
        {8, [&] { CHECK(is(CalState::Storing) && ph.points == 1); }},  // nothing more happens until the restart
    });
    g_resetting = false;
    dip(8.2, 25);
    CHECK(start() && is(CalState::Restoring, Failure::Interrupted));
    play({{45, [&] {
               CHECK(is(CalState::Idle, Failure::Interrupted) && !pending());
               CHECK(shows(State::Ok, 8.29) && status().points == 2);
           }}});

    // old firmware: it cannot be given back. The circuit refuses the point above pH 7 alone, although
    // this probe is so good that it nearly shows 10. The temperature sensor fails.
    in_the_tank();
    ph.firmware = "1.98";
    ph.high_needs_low = true;
    ph.probe.base = 99.5;
    play({
        {20, [&] { CHECK(start_cal(0) == Error::None); }},
        {8, [&] {
             CHECK(is(CalState::Waiting) && !cal::status().can_restore());
             dip(7, 25);
             g_sensor = {temperature::State::NoSensor, 0, -1};
         }},
        {90, [&] {
             CHECK(!cal::status().has_celsius() && store(7) == Error::NoTemperature);
             CHECK(cal::request({.action = Action::Store, .source = cal::Request::Celsius::Typed, .celsius = 25}) == Error::None);
         }},
        {8, [&] {
             CHECK(cal::status().at() == 1 && !pending());
             dip(10, 25);
         }},
        {90, [&] { CHECK(store(10) == Error::None); }},
        {8, [&] {
             CHECK(is(CalState::Waiting, Failure::NotStored) && cal::status().at() == 1);
             CHECK(ask(Action::Cancel) == Error::None && is(CalState::Idle, Failure::NotRestored));
         }},
    });

    // an EZO that was not calibrated is as before afterwards, with old firmware too
    for (const char* firmware : {"1.98", "2.17"}) {
        in_the_tank();
        ph.firmware = firmware;
        ph.points = 0;
        ph.cal = {};
        play({
            {20, [&] { CHECK(status().state == State::Uncalibrated && start_cal(0) == Error::None); }},
            {8, [&] {
                 CHECK(is(CalState::Waiting) && cal::status().can_restore());
                 dip(7, 25);
             }},
            {90, [&] { CHECK(store(7) == Error::None); }},
            {8, [&] { CHECK(ph.points == 1 && pending() && ask(Action::Cancel) == Error::None); }},
            {8, [&] {
                 CHECK(is(CalState::Idle) && ph.points == 0 && near(static_cast<float>(ph.cal.offset), 0) && !pending());
             }},
        });
    }

    // an EZO that is there but does not take its calibration back: it does not go on for ever
    in_the_tank();
    ph.import_is_silent = true;
    play({
        {20, [&] { CHECK(start_cal(0) == Error::None); }},
        {8, [&] { dip(7, 25); }},
        {90, [&] { CHECK(store(7) == Error::None); }},
        {8, [&] { CHECK(ask(Action::Cancel) == Error::None); }},
        {20, [&] { CHECK(is(CalState::Restoring) && pending()); }},
        {60, [&] {
             CHECK(is(CalState::Idle, Failure::NotRestored) && !pending() && status().points == 1);
             CHECK(start_cal(0) == Error::None);  // the next time it only takes a while
         }},
        {90, [&] { CHECK(store(7) == Error::None); }},
        {8, [&] { CHECK(ask(Action::Cancel) == Error::None); }},
        {10, [&] {
             CHECK(is(CalState::Restoring));
             ph.import_is_silent = false;
         }},
        {20, [&] { CHECK(is(CalState::Idle) && status().points == 1); }},
    });

    // the probe is taken out in the last moment; and the EZO understands another value
    in_the_tank();
    play({
        {20, [&] { CHECK(start_cal(mid) == Error::None); }},
        {8, [&] { dip(7, 25); }},
        {90, [&] {
             CHECK(store(7) == Error::None);
             dip(4, 25);
             ph.probe.dip(4, 25, 0.01);
         }},
        {8, [&] {
             CHECK(is(CalState::Waiting, Failure::NotStored) && ph.points_stored.empty() && !pending());
             dip(7, 25);
             ph.sent = "Cal,mid,7.00";
             ph.received = "Cal,mid,5.00";
         }},
        {90, [&] { CHECK(store(7) == Error::None); }},
        {8, [&] {
             CHECK(is(CalState::Waiting, Failure::NotStored) && ph.points_stored == "mid 5.00 in 7.00, " && pending());
             ph.sent = "";
         }},
        {90, [&] { CHECK(!cal::status().fits() && ask(Action::Cancel) == Error::None); }},
        {8, [&] { CHECK(is(CalState::Idle) && near(static_cast<float>(ph.cal.offset), 0)); }},
        {8, [&] { ph.plugged_in = false; }},
        {10, [&] { CHECK(status().state == State::NoEzo && start_cal(mid) == Error::NoEzo && is(CalState::Idle)); }},
    });

    // the EZO is taken out while it waits; and the calibration is forgotten
    in_the_tank();
    play({
        {20, [&] { CHECK(start_cal(mid) == Error::None); }},
        {20, [&] {
             CHECK(cal::status().has_reading());
             ph.plugged_in = false;
         }},
        {10, [&] {
             CHECK(!cal::status().has_reading() && status().state == State::NoEzo && is(CalState::Waiting));
             CHECK(store(7) == Error::NotSteady);
             ph.plugged_in = true;
             ph.power_on();
             dip(7, 25);
         }},
        {20, [&] { CHECK(cal::status().has_reading() && status().state == State::Calibrating && store(7) == Error::NotSteady); }},
        {70, [&] { CHECK(store(7) == Error::None); }},
        {8, [&] {
             CHECK(is(CalState::Done) && ask(Action::Finish) == Error::None);
             dip(8.2, 25);
         }},
        {20, [&] { CHECK(status().state == State::Ok && status().points == 1 && start_cal(mid) == Error::None); }},
        {1790, [&] { CHECK(is(CalState::Waiting)); }},
        {20, [&] { CHECK(is(CalState::Idle, Failure::Forgotten)); }},
        {20, [&] { CHECK(status().state == State::Ok && near(status().value.value, 8.2, 0.12)); }},
    });

    // noise on the line, about one byte of 500 is wrong: it takes longer, but in the end the EZO has
    // the right points or what it had before
    static int stored = 0, restored = 0;
    for (int i = 0; i < 40; ++i) {
        ezosim::g_disturbed = 0;
        in_the_tank();
        const bool cancel = i % 2;
        std::vector<Step> steps = {
            {20, [&] {
                 ezosim::g_disturbed = 500;
                 CHECK(start_cal(mid) == Error::None);
             }},
            {30, [&] { dip(7, 25); }},
            {90, [&] { store(7); }},
        };
        if (cancel) steps.push_back({15, [&] { ask(Action::Cancel); }});
        steps.push_back({60, [&] {
                             const auto offset = static_cast<float>(ph.cal.offset);
                             stored += is(CalState::Done);
                             restored += is(CalState::Idle);
                             CHECK(!is(CalState::Done) || near(offset, -9.4, 0.3));
                             CHECK(!is(CalState::Idle) || near(offset, 0));
                             ask(Action::Finish), ask(Action::Cancel);
                         }});
        steps.push_back({60, [] {}});
        play(std::move(steps));
    }
    ezosim::g_disturbed = 0;
    CHECK(stored >= 18 && restored >= 18);
    CHECK(flashsim::g_open == 0);
}

// The same with an EZO EC in sea water of 53.06 mS/cm at 25 °C: with a cell constant of k it shows
// 58 mS/cm there.
static void in_the_tank_ec(double k) {
    in_the_tank();
    auto& ec = ezosim::g_ezo;
    ec.type = "EC";
    ec.firmware = "2.16";
    ec.probe.dip(53060, 25, 0.01);
    ec.probe.factor = 1.2 / k;
    ec.cal = {.dry = 3 * k, .high_at = 1.1 * 53000, .high = 53000, .k = k};
    ec.points = 1;
}

static void test_calibrating_ec() {
    std::printf("Probe: calibrating conductivity\n");
    using cal::Error;
    using cal::Failure;
    constexpr uint8_t dry = cal::bit(ezo::Point::Dry), low = cal::bit(ezo::Point::Low), high = cal::bit(ezo::Point::High);
    auto& ec = ezosim::g_ezo;
    // the actual conductivity of a solution that has this one at 25 °C
    const auto solution = [](float us_cm, float celsius) { dip(static_cast<double>(cal::at_celsius(Kind::Ec, us_cm, 25, celsius)), celsius); };

    // dry, then one solution at 22 °C; back in the tank it has 26 °C. The cell constant stays the
    // same, also when the EZO forgets it with the old calibration.
    for (bool forgets : {false, true}) {
        in_the_tank_ec(10);
        ec.clear_forgets_k = forgets;
        play({
            {20, [&] {
                 CHECK(status().state == State::Ok && near(status().value.value, 57884, 5));
                 CHECK(start_cal(0) == Error::None);
             }},
            {8, [&] {
                 CHECK(is(CalState::Waiting) && cal::status().can_restore() && cal::status().kind() == Kind::Ec);
                 CHECK(status().state == State::Calibrating && json(status()).find(R"("us_cm":null)") != std::string::npos);
                 CHECK(!cal::status().fits() && ask(Action::Store) == Error::NotSteady);  // still in the tank
                 dip(0, 22);
             }},
            {90, [&] { CHECK(cal::status().fits() && ask(Action::Store) == Error::None); }},
            {8, [&] {
                 CHECK(is(CalState::Waiting) && cal::status().at() == 1 && pending() && ec.points == 0);
                 CHECK(ec.points_stored == "clear, dry 0.00 in 0.00, " && near(static_cast<float>(ec.cal.k), 10));
                 solution(53000, 22);
             }},
            {90, [&] {
                 CHECK(near(ec.temperature, 25) && near(cal::status().reading(), 59875, 10));
                 CHECK(store(53000) == Error::None);
             }},
            {8, [&] {
                 CHECK(is(CalState::Done) && !pending() && ec.points == 1);
                 const condition::Record r = condition::records().record[0];
                 CHECK(r.kind == Kind::Ec && r.count == 2 && near(r.steps[1].value, 53000) && !r.has_slope && r.utc == 0);
                 CHECK(ec.points_stored.find("clear, dry 0.00 in 0.00, single 49896.00 in 49895.") == 0);
                 solution(53060, 26);
             }},
            {45, [&] {
                 CHECK(near(ec.temperature, 26) && near(cal::status().reading(), 53060, 60));
                 CHECK(ask(Action::Finish) == Error::None);
             }},
            {20, [&] {
                 CHECK(status().state == State::Ok && near(status().value.value, 53060, 60) && status().points == 1);
                 CHECK(near(status().k, 10) && !status().has_slope && ec.refused == 0);
             }},
        });
    }

    // two solutions and another probe, first with the wrong cell constant: no solution fits
    in_the_tank_ec(1);
    ec.probe.factor = 0.12;
    ec.export_without_k = true;
    play({
        {20, [&] {
             CHECK(cal::request({.action = Action::Start, .points = dry | low | high, .k = 1}) == Error::None);
         }},
        {8, [&] { dip(0, 25); }},
        {90, [&] { CHECK(ask(Action::Store) == Error::None); }},
        {8, [&] { solution(12880, 25); }},
        {90, [&] { CHECK(near(cal::status().reading(), 1546, 1) && store(12880) == Error::WrongSolution); }},
        {1, [&] { CHECK(ask(Action::Cancel) == Error::None); }},
        {15, [&] {
             CHECK(is(CalState::Idle) && ec.points == 1 && near(static_cast<float>(ec.cal.high), 53000));
             CHECK(cal::request({.action = Action::Start, .points = dry | low | high, .k = 10}) == Error::None);
             dip(0, 25);
         }},
        {90, [&] { CHECK(ask(Action::Store) == Error::None); }},
        {8, [&] {
             CHECK(near(static_cast<float>(ec.cal.k), 10));
             solution(12880, 21);
         }},
        {90, [&] { CHECK(store(12880) == Error::None); }},
        {8, [&] {
             CHECK(is(CalState::Waiting) && cal::status().at() == 2 && ec.points == 0);
             solution(80000, 21);
         }},
        {90, [&] { CHECK(store(80000) == Error::None); }},
        {8, [&] {
             CHECK(is(CalState::Done) && ec.points == 2 && condition::records().record[0].count == 3);
             // that was not a good idea: everything back, also the cell constant
             CHECK(ask(Action::Cancel) == Error::None);
         }},
        {15, [&] {
             CHECK(is(CalState::Idle) && !pending() && ec.points == 1);
             CHECK(near(static_cast<float>(ec.cal.k), 1) && near(static_cast<float>(ec.cal.high), 53000));
             CHECK(condition::records().record[0].count == 2);  // that one is not among them
             ec.plugged_in = false;
         }},
        {10, [&] { in_the_tank(); }},
        {20, [&] { CHECK(status().ezo.kind == Kind::Ph && status().has_slope && status().k == 0); }},
    });
    CHECK(flashsim::g_open == 0);
}

int main() {
    test_filter();
    test_variant();
    test_plausible();
    test_names();
    test_compensation();
    test_json();
    test_task();
    test_calibrating();
    test_calibrating_ec();
    CHECK(ezosim::g_watched && ezosim::g_silence < 6000);  // the watchdog waits for 10 s
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
