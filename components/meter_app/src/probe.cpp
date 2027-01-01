// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/probe.h"

#include "esp_log.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "meter/cal.h"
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

// Looks for the EZO; one that is not for this device is not used
bool look_for(Filter* filter, Status* now) {
    if (ezo::connect(&now->ezo) != ESP_OK) {
        if (!fits(variant(), now->ezo.kind)) now->ezo = {};
        filter->lost();
        return false;
    }
    now->points = 0;
    const bool usable = fits(variant(), now->ezo.kind);
    if (usable && ezo::calibration(&now->points) != ESP_OK) {
        filter->failed();
        return false;
    }
    const ezo::Kind kind = usable ? now->ezo.kind : ezo::Kind::None;
    now->has_slope = kind == ezo::Kind::Ph && now->points && ezo::slope(&now->slope) == ESP_OK;
    if (kind != ezo::Kind::Ec || ezo::cell_constant(&now->k) != ESP_OK) now->k = 0;
    const bool known = filter->state() == State::WrongEzo;  // it is asked again and again
    if (usable) filter->found(kind, now->points);
    else filter->wrong();
    if (!known)
        ESP_LOGI(TAG, "EZO for %s, firmware %s, %d calibrated points", ezo::kind_name(now->ezo.kind),
                 now->ezo.firmware, now->points);
    return usable;
}

void task(void*) {
    Filter filter;
    Compensation compensation;
    Status now;
    bool connected = false, calibrating = false;
    esp_task_wdt_add(nullptr);  // if it hangs, a restart is better than a value that stays as it is
    for (;;) {
        esp_task_wdt_reset();
        const TickType_t begin = xTaskGetTickCount();
        const bool before = calibrating;
        calibrating = cal::running();
        if (before && !calibrating) connected = false;  // it has other points now
        if (!connected) connected = look_for(&filter, &now);
        const temperature::Status t = temperature::status();
        compensation.update(config::get(), t.state == temperature::State::Ok, t.celsius, begin * portTICK_PERIOD_MS);
        now.compensation = compensation.celsius();
        now.source = compensation.source();
        if (connected && !calibrating) {
            ezo::Reading r;
            if (ezo::read(now.compensation, &r) == ESP_OK) filter.add(r);
            else filter.failed();
            connected = filter.state() != State::NoEzo;
        }
        now.state = calibrating && connected ? State::Calibrating : filter.state();
        now.value = {filter.value(), filter.salinity()};
        publish(now);
        if (calibrating) connected = cal::step(connected ? now.ezo.kind : ezo::Kind::None, now.compensation);
        const TickType_t used = xTaskGetTickCount() - begin;
        vTaskDelay(connected && used < kPeriod ? kPeriod - used : kPeriod);
    }
}
}  // namespace

bool start() {
    if (variant() == Variant::Temp) return true;
    cal::init();
    const esp_err_t err = ezo::init(pins::kEzoUart, pins::kEzoTx, pins::kEzoRx);
    if (err != ESP_OK) ESP_LOGE(TAG, "UART: %s", esp_err_to_name(err));
    portENTER_CRITICAL(&s_mux);
    s_status.state = err == ESP_OK ? State::Starting : State::NoEzo;
    portEXIT_CRITICAL(&s_mux);
    if (err != ESP_OK) return false;
    const bool ok = xTaskCreate(task, "probe", 5120, nullptr, 3, nullptr) == pdPASS;
    if (!ok) ESP_LOGE(TAG, "task not started");
    return ok;
}

Status status() {
    portENTER_CRITICAL(&s_mux);
    const Status s = s_status;
    portEXIT_CRITICAL(&s_mux);
    return s;
}

}  // namespace meter::probe
