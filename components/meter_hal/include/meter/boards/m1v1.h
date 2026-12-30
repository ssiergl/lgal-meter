// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Board m1v1: LGAL Meter for pH, conductivity / salinity or temperature,
// circuit board v1.0 (12/2026). Source: CLAUDE.md / schematic
// hardware/m1v1/pcb/v1.0. Do not change: the circuit is fixed.
// Included through meter/pins.h only.

#include "driver/gpio.h"
#include "driver/spi_common.h"
#include "driver/uart.h"
#include "lgal/supply_core.h"
#include "meter/pt1000.h"

namespace meter::pins {

// LAN, I²C, RGB light, button and supply sense are those of every LGAL device: lgal/base_pins.h, the
// common start (lgal/start.h) uses them

// Supply 12-24 V, measured behind fuse and reverse-polarity protection. The
// 5 V regulator needs 8 V: below 7 V the board has no supply. A 12 V power
// supply never goes below 10 V in normal use.
inline constexpr lgal::supply::Limits kSupplyLimits = {.missing_mv = 7000, .low_mv = 10000};

// EZO pH or EZO EC: UART through optocouplers, lines not inverted
inline constexpr uart_port_t kEzoUart = UART_NUM_1;
inline constexpr gpio_num_t kEzoTx = GPIO_NUM_4;
inline constexpr gpio_num_t kEzoRx = GPIO_NUM_5;  // 4.7 kΩ pull-up on the board (R106)

// PT-1000 on an ADS1115 module at the I²C bus: A0-A1 across the sensor, A2-A3 across R203
inline constexpr uint8_t kAdcAddr = 0x48;
inline constexpr meter::pt1000::Divider kPt1000 = {
    .series_ohm = 6900,      // R202 6.8 kΩ, R201 100 Ω
    .reference_ohm = 1000,   // R203, 0.1 %
    .load_ohm = 712000,      // ADS1115 in this range 710 kΩ (typical), R204-R207 1 kΩ each
};

// Display ST7796S
inline constexpr spi_host_device_t kTftSpiHost = SPI3_HOST;
inline constexpr gpio_num_t kTftSclk = GPIO_NUM_16;
inline constexpr gpio_num_t kTftMosi = GPIO_NUM_15;
inline constexpr gpio_num_t kTftMiso = GPIO_NUM_39;
inline constexpr gpio_num_t kTftCs = GPIO_NUM_17;
inline constexpr gpio_num_t kTftDc = GPIO_NUM_18;
inline constexpr gpio_num_t kTftReset = GPIO_NUM_41;     // active low, 10 kΩ pull-up; resets the touch controller too
inline constexpr gpio_num_t kTftBacklight = GPIO_NUM_7;  // LOW = on (PNP), off during boot

// Touch controller FT6336U (0x38) on an I²C bus of its own; the pull-ups are
// on the display module
inline constexpr gpio_num_t kTouchSda = GPIO_NUM_2;
inline constexpr gpio_num_t kTouchScl = GPIO_NUM_42;
inline constexpr gpio_num_t kTouchInt = GPIO_NUM_1;

// Front buttons, active low, 10 kΩ pull-up and 100 nF on the board
inline constexpr gpio_num_t kFrontLeft = GPIO_NUM_21;
inline constexpr gpio_num_t kFrontRight = GPIO_NUM_38;

}  // namespace meter::pins
