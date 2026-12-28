// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Host stub: the transfers of the I²C master; the test simulates the chip on the bus
#include <cstddef>
#include <cstdint>

#include "esp_err.h"

typedef enum { I2C_NUM_0, I2C_NUM_1 } i2c_port_num_t;
typedef struct i2c_master_dev_t* i2c_master_dev_handle_t;

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t dev, const uint8_t* data, size_t len, int timeout_ms);
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t dev, const uint8_t* wdata, size_t wlen, uint8_t* rdata,
                                      size_t rlen, int timeout_ms);
