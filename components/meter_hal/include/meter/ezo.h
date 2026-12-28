// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// EZO pH or EZO EC of Atlas Scientific on a UART (docs/technical.md 6.2, 7.1). All calls from one
// task only, they wait for the circuit. Errors:
//   ESP_ERR_TIMEOUT           it does not answer
//   ESP_ERR_NOT_SUPPORTED     it does not know the command
//   ESP_ERR_INVALID_STATE     it has restarted meanwhile
//   ESP_ERR_INVALID_RESPONSE  the answer makes no sense

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_err.h"
#include "meter/ezo_core.h"

namespace meter::ezo {

esp_err_t init(uart_port_t port, gpio_num_t tx, gpio_num_t rx);
// Looks for a circuit and sets it up: 9600 baud, readings only on request, for EC conductivity and
// salinity. Takes 3 s when there is none.
esp_err_t connect(Info* info);
// Number of calibrated points, 0 = not calibrated
esp_err_t calibration(int* points);
// Tells it the temperature of the water, then takes a reading; about 1 s
esp_err_t read(float celsius, Reading* out);

}  // namespace meter::ezo
