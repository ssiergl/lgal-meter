// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// Host test of the A/D converter driver (components/meter_hal/src/ads1115.cpp) and of the task that
// measures the temperature (components/meter_app/src/temperature.cpp), against a simulated ADS1115
// in the circuit of the board. Registers and times from the data sheet, SBAS444E.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "esp_task_wdt.h"
#include "freertos/task.h"
#include "lgal/i2c_bus.h"
#include "meter/adjust.h"
#include "meter/ads1115.h"
#include "meter/config.h"
#include "meter/temperature.h"
#include "rtd_circuit.h"

using namespace meter;
using ads1115::Input;
using temperature::State;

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

// ---------------------------------------------------------------------------
// The chip: pointer, conversion and config register; a conversion takes its time
struct i2c_master_dev_t {
    static constexpr uint16_t kReset = 0x8583;

    bool present = true;
    uint32_t conversion_ms = 125;
    rtd::Raw input = {0, 0};

    uint8_t pointer = 0;
    uint16_t config = kReset, conversion = 0;
    uint32_t done_at = 0;
    bool started = false;

    void write_config(uint16_t v, uint32_t now) {
        CHECK((v & 0x8000) && now >= done_at);  // starting while it still converts has no effect
        CHECK((v & 0x0FFF) == 0x0903);          // ±0.512 V, single conversion, 8 samples/s, no comparator
        config = v;
        done_at = now + conversion_ms;
        started = true;
    }
    uint16_t read(uint32_t now) const {
        const bool ready = now >= done_at;
        if (pointer == 1) return static_cast<uint16_t>((config & 0x7FFF) | (ready ? 0x8000 : 0));
        if (!ready || !started) return conversion;  // still the last result
        switch (config >> 12 & 7) {
            case 0b000: return static_cast<uint16_t>(input.sensor);     // A0-A1
            case 0b011: return static_cast<uint16_t>(input.reference);  // A2-A3
            default: return 0xDEAD;
        }
    }
};

struct TimeIsUp {};
static i2c_master_dev_t g_chip;
static bool g_restart = false;  // the chip loses its supply for a moment during the next conversion
static int g_refused = 0;       // transfers to a missing chip: ESP-IDF logs each of them
static uint32_t g_now = 0, g_end = UINT32_MAX;
static bool g_watched = false;                 // by the task watchdog
static uint32_t g_alive = 0, g_silence = 0;    // when it was told the last time, and the longest time in between
static TaskFunction_t g_task = nullptr;
static config::Config g_config;
static Variant g_variant = Variant::Unknown;

static adjust::Adjustment g_adjustment;

config::Config meter::config::get() { return g_config; }
adjust::Adjustment meter::adjust::get() { return g_adjustment; }
Variant meter::variant() { return g_variant; }

namespace lgal::i2c {
bool probe(uint8_t addr) { return addr == 0x48 && g_chip.present; }
esp_err_t add_device(uint8_t addr, i2c_master_dev_handle_t* dev) {
    if (addr != 0x48) return ESP_FAIL;
    *dev = &g_chip;
    return ESP_OK;
}
}  // namespace lgal::i2c

static bool answers() {
    if (!g_chip.present) ++g_refused;
    return g_chip.present;
}

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t dev, const uint8_t* data, size_t len, int) {
    if (dev != &g_chip || !answers()) return ESP_FAIL;
    CHECK(len == 3 && data[0] == 1);
    g_chip.pointer = data[0];
    g_chip.write_config(static_cast<uint16_t>(data[1] << 8 | data[2]), g_now);  // high byte first
    return ESP_OK;
}

esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t dev, const uint8_t* wdata, size_t wlen, uint8_t* rdata,
                                      size_t rlen, int) {
    if (dev != &g_chip || !answers()) return ESP_FAIL;
    CHECK(wlen == 1 && rlen == 2);
    g_chip.pointer = wdata[0];
    const uint16_t v = g_chip.read(g_now);
    rdata[0] = static_cast<uint8_t>(v >> 8);
    rdata[1] = static_cast<uint8_t>(v);
    return ESP_OK;
}

BaseType_t xTaskCreate(TaskFunction_t fn, const char*, uint32_t, void*, int, void*) {
    g_task = fn;
    return pdPASS;
}

esp_err_t esp_task_wdt_add(TaskHandle_t) {
    g_watched = true;
    return ESP_OK;
}
esp_err_t esp_task_wdt_reset() {
    g_silence = std::max(g_silence, g_now - g_alive);
    g_alive = g_now;
    return ESP_OK;
}

void vTaskDelay(TickType_t ticks) {
    g_now += ticks;
    if (g_restart) {
        g_chip.config = i2c_master_dev_t::kReset;
        g_chip.done_at = 0;
        g_restart = false;
    }
    if (g_now >= g_end) throw TimeIsUp{};
}

// ---------------------------------------------------------------------------
static bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

static void test_driver() {
    std::printf("ADS1115: driver\n");
    int16_t v = 0;
    CHECK(ads1115::read(Input::A0_A1, &v) == ESP_ERR_INVALID_STATE);  // before init()
    CHECK(ads1115::init(0x48) == ESP_OK);

    g_chip.input = {0x1234, -2};
    CHECK(ads1115::read(Input::A0_A1, &v) == ESP_OK && v == 0x1234);
    CHECK(ads1115::read(Input::A2_A3, &v) == ESP_OK && v == -2);
    g_chip.input = {INT16_MAX, INT16_MIN};
    CHECK(ads1115::read(Input::A0_A1, &v) == ESP_OK && v == INT16_MAX);
    CHECK(ads1115::read(Input::A2_A3, &v) == ESP_OK && v == INT16_MIN);

    // the rate may be 10 % off, a little more is waited for
    for (uint32_t ms : {113u, 125u, 139u, 155u}) {
        g_chip.conversion_ms = ms;
        g_chip.input = {static_cast<int16_t>(1000 + ms), 0};
        const uint32_t start = g_now;
        CHECK(ads1115::read(Input::A0_A1, &v) == ESP_OK && v == static_cast<int16_t>(1000 + ms));
        CHECK(g_now - start >= ms && g_now - start <= 165);
    }
    g_chip.conversion_ms = 10000;  // it hangs
    v = 7;
    CHECK(ads1115::read(Input::A0_A1, &v) == ESP_ERR_TIMEOUT && v == 7);
    g_now += 10000;
    g_chip.conversion_ms = 125;

    g_restart = true;  // ready, but without a result
    CHECK(ads1115::read(Input::A2_A3, &v) == ESP_ERR_INVALID_RESPONSE && v == 7);
    CHECK(ads1115::read(Input::A2_A3, &v) == ESP_OK);

    v = 7;
    g_chip.present = false;
    CHECK(ads1115::read(Input::A0_A1, &v) == ESP_FAIL && v == 7);
    g_chip.present = true;
}

// Lets the task run on for this time
static void run(uint32_t ms) {
    g_end = g_now + ms;
    g_alive = g_now;
    try {
        g_task(nullptr);
    } catch (const TimeIsUp&) {
    }
    g_end = UINT32_MAX;
    g_now += 1000;  // a conversion that was cut off is over
}

static bool ok_near(double celsius) {
    const temperature::Status s = temperature::status();
    return s.state == State::Ok && near(s.celsius, celsius, 0.02);
}

static void test_task() {
    std::printf("Temperature: task\n");
    CHECK(temperature::status().state == State::Off);
    temperature::start();
    CHECK(g_task && temperature::status().state == State::Starting);

    // run() starts the task from the beginning each time: a new start with the old published state
    g_chip.input = rtd::read(1097.347);
    run(500);
    CHECK(temperature::status().state == State::Starting);
    run(1500);
    CHECK(ok_near(25));
    g_chip.input = rtd::read(1000);
    run(1500);
    CHECK(ok_near(0));
    g_adjustment = {0, 1, {{25, 25.4f}}};
    run(1500);
    CHECK(ok_near(0.4) && near(temperature::status().measured, 0, 0.02));
    g_adjustment = {};

    g_chip.input = rtd::read(rtd::kOpen);
    run(1500);
    CHECK(temperature::status().state == State::NoSensor && temperature::status().ohm == pt1000::kUnknown);
    g_chip.input = rtd::read(rtd::parallel(1097, 1097));
    run(1500);
    CHECK(temperature::status().state == State::Implausible && near(temperature::status().ohm, 548.5, 0.5));

    g_chip.present = false;
    const int before = g_refused;
    run(4500);
    CHECK(temperature::status().state == State::NoConverter && g_refused == before);
    g_chip.present = true;
    g_chip.input = rtd::read(1193.971);
    run(1500);
    CHECK(ok_near(50));

    g_config.source = config::Source::Fixed;  // no sensor wanted: a missing one is no fault
    g_chip.input = rtd::read(rtd::kOpen);
    run(3000);
    CHECK(temperature::status().state == State::Off && temperature::status().ohm == pt1000::kUnknown);
    g_variant = Variant::Temp;  // there the sensor is all it has
    run(1500);
    CHECK(temperature::status().state == State::NoSensor);
    CHECK(g_watched && g_silence < 3000);  // the watchdog waits for 10 s
}

int main() {
    test_driver();
    test_task();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
