// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/ads1115.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lgal/i2c_bus.h"

namespace meter::ads1115 {

namespace {
constexpr uint8_t kRegConversion = 0, kRegConfig = 1;

// Config register: reading kReady = no conversion running, writing it starts one
constexpr uint16_t kReady = 1 << 15;
constexpr uint16_t kRange512mV = 0b100 << 9;
constexpr uint16_t kSingleShot = 1 << 8;
constexpr uint16_t kRate8 = 0b000 << 5;
constexpr uint16_t kNoComparator = 0b11;

constexpr uint16_t config(Input input) {
    const uint16_t mux = input == Input::A0_A1 ? 0b000 : 0b011;
    return static_cast<uint16_t>(kReady | mux << 12 | kRange512mV | kSingleShot | kRate8 | kNoComparator);
}
static_assert(config(Input::A0_A1) == 0x8903 && config(Input::A2_A3) == 0xB903);

// 125 ms, the rate of the chip may be 10 % off
constexpr TickType_t kConversion = pdMS_TO_TICKS(140) + 1;
constexpr int kExtraWaits = 4;  // of 5 ms

i2c_master_dev_handle_t s_dev = nullptr;

esp_err_t read_reg(uint8_t reg, uint16_t* value) {
    uint8_t b[2];
    const esp_err_t err = i2c_master_transmit_receive(s_dev, &reg, 1, b, sizeof(b), lgal::i2c::kTimeoutMs);
    if (err == ESP_OK) *value = static_cast<uint16_t>(b[0] << 8 | b[1]);
    return err;
}
}  // namespace

esp_err_t init(uint8_t addr) { return s_dev ? ESP_OK : lgal::i2c::add_device(addr, &s_dev); }

esp_err_t read(Input input, int16_t* value) {
    if (!s_dev) return ESP_ERR_INVALID_STATE;
    const uint16_t cfg = config(input);
    const uint8_t start[] = {kRegConfig, static_cast<uint8_t>(cfg >> 8), static_cast<uint8_t>(cfg)};
    esp_err_t err = i2c_master_transmit(s_dev, start, sizeof(start), lgal::i2c::kTimeoutMs);
    if (err != ESP_OK) return err;
    vTaskDelay(kConversion);
    for (int i = 0;; ++i) {
        uint16_t now = 0;
        if ((err = read_reg(kRegConfig, &now)) != ESP_OK) return err;
        // another configuration: the chip was restarted or the transfer disturbed
        if ((now | kReady) != cfg) return ESP_ERR_INVALID_RESPONSE;
        if (now & kReady) break;
        if (i == kExtraWaits) return ESP_ERR_TIMEOUT;
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    uint16_t raw = 0;
    if ((err = read_reg(kRegConversion, &raw)) == ESP_OK) *value = static_cast<int16_t>(raw);
    return err;
}

}  // namespace meter::ads1115
