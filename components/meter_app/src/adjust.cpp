// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/adjust.h"

#include "freertos/FreeRTOS.h"
#include "lgal/nvs_blob.h"

namespace meter::adjust {

namespace {
constexpr const char* kNs = "meter";
constexpr const char* kKey = "temp_adjust";
constexpr uint16_t kVersion = 2;

portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
Adjustment s_adjustment;

void use(const Adjustment& a) {
    portENTER_CRITICAL(&s_mux);
    s_adjustment = a;
    portEXIT_CRITICAL(&s_mux);
}
}  // namespace

void init() {
    Adjustment a;
    if (!lgal::nvs_blob::load(kNs, kKey, kVersion, &a) || !valid(a)) a = {};
    use(a);
}

Adjustment get() {
    portENTER_CRITICAL(&s_mux);
    const Adjustment a = s_adjustment;
    portEXIT_CRITICAL(&s_mux);
    return a;
}

esp_err_t set(const Adjustment& a) {
    if (!valid(a)) return ESP_ERR_INVALID_ARG;
    const esp_err_t err = lgal::nvs_blob::save(kNs, kKey, kVersion, a);
    if (err == ESP_OK) use(a);
    return err;
}

}  // namespace meter::adjust
