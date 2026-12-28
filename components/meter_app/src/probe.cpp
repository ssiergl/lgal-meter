// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/probe.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "meter/config.h"
#include "meter/pins.h"
#include "meter/temperature.h"

namespace meter::probe {

namespace {
constexpr const char* TAG = "probe";
constexpr TickType_t kPeriod = pdMS_TO_TICKS(2000);

portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
Status s_status;

void publish(const Status& now) {
    portENTER_CRITICAL(&s_mux);
    const State before = s_status.state;
    s_status = now;
    portEXIT_CRITICAL(&s_mux);
    if (now.state == before) return;
    if (is_fault(now.state)) ESP_LOGW(TAG, "%s", state_name(now.state));
    else ESP_LOGI(TAG, "%s", state_name(now.state));
}

// Looks for the EZO; one for something else is not used
bool look_for(Filter* filter, Status* now) {
    if (ezo::connect(&now->ezo) != ESP_OK) {
        filter->lost();
        return false;
    }
    now->points = 0;
    const bool usable = now->ezo.kind != ezo::Kind::Other;
    if (usable && ezo::calibration(&now->points) != ESP_OK) {
        filter->failed();
        return false;
    }
    const bool known = filter->state() == State::WrongEzo;  // it is asked again and again
    filter->found(now->ezo.kind, now->points);
    if (!known)
        ESP_LOGI(TAG, "EZO for %s, firmware %s, %d calibrated points", ezo::kind_name(now->ezo.kind),
                 now->ezo.firmware, now->points);
    return usable;
}

void task(void*) {
    Filter filter;
    Compensation compensation;
    Status now;
    bool connected = false;
    for (;;) {
        const TickType_t begin = xTaskGetTickCount();
        const config::Config cfg = config::get();
        if (!config::uses_probe(cfg)) {
            filter = {};
            connected = false;
            publish(now = {});
            vTaskDelay(kPeriod);
            continue;
        }
        if (!connected) connected = look_for(&filter, &now);
        const temperature::Status t = temperature::status();
        compensation.update(cfg, t.state == temperature::State::Ok, t.celsius, begin * portTICK_PERIOD_MS);
        now.compensation = compensation.celsius();
        now.source = compensation.source();
        if (connected) {
            ezo::Reading r;
            if (ezo::read(now.compensation, &r) == ESP_OK) filter.add(r);
            else filter.failed();
            connected = filter.state() != State::NoEzo;
        }
        now.state = filter.state();
        now.value = {filter.value(), filter.salinity()};
        publish(now);
        const TickType_t used = xTaskGetTickCount() - begin;
        vTaskDelay(connected && used < kPeriod ? kPeriod - used : kPeriod);
    }
}
}  // namespace

void start() {
    const esp_err_t err = ezo::init(pins::kEzoUart, pins::kEzoTx, pins::kEzoRx);
    if (err != ESP_OK) ESP_LOGE(TAG, "UART: %s", esp_err_to_name(err));
    portENTER_CRITICAL(&s_mux);
    s_status.state = err == ESP_OK ? State::Starting : State::NoEzo;
    portEXIT_CRITICAL(&s_mux);
    if (err == ESP_OK && xTaskCreate(task, "probe", 4096, nullptr, 3, nullptr) != pdPASS)
        ESP_LOGE(TAG, "task not started");
}

Status status() {
    portENTER_CRITICAL(&s_mux);
    const Status s = s_status;
    portEXIT_CRITICAL(&s_mux);
    return s;
}

}  // namespace meter::probe
