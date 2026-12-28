// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// A/D converter ADS1115 on the I²C bus of the board (lgal/i2c_bus.h): single conversions between two
// inputs, range ±0.512 V, 8 samples/s (the slowest rate, it filters most).

#include <cstdint>

#include "esp_err.h"

namespace meter::ads1115 {

enum class Input : uint8_t { A0_A1, A2_A3 };

// Adds the chip to the bus. It does not have to answer yet.
esp_err_t init(uint8_t addr);
// Converts and waits for the result, about 0.14 s. 32768 steps = 0.512 V, INT16_MAX = beyond.
// From one task only.
esp_err_t read(Input input, int16_t* value);

}  // namespace meter::ads1115
