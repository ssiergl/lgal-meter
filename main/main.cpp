// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

// LGAL Meter – entry point
//
// The steps that every LGAL device takes from power-on to its loop are those of the core (lgal/start.h).
// In between the meter starts what makes it a meter: temperature and probe (components/meter_app).

#include <string>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lgal/display/display.h"
#include "lgal/led.h"
#include "lgal/ota.h"
#include "lgal/start.h"
#include "meter/adjust.h"
#include "meter/cal.h"
#include "meter/config.h"
#include "meter/display/show.h"
#include "meter/ha.h"
#include "meter/history.h"
#include "meter/limits.h"
#include "meter/meter_api.h"
#include "meter/pins.h"
#include "meter/probe.h"
#include "meter/readings.h"
#include "meter/temperature.h"
#include "webui/webui.h"

namespace {
// Updates, and the way back to the previous firmware, end in a restart: they wait for a calibration
bool may_update(std::string& reason) {
    if (!meter::cal::busy()) return true;
    reason = "calibration_running";
    return false;
}

// The light, the same in Home Assistant, and the history
void report() {
    meter::limits::update();
    const meter::Readings r = meter::readings();
    lgal::led::set(lgal::led::State::Service, r.probe.state == meter::probe::State::Calibrating);
    const meter::alarms::Output now = meter::alarms_of(r);
    lgal::start::status_light(now.critical, now.warning, now.conditions);
    meter::history::watch(r, now);
}
}  // namespace

extern "C" void app_main(void) {
    lgal::start::basics();
    meter::config::init();
    meter::adjust::init();
    meter::history::init();

    lgal::start::Supply supply;
    supply.limits = meter::pins::kSupplyLimits;
    const bool powered = lgal::start::check_supply(supply);
    lgal::start::clock_module();
    bool measures = true;
    if (powered) {  // else the A/D converter, the EZO and the display are off as well
        const bool temperature = meter::temperature::start(), probe = meter::probe::start();
        measures = temperature && probe;
        meter::display::start();
    }

    // Without a network (it does not start, emergency mode) the meter goes on measuring
    lgal::start::network();
    lgal::start::time_sync();
    lgal::start::mqtt(meter::ha::device());
    if (const httpd_handle_t server = lgal::start::web_server()) {
        webui::add_texts();
        meter::api::register_handlers(server);
        lgal::display::register_handlers(server);
    }

    lgal::ota::set_guard(may_update);
    lgal::start::confirm_update([measures] { return measures; });
    lgal::start::watch_button();
    lgal::start::ready();
    for (;;) {
        lgal::start::poll(meter::cal::busy());
        report();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
