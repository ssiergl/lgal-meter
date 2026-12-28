// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#include "meter/ezo.h"

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace meter::ezo {

namespace {
constexpr const char* TAG = "ezo";
// 9600 as delivered; 38400 before firmware 1.5 (2014). The optocouplers are made for 9600.
constexpr uint32_t kBaud = 9600, kOldBaud = 38400;
constexpr int kTries = 3;  // the first command wakes it up or ends what noise has left in its input

constexpr TickType_t kAnswer = pdMS_TO_TICKS(500);
constexpr TickType_t kReading = pdMS_TO_TICKS(1500);  // up to 1 s
constexpr TickType_t kRestart = pdMS_TO_TICKS(3000);  // about 1 s

uart_port_t s_port = UART_NUM_MAX;
Kind s_kind = Kind::None;
LineReader s_lines;
char s_answer[kMaxLine + 1];  // values of the last answer

const char* next_line(TickType_t until) {
    for (;;) {
        const auto left = static_cast<int32_t>(until - xTaskGetTickCount());
        uint8_t c = 0;
        if (left <= 0 || uart_read_bytes(s_port, &c, 1, static_cast<uint32_t>(left)) != 1) return nullptr;
        if (const char* line = s_lines.feed(c)) return line;
    }
}

void send(const char* command) {
    uart_flush_input(s_port);
    s_lines.clear();
    uart_write_bytes(s_port, command, std::strlen(command));
    uart_write_bytes(s_port, "\r", 1);
}

// Sends a command and waits until it is done. With `query` its answer goes to s_answer: the values
// of "?query,…", or a reading when query is empty. New circuits send the answer before *OK, old
// ones after it. Whatever else arrives is skipped, such as readings nobody asked for.
esp_err_t run(const char* command, const char* query = nullptr, TickType_t wait = kAnswer, bool* ok_seen = nullptr) {
    send(command);
    const TickType_t until = xTaskGetTickCount() + wait;
    bool ok = false, answered = !query;
    while (!ok || !answered) {
        const char* line = next_line(until);
        if (!line) break;
        const char* v = nullptr;
        switch (classify(line)) {
            case Line::Ok: ok = true; break;
            case Line::Error: return ESP_ERR_NOT_SUPPORTED;
            case Line::Started: return ESP_ERR_INVALID_STATE;
            case Line::Code: ESP_LOGW(TAG, "%s", line); break;
            case Line::Answer: v = query && *query ? values(line, query) : nullptr; break;
            case Line::Data: v = query && !*query ? line : nullptr; break;
        }
        if (v) {
            std::strcpy(s_answer, v);
            answered = true;
        }
    }
    if (ok_seen) *ok_seen = ok;
    // an answer alone is enough: *OK can be switched off
    return answered && (ok || query) ? ESP_OK : ESP_ERR_TIMEOUT;
}

// For an answer that stays in use, such as the type of the circuit: nobody would notice a wrong
// character in it, therefore two answers have to be the same
esp_err_t ask(const char* command, const char* query, bool* ok_seen = nullptr) {
    char before[sizeof(s_answer)] = "";
    for (int i = 0, failed = 0; i < 3 * kTries; ++i) {
        const esp_err_t err = run(command, query, kAnswer, ok_seen);
        if (err != ESP_OK) {
            if (++failed == kTries) return err;
            continue;
        }
        if (!std::strcmp(s_answer, before)) return ESP_OK;
        std::strcpy(before, s_answer);
    }
    return ESP_ERR_INVALID_RESPONSE;
}

esp_err_t identify(Info* info, bool* ok_seen) {
    const esp_err_t err = ask("i", "i", ok_seen);
    if (err != ESP_OK) return err;
    return parse_info(s_answer, info) ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

// It answers at the old rate, restarts and sends *RE at the new one
esp_err_t change_baud() {
    esp_err_t err = run("Baud,9600");
    if (err == ESP_ERR_NOT_SUPPORTED) err = run("Serial,9600");  // name of the command in old firmware
    ESP_RETURN_ON_ERROR(err, TAG, "baud rate");
    uart_set_baudrate(s_port, kBaud);
    s_lines.clear();
    const TickType_t until = xTaskGetTickCount() + kRestart;
    while (const char* line = next_line(until))
        if (!std::strcmp(line, "*RE")) return ESP_OK;
    return ESP_ERR_TIMEOUT;
}

// The circuit keeps these settings: only write what differs
esp_err_t set_up(bool ok_seen) {
    if (!ok_seen && run("*OK,1") == ESP_ERR_NOT_SUPPORTED) run("Response,1");
    float every = 0;
    ESP_RETURN_ON_ERROR(ask("C,?", "C"), TAG, "continuous mode");
    if (!numbers(s_answer, &every, 1) || every != 0) ESP_RETURN_ON_ERROR(run("C,0"), TAG, "continuous mode");
    if (s_kind != Kind::Ec) return ESP_OK;
    ESP_RETURN_ON_ERROR(ask("O,?", "O"), TAG, "outputs");
    char outputs[sizeof(s_answer)];
    std::strcpy(outputs, s_answer);
    constexpr struct {
        const char* name;
        bool on;
    } kOutputs[] = {{"EC", true}, {"TDS", false}, {"S", true}, {"SG", false}};
    for (const auto& o : kOutputs) {
        if (listed(outputs, o.name) == o.on) continue;
        char command[12];
        std::snprintf(command, sizeof(command), "O,%s,%d", o.name, o.on);
        ESP_RETURN_ON_ERROR(run(command), TAG, "output %s", o.name);
    }
    return ESP_OK;
}
}  // namespace

esp_err_t init(uart_port_t port, gpio_num_t tx, gpio_num_t rx) {
    uart_config_t cfg{};
    cfg.baud_rate = static_cast<int>(kBaud);
    cfg.data_bits = UART_DATA_8_BITS;
    cfg.parity = UART_PARITY_DISABLE;
    cfg.stop_bits = UART_STOP_BITS_1;
    cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    cfg.source_clk = UART_SCLK_DEFAULT;
    ESP_RETURN_ON_ERROR(uart_driver_install(port, 256, 0, 0, nullptr, 0), TAG, "uart install");
    ESP_RETURN_ON_ERROR(uart_param_config(port, &cfg), TAG, "uart config");
    ESP_RETURN_ON_ERROR(uart_set_pin(port, tx, rx, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE), TAG, "uart pins");
    s_port = port;
    return ESP_OK;
}

esp_err_t connect(Info* info) {
    if (s_port == UART_NUM_MAX) return ESP_ERR_INVALID_STATE;
    esp_err_t err = ESP_ERR_TIMEOUT;
    for (uint32_t baud : {kBaud, kOldBaud}) {
        bool ok_seen = false;
        uart_set_baudrate(s_port, baud);
        if ((err = identify(info, &ok_seen)) != ESP_OK) continue;
        s_kind = info->kind;
        if (baud != kBaud) {
            ESP_LOGI(TAG, "%" PRIu32 " baud, changing to %" PRIu32, baud, kBaud);
            if ((err = change_baud()) != ESP_OK || (err = identify(info, &ok_seen)) != ESP_OK) break;
        }
        return s_kind == Kind::Other ? ESP_OK : set_up(ok_seen);
    }
    uart_set_baudrate(s_port, kBaud);
    return err;
}

esp_err_t calibration(int* points) {
    const esp_err_t err = ask("Cal,?", "Cal");
    if (err != ESP_OK) return err;
    float n = 0;
    if (!numbers(s_answer, &n, 1) || n < 0 || n > 3) return ESP_ERR_INVALID_RESPONSE;
    *points = static_cast<int>(n);
    return ESP_OK;
}

esp_err_t read(float celsius, Reading* out) {
    char command[16];
    std::snprintf(command, sizeof(command), "T,%.2f", static_cast<double>(celsius));
    esp_err_t err = run(command);
    if (err == ESP_OK) err = run("R", "", kReading);
    if (err != ESP_OK) return err;
    float v[2] = {};
    if (!numbers(s_answer, v, s_kind == Kind::Ec ? 2 : 1)) return ESP_ERR_INVALID_RESPONSE;
    *out = {v[0], v[1]};
    return ESP_OK;
}

}  // namespace meter::ezo
