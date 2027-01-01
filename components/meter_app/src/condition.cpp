// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/condition.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "lgal/nvs_blob.h"

namespace meter::condition {

namespace {
constexpr const char* TAG = "condition";
constexpr const char* kNs = "meter";
constexpr const char* kKey = "cal_records";
constexpr uint16_t kVersion = 2;

portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
Records s_records;  // only the task of probe.cpp changes it

template <typename F>
void change(F f) {
    portENTER_CRITICAL(&s_mux);
    f(s_records);
    portEXIT_CRITICAL(&s_mux);
    const esp_err_t err = lgal::nvs_blob::save(kNs, kKey, kVersion, s_records);
    if (err != ESP_OK) ESP_LOGE(TAG, "flash: %s", esp_err_to_name(err));
}
}  // namespace

void init() {
    if (!lgal::nvs_blob::load(kNs, kKey, kVersion, &s_records) || !valid(s_records)) s_records = {};
}

Records records() {
    portENTER_CRITICAL(&s_mux);
    const Records r = s_records;
    portEXIT_CRITICAL(&s_mux);
    return r;
}

int64_t calibrated_at(Kind kind, int points) {
    portENTER_CRITICAL(&s_mux);
    const int64_t utc = s_records.calibrated_at(kind, points);
    portEXIT_CRITICAL(&s_mux);
    return utc;
}

uint8_t bottle(Kind kind) {
    portENTER_CRITICAL(&s_mux);
    const uint8_t celsius = s_records.bottle(kind);
    portEXIT_CRITICAL(&s_mux);
    return celsius;
}

void add(const Record& r) {
    change([&](Records& all) { all.add(r); });
}

void drop_newest() {
    change([](Records& all) { all.drop_newest(); });
}

}  // namespace meter::condition
