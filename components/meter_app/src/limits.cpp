// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/limits.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "meter/config.h"
#include "meter/probe.h"
#include "meter/temperature.h"

namespace meter::limits {

namespace {
constexpr const char* TAG = "limits";
portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
Status s_status;

void log(const char* value, Side before, Side now) {
    if (now == before) return;
    if (now == Side::Within) ESP_LOGI(TAG, "%s: within its limits again", value);
    else ESP_LOGW(TAG, "%s: too %s", value, side_name(now));
}
}  // namespace

void update() {
    static Watches watches;
    const probe::Status p = probe::status();
    const temperature::Status t = temperature::status();
    const Status now = watches.update(config::get(), p.ezo.kind, p.state, p.value, t.state, t.celsius,
                                      static_cast<uint32_t>(esp_timer_get_time() / 1000));
    portENTER_CRITICAL(&s_mux);
    const Status before = s_status;
    s_status = now;
    portEXIT_CRITICAL(&s_mux);
    log(now.value, before.probe, now.probe);
    log("temperature", before.temperature, now.temperature);
}

Status status() {
    portENTER_CRITICAL(&s_mux);
    const Status s = s_status;
    portEXIT_CRITICAL(&s_mux);
    return s;
}

}  // namespace meter::limits
