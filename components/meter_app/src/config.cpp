// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/config.h"

#include "freertos/FreeRTOS.h"
#include "lgal/nvs_blob.h"

namespace meter::config {

namespace {
constexpr const char* kNs = "meter";
constexpr const char* kKey = "config";
constexpr uint16_t kVersion = 1;

portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
Config s_config;

void use(const Config& c) {
    portENTER_CRITICAL(&s_mux);
    s_config = c;
    portEXIT_CRITICAL(&s_mux);
}
}  // namespace

void init() {
    Config c;
    if (!lgal::nvs_blob::load(kNs, kKey, kVersion, &c) || !valid(c)) c = {};
    use(c);
}

Config get() {
    portENTER_CRITICAL(&s_mux);
    const Config c = s_config;
    portEXIT_CRITICAL(&s_mux);
    return c;
}

esp_err_t set(const Config& c) {
    if (!valid(c)) return ESP_ERR_INVALID_ARG;
    const esp_err_t err = lgal::nvs_blob::save(kNs, kKey, kVersion, c);
    if (err == ESP_OK) use(c);
    return err;
}

}  // namespace meter::config
