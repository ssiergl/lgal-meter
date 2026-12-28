// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Host stub: the UART driver; the test simulates the circuit on the line (tests/host/ezo_sim.h)
#include <cstddef>
#include <cstdint>

#include "driver/gpio.h"
#include "esp_err.h"

typedef enum { UART_NUM_0, UART_NUM_1, UART_NUM_2, UART_NUM_MAX } uart_port_t;
enum { UART_DATA_8_BITS = 3, UART_PARITY_DISABLE = 0, UART_STOP_BITS_1 = 1, UART_HW_FLOWCTRL_DISABLE = 0 };
enum { UART_SCLK_DEFAULT = 0, UART_PIN_NO_CHANGE = -1 };
struct uart_config_t {
    int baud_rate, data_bits, parity, stop_bits, flow_ctrl, source_clk;
};
inline esp_err_t uart_driver_install(uart_port_t, int, int, int, void*, int) { return ESP_OK; }
inline esp_err_t uart_param_config(uart_port_t, const uart_config_t*) { return ESP_OK; }
inline esp_err_t uart_set_pin(uart_port_t, int, int, int, int) { return ESP_OK; }
esp_err_t uart_set_baudrate(uart_port_t port, uint32_t baud);
esp_err_t uart_flush_input(uart_port_t port);
int uart_write_bytes(uart_port_t port, const void* src, size_t size);
int uart_read_bytes(uart_port_t port, void* buf, uint32_t length, uint32_t ticks);
