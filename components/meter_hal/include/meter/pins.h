// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Pin assignment of the board the firmware is built for. The build selects
// the board (idf.py -DBOARD=<id>, boards/<id>.cmake, default m1v1); its
// header meter/boards/<id>.h defines in namespace meter::pins:
//   kSupplyLimits             thresholds of the supply voltage (lgal/supply.h)
//   kEzoUart, kEzoTx, kEzoRx  UART to the EZO
//   kAdcAddr, kPt1000         A/D converter and resistors of the temperature channel
//   kTft*                     display, SPI and backlight
//   kTouch*                   touch controller of the display
//   kFrontLeft, kFrontRight   front buttons
// The pins that the boards of all LGAL devices share are in lgal/base_pins.h:
// Ethernet, I²C, RGB light, button and supply sense.

#include <cstddef>

#include "driver/gpio.h"
#include "lgal/base_pins.h"

#ifndef LGAL_BOARD_HEADER
#error "No board selected: LGAL_BOARD_HEADER is set by the top-level CMakeLists.txt"
#endif
#include LGAL_BOARD_HEADER

namespace meter::pins {

// No GPIO twice, and none the module needs itself: USB (19, 20), flash and
// octal PSRAM (26-37)
constexpr bool pins_ok() {
    using namespace lgal::base;
    constexpr gpio_num_t all[] = {
        kEthMosi, kEthSclk, kEthMiso, kEthCs, kEthInt, kI2cSda, kI2cScl, kLedRed, kLedGreen, kLedBlue,
        kButton, kSupplySense, kEzoTx, kEzoRx, kTftSclk, kTftMosi, kTftMiso, kTftCs, kTftDc, kTftReset,
        kTftBacklight, kTouchSda, kTouchScl, kTouchInt, kFrontLeft, kFrontRight,
    };
    constexpr std::size_t n = sizeof(all) / sizeof(all[0]);
    for (std::size_t i = 0; i < n; ++i) {
        if (all[i] == GPIO_NUM_19 || all[i] == GPIO_NUM_20 || (all[i] >= GPIO_NUM_26 && all[i] <= GPIO_NUM_37)) return false;
        for (std::size_t k = 0; k < i; ++k)
            if (all[i] == all[k]) return false;
    }
    return true;
}
static_assert(pins_ok(), "a GPIO is used twice or belongs to the module");

}  // namespace meter::pins
