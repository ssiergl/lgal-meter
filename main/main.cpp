// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// LGAL Meter – entry point
//
// Starts the base that all LGAL devices share (components/lgal_core) on the
// pins of the board: status light, settings, supply, clock module, network,
// web server, updates and button. Then the meter itself (components/meter_app).

#include <cstdio>
#include <ctime>

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lgal/auth.h"
#include "lgal/button.h"
#include "lgal/captive.h"
#include "lgal/device.h"
#include "lgal/entropy.h"
#include "lgal/http.h"
#include "lgal/i2c_bus.h"
#include "lgal/led.h"
#include "lgal/logbuf.h"
#include "lgal/net.h"
#include "lgal/netapi.h"
#include "lgal/ota.h"
#include "lgal/rtc.h"
#include "lgal/rtc_trim.h"
#include "lgal/settings.h"
#include "lgal/setup.h"
#include "lgal/supply.h"
#include "lgal/sysapi.h"
#include "lgal/timesync.h"
#include "lgal/webfiles.h"
#include "meter/config.h"
#include "meter/meter_api.h"
#include "meter/pins.h"
#include "meter/probe.h"
#include "meter/temperature.h"
#include "sdkconfig.h"

namespace {
constexpr const char* TAG = "main";

void print_banner() {
    // Deliberately printf instead of ESP_LOG: ends up only on the serial console
    // (first USB flash), not in the RAM log available over the network.
    printf("\n========================================================\n");
    printf(" LG Aquatic Life · Meter · Firmware %s\n", esp_app_get_description()->version);
    printf(" Board       : %s v%s\n", LGAL_BOARD_ID, lgal::device::board_version().c_str());
    printf(" MAC         : %s\n", lgal::device::mac_str().c_str());
    printf(" Hostname    : %s.local\n", lgal::device::hostname().c_str());
    printf(" Setup Wi-Fi : %s\n", lgal::device::setup_ssid().c_str());
    printf(" Password    : %s   (setup Wi-Fi and first web login)\n", lgal::device::setup_password().c_str());
    if (lgal::device::secret_created()) {
        printf("--------------------------------------------------------\n");
        printf(" No device secret was provisioned, this device created\n");
        printf(" its own. Note both now, they cannot be recomputed:\n");
        printf(" Engineering : %s\n", lgal::device::engineering_key().c_str());
    }
    printf("========================================================\n\n");
}

// Supply of the board: false = missing at boot. Its 3.3 V rail is then only
// back-fed through the I/O pins (USB power only), so the parts on it (W5500,
// clock module, A/D converter, display) stay off.
bool check_supply() {
    lgal::supply::Config cfg;
    cfg.gpio = meter::pins::kSupplySense;
    cfg.divider = meter::pins::kSupplyDivider;
    cfg.limits = meter::pins::kSupplyLimits;
    if (!lgal::supply::init(cfg)) return true;  // cannot be measured: assume it is there
    if (lgal::supply::boot_state() != lgal::supply::State::Missing) return true;
    ESP_LOGW(TAG, "No 12-24 V supply: LAN, clock module and measuring stay off");
    return false;
}

// Supply changes while running, only possible with USB power next to it. Back
// after it was missing: restart, so that the parts on the rail start cleanly.
void watch_supply() {
    using lgal::supply::State;
    if (lgal::supply::poll())
        ESP_LOGW(TAG, "Supply %s (%.1f V)", lgal::supply::state_name(lgal::supply::state()),
                 lgal::supply::millivolts() / 1000.0);
    if (lgal::supply::returned() && lgal::supply::state() != State::Missing && !lgal::ota::in_progress()) {
        ESP_LOGW(TAG, "Supply back - restarting");
        vTaskDelay(pdMS_TO_TICKS(200));  // let the log out
        esp_restart();
    }
}

// I²C bus with the clock module; a device without the module gets its time
// from the network alone
void init_i2c() {
    lgal::i2c::Config cfg;
    cfg.sda = meter::pins::kI2cSda;
    cfg.scl = meter::pins::kI2cScl;
    if (lgal::i2c::init(cfg) != ESP_OK || lgal::rtc::init() != ESP_OK) ESP_LOGW(TAG, "Clock module not available");
}

void update_status_led() {
    using lgal::led::State;
    const auto ns = lgal::net::status();
    const auto ts = lgal::timesync::status();
    const auto supply = lgal::supply::state();
    const bool missing = supply == lgal::supply::State::Missing;
    const bool offline = ns.active == lgal::net::Iface::None && !ns.ap_active;
    lgal::led::set(State::Critical, missing);
    lgal::led::set(State::SetupAp, ns.ap_active);
    // without the supply the clock module is off, not faulty; measuring then is as well
    const bool reading = meter::temperature::is_fault(meter::temperature::status().state) ||
                         meter::probe::is_fault(meter::probe::status().state);
    lgal::led::set(State::Warning, supply == lgal::supply::State::Low || !ts.valid || (!ts.rtc_ok && !missing) || offline || reading);
    lgal::led::set(State::IdleLan, ns.active == lgal::net::Iface::Lan);
    lgal::led::set(State::IdleWlan, ns.active == lgal::net::Iface::Wlan);

    // night mode dims only the idle indication
    int minute = -1;
    if (ts.valid) {
        const time_t t = static_cast<time_t>(ts.utc);
        tm lt{};
        localtime_r(&t, &lt);
        minute = lt.tm_hour * 60 + lt.tm_min;
    }
    lgal::led::set_idle_brightness(lgal::led::idle_brightness(lgal::settings::led_night(), minute));
}
}  // namespace

extern "C" void app_main(void) {
    lgal::entropy::init();  // true random numbers also with the radio off

    // 1. Status light (boot = fade in white). GPIO45 only now, after boot.
    lgal::led::Config led_cfg{};
    led_cfg.red = meter::pins::kLedRed;
    led_cfg.green = meter::pins::kLedGreen;
    led_cfg.blue = meter::pins::kLedBlue;
    lgal::led::init(led_cfg);

    // 2. Basic services
    lgal::logbuf::init();
    ESP_ERROR_CHECK(lgal::settings::init());
    lgal::device::init();
    lgal::auth::init();
    meter::config::init();
    print_banner();

    // 3. Supply, then what hangs on it
    const bool powered = check_supply();
    if (powered) {
        init_i2c();
        meter::temperature::start();
        meter::probe::start();
    }

    // 4. Network and time
    lgal::net::EthConfig eth{};
    eth.spi_host = meter::pins::kEthSpiHost;
    eth.mosi = meter::pins::kEthMosi;
    eth.miso = meter::pins::kEthMiso;
    eth.sclk = meter::pins::kEthSclk;
    eth.cs = meter::pins::kEthCs;
    eth.int_gpio = meter::pins::kEthInt;
    eth.clock_mhz = CONFIG_LGAL_ETH_SPI_CLOCK_MHZ;
    eth.enabled = powered;
    ESP_ERROR_CHECK(lgal::net::init(eth));
    lgal::captive::start();
    lgal::rtc_trim::init();
    lgal::timesync::init(lgal::rtc_trim::hooks(), CONFIG_LGAL_TIMEZONE, CONFIG_LGAL_NTP_SERVER);

    if (!lgal::settings::setup_completed()) {
        // Factory state: setup AP permanently open until the setup
        // wizard has been completed.
        lgal::net::start_setup_ap(false);
    } else if (!powered) {
        // without Ethernet: reachable also without configured Wi-Fi
        lgal::net::start_setup_ap(true);
    }

    // 5. Web server: sign-in, system, network, setup wizard, updates, design of the pages, meter
    ESP_ERROR_CHECK(lgal::http::start());
    const httpd_handle_t server = lgal::http::handle();
    lgal::auth::register_handlers(server);
    lgal::sysapi::register_handlers(server);
    lgal::netapi::register_handlers(server);
    lgal::captive::register_handlers(server);
    lgal::setup::register_handlers(server);
    lgal::ota::register_handlers(server);
    lgal::webfiles::register_handlers(server);
    meter::api::register_handlers(server);
    lgal::sysapi::add_link("setup", "Setup wizard", "/setup");
    // board revision and supply voltage in /api/v1/system/info
    lgal::sysapi::add_info([](lgal::Json& j) {
        j.kv("board_rev", lgal::device::board_version());
        if (!lgal::supply::present()) return;
        j.obj("supply").kv("state", lgal::supply::state_name(lgal::supply::state()));
        j.kv("volts", lgal::supply::millivolts() / 1000.0, 1).end();
    });

    // A new image only counts as valid once the device is reachable.
    lgal::ota::start_rollback_guard([] {
        const auto ns = lgal::net::status();
        return lgal::http::handle() != nullptr && (ns.active != lgal::net::Iface::None || ns.ap_active);
    });

    // 6. Button: 3 s = setup AP, 10 s = factory reset
    lgal::button::Config btn{};
    btn.gpio = meter::pins::kButton;
    btn.on_setup_ap = [] { lgal::net::start_setup_ap(true); };
    btn.on_factory_reset = [] { lgal::settings::factory_reset(); };
    lgal::button::init(btn);

    vTaskDelay(pdMS_TO_TICKS(1500));  // let the boot fade-in finish
    lgal::led::set(lgal::led::State::Boot, false);
    ESP_LOGI(TAG, "System ready (%s, board %s v%s)", LGAL_BOARD_MODEL, LGAL_BOARD_ID, lgal::device::board_version().c_str());

    while (true) {
        watch_supply();
        update_status_led();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
