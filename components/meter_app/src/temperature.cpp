// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/temperature.h"

#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lgal/i2c_bus.h"
#include "meter/adjust.h"
#include "meter/ads1115.h"
#include "meter/config.h"
#include "meter/pins.h"

namespace meter::temperature {

namespace {
constexpr const char* TAG = "temperature";
constexpr TickType_t kRetry = pdMS_TO_TICKS(1000);

portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
Status s_status;

void publish(State state, float ohm) {
    Status now;
    now.state = state;
    now.ohm = ohm;
    if (now.state == State::Ok) {
        now.measured = pt1000::celsius(now.ohm);
        now.celsius = adjust::get().apply(now.measured);
    }
    portENTER_CRITICAL(&s_mux);
    const State before = s_status.state;
    s_status = now;
    portEXIT_CRITICAL(&s_mux);
    if (now.state == before) return;
    if (now.state == State::Ok) ESP_LOGI(TAG, "PT-1000: %.2f °C (%.1f ohm)", now.celsius, now.ohm);
    else if (!is_fault(now.state)) ESP_LOGI(TAG, "PT-1000: %s", state_name(now.state));
    else if (now.ohm >= 0) ESP_LOGW(TAG, "PT-1000: %s (%.0f ohm)", state_name(now.state), now.ohm);
    else ESP_LOGW(TAG, "PT-1000: %s", state_name(now.state));
}

void task(void*) {
    Filter filter;
    bool answers = false;
    esp_task_wdt_add(nullptr);  // as in probe.cpp
    for (;;) {
        esp_task_wdt_reset();
        if (!config::uses_sensor(config::get(), variant())) {
            filter = {};
            publish(State::Off, pt1000::kUnknown);
            vTaskDelay(kRetry);
            continue;
        }
        // Ask first while it does not answer: the I²C driver logs every failed transfer
        if (!answers) answers = lgal::i2c::probe(pins::kAdcAddr);
        int16_t sensor = 0, reference = 0;
        if (answers)
            answers = ads1115::read(ads1115::Input::A0_A1, &sensor) == ESP_OK &&
                      ads1115::read(ads1115::Input::A2_A3, &reference) == ESP_OK;
        if (answers) filter.add(pt1000::evaluate(sensor, reference, pins::kPt1000));
        else filter.failed();
        publish(filter.state(), filter.ohm());
        if (!answers) vTaskDelay(kRetry);
    }
}
}  // namespace

bool start() {
    const esp_err_t err = ads1115::init(pins::kAdcAddr);
    if (err != ESP_OK) ESP_LOGE(TAG, "ADS1115: %s", esp_err_to_name(err));
    portENTER_CRITICAL(&s_mux);
    s_status.state = err == ESP_OK ? State::Starting : State::NoConverter;
    portEXIT_CRITICAL(&s_mux);
    if (err != ESP_OK) return false;
    const bool ok = xTaskCreate(task, "temperature", 4096, nullptr, 3, nullptr) == pdPASS;
    if (!ok) ESP_LOGE(TAG, "task not started");
    return ok;
}

Status status() {
    portENTER_CRITICAL(&s_mux);
    const Status s = s_status;
    portEXIT_CRITICAL(&s_mux);
    return s;
}

}  // namespace meter::temperature
