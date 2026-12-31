<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# LGAL Meter – project

Meter for aquariums ("LG Aquatic Life") for pH, conductivity / salinity or temperature only: one
board, three devices. Board v1.0 (12/2026) is designed, not built. The firmware has its base (network,
web pages, updates, clock, supply, MQTT), measures pH or conductivity and the temperature, leads
through calibrating, watches limits, keeps a history and shows the readings on its display, in its web
UI and in Home Assistant. It has not run on a device yet.
This file describes the **hardware as designed**. The reasons behind it and the plan for the firmware
are in [docs/technical.md](docs/technical.md), the source of truth for decisions. If something is
unclear, ask – do not guess.

---

## 1. Hardware overview

| Assembly | Part | Connection |
|---|---|---|
| MCU | Waveshare ESP32-S3-DEV-KIT-N16R8 (16 MB flash, 8 MB octal PSRAM) | plugged into socket headers |
| Probe | Atlas Scientific EZO pH or EZO EC, at most one | UART through two H11L1M optocouplers, own isolated supply |
| Temperature | PT-1000 on an ADS1115 module | I²C 0x48, not isolated |
| Ethernet | USR-ES1 (W5500) | SPI |
| Clock | DS3231 module (with AT24C32 EEPROM) | I²C, by cable |
| Display | Waveshare 3.5inch Capacitive Touch LCD (ST7796S, 320 × 480) | SPI3, touch on an I²C bus of its own; one connector for both (J7) |
| Status | RGB light Mentor 2660.8302, common anode | 3× NPN low side |
| Front buttons | 2× 12 mm push button, type PBS-33B | GPIO, J9 (left) and J10 (right) |
| Button | Multimec 3F (reset/setup) | GPIO0 |
| Supply | 12–24 V external → R-78E5.0-1.0 (5 V) → ESP; R-78E3.3-0.5 (3.3 V) → logic | |

Ethernet, I²C, light, button and supply sense use the **same GPIOs as the LGAL Doser d5v1**
(board v1.1).

| Device | EZO | Fitted parts |
|---|---|---|
| LGAL Meter pH | EZO pH | all |
| LGAL Meter EC | EZO EC | all |
| LGAL Meter Temp | none | without the EZO channel, except R106 |

The firmware is the same for all three. Which one a device is gets stored over USB (`tools/provision.py --kind`).

---

## 2. ESP32-S3 pin assignment

In the firmware: `components/meter_hal/include/meter/boards/m1v1.h` (the pins of the base come from
`lgal/base_pins.h` of the core).

| GPIO | Function | Direction | Note |
|---|---|---|---|
| 11 | ETH MOSI | out | W5500 |
| 12 | ETH SCLK | out | |
| 13 | ETH MISO | in | |
| 10 | ETH CS | out | |
| 9 | ETH INT | in | |
| – | ETH RST | – | 10 kΩ pull-up only, **no GPIO** (W5500 reset by software) |
| 8 | I²C SDA | bi | 4.7 kΩ pull-up on the board |
| 14 | I²C SCL | out | 4.7 kΩ pull-up |
| 48 | LED red | out | HIGH = on (NPN), PWM possible |
| 47 | LED green | out | HIGH = on |
| 45 | LED blue | out | HIGH = on. **Strapping pin**, do not drive during boot |
| 0 | Button | in | active low, 100 nF debounce. **Strapping pin** (pressed at power-on = download mode) |
| 6 | Supply sense | in | ADC1_CH5, divider 100 kΩ / 10 kΩ, 100 nF; factor 11 |
| 4 | UART TX to the EZO | out | through optocoupler U101, not inverted |
| 5 | UART RX from the EZO | in | through optocoupler U104, not inverted; 4.7 kΩ pull-up (R106) |
| 16 | Display SCLK | out | SPI3 |
| 15 | Display MOSI | out | SPI3 |
| 39 | Display MISO | in | SPI3, to read back the display |
| 17 | Display CS | out | |
| 18 | Display DC | out | |
| 41 | Display RST | out | active low, 10 kΩ pull-up; also resets the touch controller |
| 7 | Display backlight | out | **LOW = on** (PNP), PWM possible; off during boot |
| 21 | Front button left | in | active low, 10 kΩ pull-up, 100 nF |
| 38 | Front button right | in | active low, 10 kΩ pull-up, 100 nF |
| 2 | Touch SDA | bi | FT6336U, I²C 0x38, no pull-up on the board. The firmware decides whether touch is used |
| 42 | Touch SCL | out | no pull-up on the board |
| 1 | Touch INT | in | |
| 40 | free | – | |
| 3, 46 | free | – | strapping pins, limited use only |
| 19, 20 | taken | – | USB |
| 35–37 | taken | – | octal PSRAM, do not use |

---

## 3. Measuring channels

- **EZO channel:** galvanically isolated by the DC/DC module PS101 and the optocouplers U101 and
  U104. Everything behind them has its own ground, `GND_ISO`. The EZO runs in **UART mode**, 9600 baud,
  at 3.3 V.
- **Temperature channel:** A0−A1 measures the PT-1000, A2−A3 the reference resistor R203 (1.00 kΩ),
  both in the ±0.512 V range. R_PT = R203 × U(A0−A1) / U(A2−A3). SMA socket and terminal are
  in parallel, only one may be used.

---

## 4. Repository

- Same layout and rules as [lgal-doser](https://github.com/ssiergl/lgal-doser); the hardware rules
  are in [hardware/CLAUDE.md](hardware/CLAUDE.md).
- Git submodules as in the Doser: `brand/` ([lgal-brand](https://github.com/ssiergl/lgal-brand)) and
  `components/lgal_core/` ([lgal-core](https://github.com/ssiergl/lgal-core)). What belongs into the
  core and what into the meter: section 10 of [docs/technical.md](docs/technical.md).
- Building and checks: section 12 there.

---

## 5. Working rules

Commits, translations, pushing, CI and content follow the rules of all LG Aquatic Life
repositories, which hold for every session: @CONTRIBUTING.md
