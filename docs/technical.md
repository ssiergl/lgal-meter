<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# LGAL Meter – technical documentation

*English · [Deutsch](de/technik.md)*

Design of the "LG Aquatic Life" meter for pH, conductivity / salinity or temperature: decisions,
circuit and the plan for the firmware. Project overview: [README](../README.md); pin assignment and
circuit in short: [CLAUDE.md](../CLAUDE.md).

> **Status (12/2026):** circuit board v1.0 and enclosure are designed, not built. The firmware has its
> base (7.7), measures pH or conductivity (7.1) and the temperature (7.5), leads through calibrating (7.2), rates
> the pH probe (7.3), watches limits and keeps a history (7.4), and it has a display (7.6), a web UI (9) and Home
> Assistant (8). It builds and passes its tests, but has not run on a device. What is still missing says "planned".

The document takes the pH device as its example. It measures pH and temperature all the time and
reports the values to its web UI, Home Assistant and later to the **LGAL Doser**. It takes a normal lab
probe (BNC, through an adapter to SMA) or an industrial probe for permanent installation, e.g. the
Atlas Scientific Gen 3 Industrial pH Probe with PT-1000.

**Decided:**

- **Boards:** always bare boards, **soldered by hand**, from the first prototype to the finished
  device. **Everything that gets soldered is through-hole.** Modules (ESP32, W5500, EZO, A/D
  converter) come ready-made and are plugged in.
- **Galvanic isolation on the board itself**, no Electrically Isolated EZO Carrier Board from Atlas.
  Compared in December 2026 (rough prices, without shipping and customs, EZO pH the same in all):

  | Variant | Parts for the pH and temperature channel | Extra cost per device | SMD | Size |
  |---|---|---|---|---|
  | **A – own isolation, EZO channel only (chosen)** | about $13 (about $6 of it for the ADS1115 module) | – | none | 100 × 100 mm |
  | B – 2 carrier boards ISCCB-2 + EZO RTD | 2 × 32.99 + 35.99 ≈ $102 | ≈ +$89 | none | board or enclosure larger, 2 coax cables |
  | C – 1 carrier board (pH) + EZO RTD | 32.99 + 35.99 ≈ $69 | ≈ +$56 | none | somewhat larger, 1 coax cable |

- **At most one EZO:** EZO pH or EZO EC, none in the temperature device (6.9). Temperature has its own
  channel with an **ADS1115 module** (no EZO RTD, no second EZO channel).
- **EZO by UART**, not I²C. Each UART line runs in one direction only, so one optocoupler in a DIP
  package per line is enough (6.2).
- **Only the EZO channel is galvanically isolated.** The temperature channel sits directly on the base.
  Atlas states "Electrical Isolation not needed" for the EZO RTD and combines an isolated pH channel
  with a non-isolated RTD for its own industrial probe (5.2).
- **Can be built by beginners:** through-hole parts only, the A/D converter is a ready-made module in a
  socket strip, no partial assembly (6.8).
- **Three devices from one board:** pH, conductivity / salinity or temperature only. Only the EZO
  and the fitted parts differ (6.9). The nets of the EZO channel have neutral names.
- **Name: LGAL Meter**, by variant "LGAL Meter pH", "LGAL Meter EC" or "LGAL Meter Temp". The host name tells
  the variant too: `lgal-meter-ph-xxxx`. It is stored over USB and can be changed later (6.9). Board ID `m1v1`.
- **Supply 12–24 V** through the Recom regulators, as in the Doser (6.1).
- **Display on the device:** 3.5" IPS TFT (ST7796S, SPI) with value, temperature, state, 24-hour chart
  and calibration guide (6.5, 7.6).

---

## 1. Principles

1. **Measure pH galvanically isolated.** The EZO channel has its own isolated supply and two
   optocouplers for the data. Pumps, heaters and other probes in the water do not falsify the pH
   measurement. Temperature needs no isolation: the isolated pH channel floats with the water, and a
   non-isolated PT-1000 in the same shaft does not disturb it.
2. **Two kinds of probe, one socket.** A lab probe and an industrial probe connect to the same socket.
3. **With temperature.** Temperature compensation when measuring and above all when calibrating.
   Without a sensor there is a fixed value or one from outside.
4. **Honest values.** A reading always has a state: valid, unstable, probe missing, calibration
   expired. An old or implausible value is never reported as current.
5. **Same platform as Doser and Stirrer.** Same ESP32-S3 base, `lgal_core` (network, OTA, sign-in,
   MQTT, light, button, setup Wi-Fi), same languages and design of the web UI.
6. **Solderable by hand, through-hole as in the Doser.** ICs too (DIP, TO-92, SIP). SMD is only an
   option if there is neither a through-hole part nor another through-hole circuit for a task. Modules
   (ESP32, W5500, EZO, ADS1115) sit in socket strips, the optocouplers in IC sockets, the clock DS3231
   on a cable. Every cable inside the device has its own JST-XH connector on the board. The only
   exception is the RGB light: it comes with a plug for a 2 × 2 pin header.

## 2. Terms

| Term | Meaning |
|---|---|
| **EZO pH** | pH circuit from Atlas Scientific. Addressed by UART, stores its calibration itself. |
| **EZO channel** | area of the board with its own isolated supply and two optocouplers for the EZO pH (or EZO EC), galvanically isolated from the rest. |
| **Temperature channel** | ADS1115 module with series and reference resistor and PT-1000 sockets (SMA and terminal), directly on supply and I²C of the base. |
| **Carrier board** | Electrically Isolated EZO Carrier Board from Atlas. Does the same as the EZO channel; here only a test aid at the devkit. |
| **ADS1115** | 16-bit A/D converter from Texas Instruments with I²C, 2 differential channels and adjustable range, as a ready-made module. Measures the PT-1000. |
| **H11L1M** | optocoupler with Schmitt trigger output, DIP-6. Carries one UART line without a conducting connection. |
| **Probe** | pH electrode, in the industrial probe with built-in PT-1000. |
| **Temperature source** | where the value for the compensation comes from: sensor, fixed value or external (MQTT/HA). |
| **Slope** | response of the electrode in % of the ideal value, separately for acid and base, plus the zero offset in mV. Measure for the condition of the probe. |

## 3. System overview

```
                       ┌──────────────────────────────────────────────┐
 Home Assistant ◄─MQTT─┤ LGAL Meter                                   │
                       │ ESP32-S3, W5500, DS3231, TFT, light, buttons │
 LGAL Doser ◄──REST────┤                                              │
   (later)             │       UART               I²C                 │
                       │        │                  │                  │
                       │ ┄┄┄┄┄┄┄┼┄┄ isolation ┄    │                  │
                       │  ┌─────┴──────────┐ ┌─────┴──────────┐       │
                       │  │ EZO channel    │ │ temp. channel  │       │
                       │  │ DC/DC + 2 opto │ │ not isolated   │       │
                       │  │ EZO pH         │ │ ADS1115 module │       │
                       │  └─────┬──────────┘ └─────┬──────────┘       │
                       └────────┼──────────────────┼──────────────────┘
                          SMA socket         SMA (terminal)
                                │                  │
                                └───── probe ──────┘
                              pH electrode + PT-1000
```

## 4. Probes and connection

### 4.1 Lab probe

BNC plug. The device has **SMA sockets** only, so a lab probe needs an adapter from BNC to SMA. The
socket is an angled through-hole board socket at the edge of the EZO channel and looks out of the
underside of the enclosure. So there is no coax cable in the device, and the way to the input of the
EZO stays short. Without its own temperature sensor the source "fixed" or "external" applies, see 5.3.

### 4.2 Industrial probe (Atlas Gen 3 Industrial, with PT-1000)

From the data sheet (V 5.3):

| Value | |
|---|---|
| Range | pH 0–14 |
| Resolution / accuracy | 0.001 / ±0.002 |
| Response time | 95 % in 1 s |
| Temperature range | −5 to 99 °C |
| Pressure / depth | max. 100 PSI (≈ 6.9 bar) / 70 m |
| Reference electrode | double junction, Ag/AgCl |
| Temperature sensor | PT-1000, no polarity |
| Cable / connection | 3 m / SMA or tinned wires |
| Thread | 3/4" NPT |
| Recalibration | about once a year |
| Service life | about 4 years in use, about 5 years in storage |

- **Connection:**
  - pH: in the SMA version directly to the socket PROBE. With bare wires it needs an SMA plug.
  - PT-1000: with SMA to the socket TEMP, that is the standard. For bare wires there is the terminal
    next to it. Its opening in the enclosure is closed by a small cover that is taken out with the lid
    off (see 6.6).
  - Both sockets are the same and can be mixed up. They are labelled on the board and on the
    enclosure.
- **Thread:** 3/4" NPT is tapered and does not fit metric PVC or BSP pipe threads. It needs a matching
  adapter. Do not force it.
- **Installation:** tip down. The glass membrane must **never run dry**. If the return pump stops and
  the pipe drains, the probe sits in the dry. So install it at a low point of the pipe or directly in
  the sump.

## 5. Temperature

### 5.1 Why a sensor

- **When measuring:** the slope of the electrode changes by about 0.34 % per °C (59.16 mV/pH at
  25 °C). At pH 8.2 that is about 0.004 pH per °C, little in a stable tank.
- **When calibrating** the sensor really counts:
  - The buffers often have room temperature, the tank 25–26 °C.
  - The buffers themselves change with temperature, typically pH 10.00 → 10.05 at 20 °C. The firmware
    works out what they have (7.2).
  - With the probe in the buffer, the PT-1000 measures its true temperature. The firmware hands it to
    the EZO before each calibration point.
- **Tank temperature on the side:** without a second sensor in the tank.
- **Limit:** the compensation only corrects the electrode, not the temperature dependence of the water
  itself. That holds for every pH meter.

### 5.2 Reading the PT-1000: own channel with ADS1115

**Decided:** own measurement with an ADS1115 module in the temperature channel, **without galvanic
isolation** (circuit in 6.4). Compared in December 2026:

| Converter | Package | Resolution | Assessment |
|---|---|---|---|
| **ADS1115 (chosen)** | ready-made module, 10 pins, 2.54 mm | about 0.011 °C | plug-in, about 6 €, uses the existing I²C bus |
| AD7705BNZ | DIP-16 | about 0.005 °C | about 15–16 €, needs a crystal and two more GPIOs, hard to get |
| AD7705/TM7705 module | ready-made module | 16 bit | 2.5 V reference only fits a 5 V supply, negative inputs are tied to GND on the module |
| MCP3204 | DIP-14 | about 0.28 °C, plus up to about 0.55 °C converter error | enough for pH, too coarse for conductivity |
| MCP3424 | SOIC-14 | about 0.004 °C | SMD only |
| ADS122C04 | TSSOP-16 | finer | SMD only, 0.65 mm pitch |

The fine converter pays off because of the conductivity: it changes by about 2 % per °C.

- **Large signal, low demands:** the PT-1000 changes by about 3.85 Ω per °C. ±0.5 °C is enough for the
  pH compensation (≈ 0.002 pH at pH 8.2), ±0.1–0.2 °C after a one-point adjustment for showing the
  tank temperature.
- **Two wires are enough:** the 3 m cable of the industrial probe has clearly less than 1 Ω in total,
  less than 0.1 °C of error, and the adjustment removes it too.
- **No isolation:** the PT-1000 is a resistor with a large signal, stray currents in the water do not
  falsify it. This saves a second isolated supply and more optocouplers.
- **I²C:** address 0x48 (ADDR to GND).
- **Ratiometric measurement:** one current flows in series through series resistor, PT-1000 and
  reference resistor. The converter measures the voltage at the PT-1000 and at the reference resistor
  in the same range. Supply, series resistor, reference voltage and gain error cancel out, only the
  reference resistor counts.
- **Accuracy without adjustment:** a class B PT-1000 may be off by ±0.3 °C at 0 °C, plus the tolerance
  of the reference resistor (0.1 % ≈ 0.28 °C). The adjustment in 7.5 takes care of both.

### 5.3 Temperature source

The EZO gets the temperature of the water before each reading:

- **Sensor** (PT-1000 at the temperature channel), if one is connected.
- **Last value:** if the sensor fails, its last value holds for 15 minutes. Water changes slowly.
- **Fixed value** after that, or when there has been no value since the start: 25 °C unless set otherwise. The EZO
  assumes the same by itself.

The meter reports which of them it uses, and a failed sensor is a warning (7.5). For a device without a PT-1000 the
fixed value can be chosen as the only source (`temperature_source`, section 8), then a missing sensor is no fault.
Planned: an external source through MQTT/HA, later from the Doser too.

## 6. Hardware

### 6.1 Base (as in the Doser)

| Assembly | Part |
|---|---|
| MCU | Waveshare ESP32-S3-DEV-KIT (N16R8 as in the Doser, N8R8 is enough), in socket strips |
| Ethernet | USR-ES1 (W5500), SPI, in a socket strip |
| Clock | DS3231 module (with AT24C32), I²C 0x68 |
| Status | RGB light, common anode, 3× NPN |
| Button | setup / factory reset, GPIO 0 |
| Front buttons | 2 × 12 mm push button, type PBS-33B (momentary, normally open, plastic; no stainless steel because of the salt water), side by side in the lid below the display, each with its own connector on the board (JST-XH 2-pin, J9 left, J10 right: 1 signal, 2 GND). Left GPIO 21, right GPIO 38, each with 10 kΩ pull-up and 100 nF debounce on the board |
| Display | 3.5" IPS TFT, ST7796S, SPI, module on its own connector (6.5) |
| Supply | 12–24 V DC, Recom R-78E5.0-1.0 and R-78E3.3-0.5 (through-hole) |

**Supply 12–24 V:** the Recom regulators take up to 28 V at the input. The input has a fuse, reverse-
polarity protection and a TVS diode (P6KE30A) as in the Doser. The device works with a 12 V supply as
well as with the 24 V supply of the Doser. The pH channel is isolated, so a common ground with the
Doser does not disturb it.

**Common LGAL base (decided):** Ethernet, I²C, light, button and supply sense are on **the same GPIOs
as in the Doser d5v1 (board v1.1)**. So `lgal_core` brings the pins of the base itself
(`lgal/base_pins.h`), and each device only describes its own parts in its board header.

**Pin assignment `m1v1`:** see the table in [CLAUDE.md](../CLAUDE.md#2-esp32-s3-pin-assignment). Reasons
for the pins that differ from the Doser:

- **4 / 5** UART to the EZO, through the optocouplers (6.2).
- **7** backlight through a PNP high-side switch (BC327) with 10 kΩ base pull-up, so that the light is
  off during boot.
- **15–18** SPI3 of the display. Together with 7 these are the pins that are free on the Doser and are
  no strapping pins, so the display can keep its pins in the whole series.
- **41** reset of display and touch controller with 10 kΩ pull-up, so that they do not hang in reset
  during boot.
- **39** MISO of the display, so that the firmware can read it back (7.6).
- **21, 38** front buttons.
- **2, 42, 1** touch SDA, SCL, INT. The touch controller needs an I²C bus of its own (6.5).
- **40** free.

### 6.2 Isolation of the EZO channel

Only the EZO channel is isolated. It connects through two optocouplers to the UART and through a DC/DC
module to the 5 V supply of the base:

```
 base side (GND, 5 V, 3.3 V)   ┆   isolated side (GND_ISO)
                               ┆
 5 V ──► DC/DC 5 V → 5 V, 1 W ─┼─► LC filter ─► LDO 3.3 V ─► VCC EZO
                               ┆
 GPIO 4 (TX) ──► H11L1M ───────┼─► RX  EZO pH or EZO EC
 GPIO 5 (RX) ◄── H11L1M ◄──────┼── BC327 ◄── TX  EZO
                               ┆
```

| Task | Part | Package |
|---|---|---|
| Data isolation | 2 × H11L1M (optocoupler with Schmitt trigger, 3–15 V, open collector) | DIP-6, in an IC socket |
| LED driver on the EZO side | PNP BC327 | TO-92 |
| Isolated supply | 1 W module 5 V → 5 V, B0505S-1W or CRE1S0505SC (unregulated) | SIP-4 |
| Filter / regulator | LC filter, LDO 3.3 V LP2950 (EZO pH and EZO EC are specified for 3.3–5 V) | through-hole, LDO in TO-92 |

- **Why the LDO:** unregulated 1 W modules only hold their output voltage above about 10 % load. The
  EZO draws clearly less, so the voltage can rise well above 5 V. An LDO to 3.3 V makes the channel
  independent of that. No MCP1700: it only takes 6 V at the input.
- **Isolation in the layout:** between base and EZO channel runs a strip without copper on all layers.
  Only the two optocouplers and the DC/DC module bridge it.
- **Why UART instead of I²C:** SDA runs in both directions, an optocoupler in one only. Through-hole,
  I²C would need 2 × P82B96P and 3 optocouplers for about $14, with a marginal low level at the ESP32
  (0.67–0.79 V at a threshold of 0.825 V). UART needs 2 optocouplers for about $1.
- **Logic:** LED on = output low. Idle (UART high) both LEDs are off, the line is not inverted. Both
  outputs have a 4.7 kΩ pull-up on the receiving side.
- **LED current:** 470 Ω give 3.4–4.0 mA. The H11L1M needs 1.6 mA at most. Atlas gives no permitted
  current for the TX pin of the EZO, so a BC327 switches the LED and TX only sinks about 0.3 mA.
- **Speed:** the switching times of the H11L1M (4 µs at most) distort a bit by up to 15 % at 38400 baud
  and by 4 % at 9600 baud. The EZO runs at 9600 baud.
- **Cleanliness:** remove flux residues on the isolated side thoroughly after soldering. They form
  leakage paths, at the pH input as well as across the isolation strip.
- **Comparison with the carrier board from Atlas:** according to its data sheet (V 1.6) it isolates with
  an ADM3260, which bridges supply and I²C/UART lines with small transformers, and supplies the EZO
  with 3.9 V. This circuit does the same with through-hole parts and 3.3 V. The measurement itself is
  done by the EZO in both cases. In principle they are equivalent, but this circuit has not been built
  and measured. So test them against each other during start-up: same EZO, same probe, buffers pH 7
  and pH 4, noise and drift over a few hours each, then in the tank with running pumps.
- Test points in the EZO channel, printed on the board: VCC_ISO, GND_ISO, TX and RX of the EZO.

### 6.3 EZO channel

| Part | Type | Mounting |
|---|---|---|
| EZO pH or EZO EC | in socket strips 2.54 mm, pins as in the Atlas data sheet (the same for both) | plugged in |
| Probe socket | SMA, angled, same part as for the PT-1000 | through-hole |

- **Neutral net names:** `EZO_PRB`, `EZO_PGND`, `EZO_TX`, `EZO_RX`, not `PH_IN`. The silkscreen too
  ("EZO", "PROBE").
- The line from the SMA socket to the EZO is short, not next to fast signals, and has the ground of the
  channel below it. That is the stricter requirement of the pH input. For the EZO EC it is more than
  enough: conductivity is measured with AC voltage at a low-impedance cell.
- **Conductivity probes** come with BNC or SMA. BNC needs an adapter to SMA.
- **pH and conductivity in the same tank:** the conductivity measurement sends a current into the water
  and clearly disturbs a non-isolated pH measurement. As both devices have isolated channels, they run
  side by side.
- The EZO comes in **UART mode**. A used EZO that was switched to I²C has to be set back to UART first
  (Atlas data sheet, "Manual switching to UART mode": connect PGND to TX when switching on).

### 6.4 Temperature channel

Two-wire ratiometric measurement, current through a series resistor, directly on 3.3 V, GND and I²C of
the base:

```
 3.3 V of the base (R-78E3.3) ── RC filter (100 Ω + 10 µF)
    │
   R_V   6.8 kΩ, 1 % (cancels out in the ratio)
    │
    ├──── RC ──► A0   ADS1115 module
 PT-1000 (socket)
    ├──── RC ──► A1
    ├──── RC ──► A2
   R_REF 1.00 kΩ, 0.1 %, ≤ 25 ppm/K
    ├──── RC ──► A3
    │
 GND

 R_PT = R_REF × U(A0−A1) / U(A2−A3)
```

| Part | Type | Mounting |
|---|---|---|
| A/D converter | ADS1115 module (16 bit, I²C, 2 differential channels, 2.0–5.5 V). Pin order VDD, GND, SCL, SDA, ADDR, ALRT, A0–A3, about 28.3 × 18 mm | 1 × 10 socket strip, 2.54 mm |
| Reference resistor | 1.00 kΩ, 0.1 %, ≤ 25 ppm/K, metal film | through-hole |
| Series resistor | 6.8 kΩ, 1 %, metal film | through-hole |
| Input filter, protection | 1 kΩ in series at all four inputs and 100 nF film between the inputs, close to the module | through-hole |
| Sensor sockets | **SMA socket** and **pluggable screw terminal, 2-pin, 5.08 mm**, in parallel at the same input. Only one is used: SMA for sensors with an SMA plug, terminal for sensors with bare wires | through-hole |

**Values** (checked with the data sheet ADS1115 Rev. E, for a supply of 3.2–3.4 V):

- Current about 0.35–0.38 mA, self-heating of the sensor below 0.2 mW, negligible.
- Voltage at the PT-1000 at −5 to 99 °C about 0.35–0.51 V, at the reference resistor about
  0.35–0.39 V. Both channels in the range **±0.512 V**.
- 16 bit: about 0.011 °C per step, sensitivity about 1.4 mV per °C.
- **Load by the converter:** the input has typically 710 kΩ in this range. Both channels are loaded
  almost equally, about 0.04 °C remain at 25 °C and 0.08 °C at 50 °C. The firmware calculates it out or
  the adjustment removes it.
- **Offset error of the converter** (up to about 0.2 mV, a good 0.1 °C): removed by the adjustment.
- No sensor plugged in: channel 1 overflows, channel 2 is near 0. Short circuit: channel 1 near 0.
- `ALRT` is not connected. The I²C pull-ups of the module (10 kΩ) are in parallel to those of the base
  and do no harm.

**Because the channel is not isolated:**

- **Protection at the sensor sockets:** they lead outside and are tied to the ground of the base. Clamp
  diodes at both lines, once for both sockets, between sockets and filter.
- **Never two sensors at once:** SMA and terminal are in parallel. With a sensor at both, the device
  measures the parallel circuit (about 550 Ω, far below 0 °C) and reports "sensor implausible".
- **Quiet supply:** the divider hangs on the switching regulator R-78E3.3. Slow changes cancel out, the
  RC filter in front keeps the switching frequency away. The ADS1115 only partly suppresses 50 Hz at
  8 samples/s, so the firmware averages several values.
- **Layout:** ADS1115 module, divider and filter with their own quiet ground area, away from the Recom
  regulators, the ESP32 module and the lines to the display.

### 6.5 Display

| Item | Choice |
|---|---|
| Module | Waveshare 3.5inch Capacitive Touch LCD: IPS, 320×480, ST7796S, board 92.44 × 61 mm, visible 73.44 × 48.96 mm. Mounted in landscape |
| Front | the cover glass of the module, no extra pane. Soft foam tape around the window, see 6.6 |
| Operation | two front buttons, their function is shown in the picture above them (7.6) |
| Touch | fully wired, the firmware decides whether it is used. The operation does not depend on it: wet fingers and splashes cause false input |
| Connection | one JST-XH 15-pin connector for display and touch (J7), with the pin numbers of the socket on the module: 1 VCC (3.3 V), 3 GND, 4 MISO, 5 MOSI, 6 SCLK, 8 LCD_CS, 9 LCD_DC, 10 LCD_RST, 11 LCD_BL, 12 TP_SDA, 13 TP_SCL, 14 TP_INT, 15 TP_RST. The board does not use 2 (3V3) and 7 (SD_CS, card slot). That socket (GH1.25, 15-pin) only exists for surface mounting, so the board has a JST-XH connector as for the other cables. Wiring in the [build guide](build-guide.md#cables-to-the-lid) |
| Bus | SPI3, separate from the W5500 |
| Backlight | PNP BC327 switches 3.3 V to the BL pin of the module. PWM for the brightness, GPIO 7 low = on |
| Supply | 3.3 V from the R-78E3.3 (typically 63 mA according to the maker) |

**Touch controller:** the FT6336U (0x38) needs **its own I²C bus** on GPIO 2 / 42: the module has a level
shifter with its own pull-ups that does not get along with the 4.7 kΩ of the device bus. So the board has no
pull-ups on these lines. RST and TP_RST are connected on the board, GPIO 41 resets both: low for at least
5 ms, the touch controller reports about 300 ms later.

**Continuous operation:** the device runs 24/7. The reset is on a GPIO, so that the firmware can restart
the display after a fault without pulling the plug.

### 6.6 Enclosure

**All connectors are on the underside.** Seen from the front, from left to right: pH probe (SMA),
PT-1000 (SMA, next to it the terminal), network (RJ45), supply. All sockets sit on the board. The cables
hang down, so no water runs along them into the device.

First design: [hardware/m1v1/enclosure](../hardware/m1v1/enclosure/README.md).

- flat 3D-printed enclosure, 109 × 122.5 × 43 mm, not sealed against splash water
- display, below it two front buttons, each below its half of the picture, and the status light in the
  middle below them, all in the removable lid; four screws from the sides
- The glass of the display lies against the lid from the inside. Foam tape (EPDM, 5 × 1 mm) in a step
  around the window keeps splashes out of the gap.
- labels (PROBE, TEMP, LAN, 12–24 V) on the underside at the sockets, not on the front
- The opening of the PT-1000 terminal is normally closed by a small cover. Lips of the lid hold it on the
  left, on the right and in front, so it does not depend on the board; the base closes the way back. It has
  0.6 mm of play, because print services state ±0.3 mm for each part. On the LGAL Meter Temp a second cover of
  the same kind closes the PROBE opening, so there is only one lid for all devices.
- 35 mm DIN rail: one clip in the middle of the back, the same part as in the Doser
- clock module above the board
- The modules sit in socket strips of 7 mm height, as in the Doser. The opening for the RJ45 fits only
  this height.
- The setup button (SW1) is behind the display and only reachable with the lid off. So the setup Wi-Fi
  can also be started with the front buttons (7.6), the factory reset on purpose only inside.
- The rating plate (device password, name of the setup Wi-Fi) sits on the back beside the DIN rail clip.
  It can only be read with the device off the rail.
- About 60 mm of free space below the device for plugs and cables.

### 6.7 Structure of the schematic

KiCad with hierarchical sheets, so that blocks can be used in other LGAL devices:

| Sheet | Content | Reuse |
|---|---|---|
| `base` | ESP32 module, W5500, DS3231, RGB light, button, supply 12–24 V, connectors of the display and the front buttons | all LGAL devices with this base |
| `iso_ezo` | DC/DC, two optocouplers for UART, LDO, socket strip EZO, SMA socket | devices with an EZO |
| `rtd` | ADS1115 module, series and reference resistor, filter, protection, PT-1000 sockets (without isolation) | every device with temperature measurement |

**Size: 100 × 100 mm, 4 layers** ([picture](../hardware/m1v1/pcb/v1.0/m1v1-top.png)). All parts and four M3
holes fit without overlap, the parts cover about 60 % of the area.

| Area | Content |
|---|---|
| top left | connectors for clock, extension and status light, LED drivers, setup button |
| top right | connector of the display, below it the ESP32 module with the antenna at the right edge |
| bottom left | EZO channel, far from the antenna; SMA socket at the lower edge, the EZO directly above it |
| middle | ADS1115 module and temperature channel, SMA socket and terminal at the lower edge |
| bottom right | USR-ES1 with RJ45 and barrel jack at the lower edge, above them fuse, reverse-polarity protection, Recom regulators and the connectors of the front buttons |

| Layer | Base | EZO channel |
|---|---|---|
| top, bottom | tracks, rest GND | tracks, rest GND_ISO, around the probe line PGND |
| inner 1 | continuous GND | continuous GND_ISO |
| inner 2 | continuous 3.3 V | continuous GND_ISO |

- Tracks: input 12–24 V 1.2 mm, 5 V 0.8 mm (narrower in places), signals 0.3 mm.
- The line from the SMA socket to the EZO is 8.5 mm long, only on top, and surrounded on both sides by
  PGND, the reference line of the probe.
- The SPI lines to the USR-ES1 are up to 10 cm long, because module and ESP32 sit at opposite edges.
  Start with a low SPI clock.
- There is no copper below the antenna of the ESP32 except two short pieces at the pins.
- The isolation strip is 6 mm wide and set up as a keepout. A rule in `m1v1.kicad_dru` checks the
  clearance. It is only narrower at the DC/DC module: its pins have 2.54 mm pitch, about 1 mm remains
  between the pads of the two sides. That is enough for the low voltages here, it is no protective
  separation from mains voltage.

### 6.8 Building it yourself

The board comes bare and is soldered by hand completely, **through-hole parts only**. So a beginner
needs neither partial assembly nor fine soldering.

- The A/D converter is a ready-made ADS1115 module in a socket strip. The pin order of the module is
  fixed: clones with another order do not fit.
- Measure pin spacing and size of the module before the board is made, its seller only gives
  approximate dimensions.
- If a through-hole part disappears from the market, look for another through-hole circuit first, then
  for an SMD part.
- Parts and sources: [build guide](build-guide.md#1-parts-list).

### 6.9 Three device variants

Board, schematic, manufacturing data and enclosure are the same for all three. Only the covers of unused
openings differ.

| Variant | EZO | Fitted parts | Probe | Covers |
|---|---|---|---|---|
| **LGAL Meter pH** | EZO pH | all | pH probe at PROBE, PT-1000 at TEMP | `cover_terminal` |
| **LGAL Meter EC** (conductivity / salinity) | EZO EC | all | conductivity probe at PROBE, PT-1000 at TEMP | `cover_terminal` |
| **LGAL Meter Temp** (temperature only) | none | without the EZO channel | PT-1000 at TEMP | `cover_terminal`, and `cover_probe` in the PROBE opening |

- **Left out for temperature only:** see the [build guide](build-guide.md#temperature-only). **R106 stays
  fitted.** It holds GPIO 5 at 3.3 V, otherwise the input would be open.
- **The firmware is the same for all three.** `tools/provision.py --kind ph` (or `ec`, `temp`) stores over USB which
  one a device is, together with its secret. Its names follow from that (7.7), and which EZO belongs to it (7.1).
  Updates and the factory reset leave it alone.
- **Changing it later:** the same command with the other variant, there is no need to flash anything. The settings
  stay, with the same manufacturer master the passwords too. The host name changes. Over MQTT, Home Assistant then takes
  the meter for a new device, and the old one can be deleted there. The integration keeps the device and takes over its
  new name.
- From pH to conductivity: swap EZO and probe, store the new variant, calibrate. A temperature device can be
  extended to a pH or conductivity device by soldering in the parts and taking out the cover of the PROBE opening.

## 7. Firmware

All of this section is there, except where it says "planned". It has not run on a device yet.

### 7.1 Measuring

- **Variant (6.9):** the firmware asks the EZO with `i` what it is made for, and only uses the one that belongs to
  the variant of the device. If none answers, it reports a fault and goes on looking. An LGAL Meter Temp does not look
  for one. That is not concluded from a missing answer, otherwise a defective EZO would look like a missing one. A
  device without a stored variant works with the EZO that it finds.
- **Connection:** UART through the optocouplers. An EZO is delivered with 9600 baud, before its firmware 1.5
  (2014) with 38400. The firmware tries both and sets 9600 (`Baud,9600`, in old versions `Serial,9600`). Then it
  switches off the readings that the EZO sends every second by itself (`C,0`), and an EZO EC gives conductivity and
  salinity (`O,EC,1`, `O,S,1`) but nothing else. The EZO keeps these settings, so only what differs is written.
- **Reading** every 2 s: first the temperature (5.3) with `T,<°C>`, then `R` (600 ms to 1 s). `RT,<°C>` does both in
  one command, but only from firmware 2.12 (EZO pH) or 2.13 (EZO EC) on. The meter does not use it: `T` and `R` work
  with every version.
- **Answers** are lines of text without a checksum. New circuits send the value before `*OK`, old ones after it. A line
  with a character that is not text or with another number of values is dropped. A single wrong digit can get through.
  In readings the averaging catches it. What stays in use, such as the type of the EZO and its number of calibrated
  points, is asked until two answers are the same.
- **Averaging** as for the temperature (7.5): mean of the last 8 readings without the two lowest and the two highest.
  The first value is there after 4 readings, about 8 s, a real change is followed completely after 16 s.
- **States:** a fault only counts after 3 readings in a row. Every state from `uncalibrated` on turns the light
  yellow, and only `ok` and `uncalibrated` have a value.

  | State | Meaning |
  |---|---|
  | `ok` | |
  | `starting` | no value yet |
  | `calibrating` | the probe is not in the water of the tank (7.2), so there is no value |
  | `uncalibrated` | there is a value, but the EZO has not been calibrated: do not rely on it |
  | `implausible` | pH below 2 or above 12, or conductivity 0: probe not connected, dry or broken. The input of an EZO pH without a probe is open and can also show an ordinary value, so this does not find every missing probe |
  | `wrong_ezo` | the EZO does not belong to this variant: an EZO EC in an LGAL Meter pH, or one for something else, such as ORP |
  | `no_ezo` | no EZO answers |
  | `off` | not measured: no 12–24 V supply, or an LGAL Meter Temp |

- **Planned:** a hint while the value still moves.

### 7.2 Calibrating

The meter leads through a calibration step by step and decides when a point can be stored. The web UI (9) and the
display (7.6) only show it, everything goes over REST (section 8). The calibration itself is kept by the EZO. Which
solutions it starts with depends on the water of the tank, a setting (`water`, section 8).

**Points for pH:** the EZO calculates below and above pH 7 separately, each side has a slope of its own. So pH 7 is
always needed, and of the other two the one on the side of the water:

| Water | Solutions |
|---|---|
| Sea water, about pH 8.2 (default) | 7 and 10 |
| Fresh water | 7 and 4 |

In sea water a point at pH 4 changes nothing. Instead of pH 10 every solution from pH 8 to 13 can be used, such as
pH 9. One point or three can be chosen as well, and a single one can be repeated once the EZO is calibrated.

**Points for conductivity:** first the dry probe in the air, then one solution:

| Water | Solution |
|---|---|
| Sea water (default) | 53 mS/cm, that is sea water with 35 PSU |
| Fresh water | 1413 µS/cm |

- With two solutions a wider range is right, such as 12.88 and 80 mS/cm. The second one needs at least twice the
  conductivity of the first.
- A probe with another cell constant K needs its value at the start of the calibration.
- In a conductivity probe nothing wears out. So once is enough, until the probe, its cable or the EZO is changed.

**Course:**

1. The meter reads the old calibration out of the EZO.
2. Rinse the probe and put it into the solution, together with the PT-1000. Without a sensor in it, the temperature of
   the solution has to be typed in. A conductivity probe is dried and stays in the air for its first point. In a
   solution there must be no bubbles in it, shaking helps.
3. The meter waits until the reading stands still: for 30 s the average (7.1) changes by less than 0.01 pH or 0.5 % of
   the conductivity, and the temperature of the sensor by less than 0.1 °C. Nobody can skip that, not over REST either:
   with a point that is stored too early the readings drift afterwards (data sheet of the EZO pH).
4. Compare the value with the bottle, for pH also the temperature that it is for, and store the point.
5. The same with the next solution. After the last one the meter rates the pH probe and keeps the date (7.3).
6. Put the probe back into the water and finish. Until then there are no values of the tank: the state of the probe and
   of the temperature is `calibrating`.

**Temperature of the solution:** the value on a bottle is for 25 °C, with some makers of pH solutions for 20 °C. The EZO
needs the one that the solution has now, and the meter works it out.

- **pH:** 10.00 becomes 10.05 at 20 °C. Solutions with the same pH are mostly made of the same, so one curve does for
  all makers: at pH 4, 7, 9 and 10 the tables of
  [Reagecon](https://knowledge.reagecon.com/wp-content/uploads/2025/01/pH-Value-versus-Temperature-Tables-for-Reagecon-DIN-Buffer-Standards-v2.pdf),
  [Yokogawa](https://yokogawa.com/us/library/documents-downloads/technical-information/a-word-about-buffers) and
  AppliChem ([7](https://www.analytics-shop.com/media/pdfs/AP272170.1211.pdf),
  [9](https://www.analytics-shop.com/media/pdfs/AP272172.1211.pdf),
  [10](https://www.analytics-shop.com/media/pdfs/AP272586.1211.pdf)) are at most 0.015 beside it between 15 and 30 °C. A
  TRIS buffer is different, its pH changes several times as much: it has to be as warm as it says on its bottle.
- **25 or 20 °C** is chosen in the web UI. The next solution and the next calibration begin with the same, as the
  bottles are mostly from the same maker. So it is right at the display as well, where nothing can be typed in.
- **Conductivity:** 53 mS/cm are only 49.9 mS/cm at 22 °C. Without converting them the salinity would be about 2 PSU
  wrong. The meter uses the formula for sea water (practical salinity scale, PSS-78). Solutions of potassium chloride
  differ from it by less than 1 % between 15 and 35 °C. The EZO itself must not compensate while calibrating (data
  sheet), so it gets 25 °C.

**Checks:**

- **Wrong solution, pH:** a point is refused when the reading does not fit. At pH 7 it may be 1 pH beside the value. At
  the others the slope from pH 7 to the solution has to be 70 to 120 % of the ideal one: with less the probe is worn
  out, and a probe that is still in sea water does not pass for one in pH 9 or 10.
- **Wrong solution, conductivity:** a dry probe may show 100 µS/cm. In a solution it may be 50 % off, as up to 40 % are
  normal before it is calibrated. With two solutions, the reading has to be as far off in the second one as in the
  first, within 25 %. So another cell constant is noticed as well.
- **Stored:** afterwards the EZO has to show the value of the solution, within 0.1 pH or 5 %. Otherwise the point has to
  be stored once more.
- **Giving up:** the EZO gets its old calibration back. The meter keeps it in flash until the new one is complete, so
  this works after a power cut too, and a factory reset does not erase it. It gives up by itself when nobody goes on for
  30 minutes. If all points are stored by then, the new calibration counts. An EZO before firmware 2.10 (2017) does not
  give its calibration out: there the old one is lost with the first point.

**Commands of the EZO** (driver `meter/ezo.h`):

| Command | EZO | |
|---|---|---|
| `Cal,mid,<pH>` | pH | first point, at pH 7. It deletes the others |
| `Cal,low,<pH>`, `Cal,high,<pH>` | pH | below and above pH 7. The EZO calculates these two sides separately, a point only changes its own |
| `Cal,dry` | EC | first point, with the dry probe in the air |
| `Cal,<µS/cm>` | EC | one solution |
| `Cal,low,<µS/cm>`, `Cal,high,<µS/cm>` | EC | two solutions instead. The readings only change with the second one |
| `Cal,?`, `Cal,clear` | both | how many points there are, delete them |
| `Slope,?` | pH | slope below and above pH 7 in %, from firmware 2.13 on also the offset in pH 7 in mV. A side without a point has exactly 100 % |
| `K,<n>` | EC | cell constant of the probe: 1.0 as delivered, 0.1 for water with little, 10 for water with very much salt |
| `Export`, `Import,<text>` | both | the calibration out of the EZO as text and in again, from firmware 2.10 (2017) on. The EZO checks the text and restarts |

An EZO pH only takes the temperature of the buffer into account from firmware 2.13 (2019) on, before that it
calibrates as if every buffer had 25 °C. At 20 °C that makes 0.02 pH at pH 8.2.

**To be tried on a real EZO:**

- The data sheet describes two points only as pH 7 and 4. If the EZO refuses pH 10 without pH 4, all three points are
  needed. The meter would report `not_stored` then.
- How the answers to `Export` look exactly is not quite clear from the data sheet, nor whether the cell constant is in
  them. The meter gives that back separately.
- Whether `Cal,dry` deletes an old calibration. The meter does that before with `Cal,clear` and sets the cell constant
  again.

### 7.3 Condition of the probe

Once it is calibrated, an EZO pH tells how the probe compares with an ideal one (`Slope,?`): its slope below and above
pH 7 in %, and its offset in pH 7 in mV. The meter makes a rating of it:

| `condition` | Slope | Offset | |
|---|---|---|---|
| `good` | from 90 % | up to 15 mV | like a new probe |
| `aging` | from 85 % | up to 30 mV | it still measures, but will have to be replaced |
| `worn` | below 85 % | over 30 mV | clean the probe and calibrate again with fresh solutions. If that does not help, replace it |
| `doubtful` | over 105 % | | steeper than an ideal probe: a solution was too old or the wrong one. Calibrate again with fresh ones |

- **Limits:** for `good` those of the data sheet for a new probe, the others are those that
  [Hanna](https://pages.hannainst.com/hubfs/006-finished-content/pH_Guides/ph-electrode-troubleshooting-guide--hanna-instruments.pdf)
  gives for its electrodes.
- The worse one of the two slopes counts. A side of pH 7 that was not calibrated does not count, and neither does the
  offset before firmware 2.13 (2019), which does not tell it.
- **Old solution:** pH 10 takes up carbon dioxide from the air, then the slope seems to be lower than it is. An open
  bottle should be used up within 1 to 3 months (Hanna).
- **Last calibrations:** the meter keeps the last 8 in flash, each with its date, points and slope. One that was given
  up is not among them. There is no date when the meter did not know the time.
- **Reminder:** 12 months after the last calibration, or after another time (`remind_months`, section 8), on the same
  day of the month. Only for pH, a conductivity probe does not wear out (7.2). The meter only knows calibrations that
  were done with it, not those of an EZO that comes from another device.

### 7.4 Limits and history

- **Limits:** a lower and an upper one for pH, salinity (in fresh water the conductivity) and temperature. They are
  settings (section 8) and off until somebody sets them, because the right values depend on the tank.
- A value beyond its limit is an **alarm** after 60 s, so that a hand in the tank is none: the light blinks red (7.7),
  Home Assistant and the web UI say which value it is. It ends when the value is back a little further than the limit
  (0.05 pH, 0.3 PSU, 1 % of the conductivity, 0.2 °C), so that it does not go on and off all the time.
- Without a value that can be relied on (calibration, a fault, a probe that is not calibrated) there is no such alarm.
  Those states report themselves. A fixed temperature has no limits either.
- **History:** every minute the meter keeps its values, and as an **event** whatever happens: an alarm or a warning
  and its end, a calibration, a change of the settings with where it came from (web UI or API key), every start with
  its reason and every update of the firmware. All of it stays for 90 days. The web UI (9) shows it, the values can be
  exported as CSV (section 8).
- Only values that can be relied on are kept, as for the limits. A probe that is not calibrated leaves a gap, and
  without a valid time nothing is kept at all.
- It lies on the partition `storage` (LittleFS), with one file per day (UTC) for the values, 8 bytes per minute, and one
  for the events, a line of text for each. 90 days are about 1 MB. If three quarters of the partition are full before
  that, the oldest days go first. A task of its own writes, so that measuring never waits for the flash. The factory
  reset deletes the history, an update keeps it.
- **Wear of the flash:** adding a value erases one block of 4 KB, LittleFS uses all of them in turn. With 8 MB flash
  each one is erased about 3 times a day. It stands 100 000 times.

### 7.5 Temperature

- **Driver ADS1115:** I²C 0x48, range ±0.512 V, 8 samples/s, single shot. Alternately channel 1 (A0−A1,
  PT-1000) and channel 2 (A2−A3, reference resistor), R_PT = R_REF × U1 / U2, without the load of the converter
  (6.4). One pair takes about 0.3 s, all the time.
- **Conversion** resistance → °C by Callendar-Van Dusen (IEC 60751, R₀ = 1000 Ω).
- **Averaging:** mean of the last 8 pairs without the two lowest and the two highest, so a single disturbed reading
  does not show. The first value is there after 4 pairs, a real change is followed within about 2.5 s.
- **States:** a fault only counts after 3 pairs in a row. Then there is no value, and the light turns yellow.

  | State | Meaning |
  |---|---|
  | `ok` | |
  | `starting` | no value yet |
  | `calibrating` | the sensor is in a solution (7.2), what it measures is not the temperature of the tank |
  | `no_sensor` | nothing connected or a broken wire: channel 1 beyond its range, no current through channel 2 |
  | `implausible` | below 800 Ω (−51 °C) or above 1400 Ω (104 °C): short circuit, two sensors at once, another type of sensor |
  | `no_converter` | the ADS1115 does not answer |
  | `off` | not measured: no 12–24 V supply, or a fixed temperature is set (5.3) |

- **Adjusting** to a reference thermometer, in the web UI: one point moves all values by its difference, a second one
  that is at least 10 °C away turns them as well, so that both are right. One is enough, best at the temperature of the
  tank: what is left of an error comes from the tolerances of sensor, cable and reference resistor and hardly depends
  on the temperature. More than 5 °C of difference, or a slope that is off by more than 10 %, is refused as a mistake.
- Everything that uses the temperature has the adjusted one: display, limits, history, Home Assistant and the EZO (5.3).

### 7.6 Display

- **Driver:** ST7796S through `esp_lcd` (ESP-IDF), drawn with LVGL. Driving the display, brightness, front buttons and
  the basic pictures are an optional part of `lgal_core`, the pictures with readings belong to the meter
  (`meter_display`, section 10). The display gets its 3.3 V from the board, so without the 12–24 V supply it stays off.
- **Main picture:** the reading in large, the temperature beside it, below them a curve of the last 24 hours. At the
  top the state as colour and text, the network and the time. The left button goes on to the temperature in large, to
  the conductivity with an EZO EC in sea water, and to the probe with its condition (7.3), slope and offset or cell
  constant and the dates of its calibrations.
- **Alarm and warning:** an alarm (7.4) fills the picture with the value and its limit until somebody presses OK. After
  that it only stands at the top, where a warning is from the start. The menu lists them all.
- **Calibrating:** from the start of a calibration, here or in the web UI, the display shows its current step (7.2):
  the solution, what to do with the probe, its value and how still it stands, the temperature, and at the end how
  good the probe is.
- **Info:** model, name, network, IP address and firmware version.
- **Setup:** while the setup Wi-Fi is on, its name and address are in the menu. A device that is not set up yet shows
  them all the time.
- **Two front buttons:** what they do is shown at the bottom of the picture above each button.

  | Picture | left | right |
  |---|---|---|
  | Readings | next view | menu |
  | Menu | next | OK |
  | Calibrating | cancel | store the point (only with a stable value) |
  | Alarm | details | OK |

  So a calibration (1/2/3 points in the menu) and the setup Wi-Fi can be started at the device too. OK
  has to be held for 3 s for them, so that it does not happen by accident. The setup Wi-Fi is
  needed here because the button SW1 is inside; its password is on the rating plate. All other settings
  stay in the web UI. After 2 minutes without a press the main picture comes back, except during a calibration.
- **Button at GPIO 0 (SW1):** only setup Wi-Fi (3 s) and factory reset (10 s), as in the Doser. The
  factory reset is not in the menu, so nobody triggers it from outside.
- **Continuous operation (24/7):** the backlight normally runs dimmed (25 % at first), that spares the LEDs, which age
  first. It is at 100 % for a minute after a press, during a calibration and as long as nobody has acknowledged an
  alarm.
- **Brightness:** adjustable in the web UI, at night darker or off (times through RTC/NTP). When it is off, the first
  press only switches it on. The settings are behind `GET/PUT /api/v1/system/display` of the core.
- **Restarting the display:** reset through GPIO 41 at start, once a day and when both front buttons are
  held together for 5 s. Measuring and network go on meanwhile. Planned: through MISO (GPIO 39) the firmware can also
  read back the state of the display and restart it when it hangs; whether this works reliably has to be tried on the
  built board.
- **Language:** the one of the web UI. The texts are in `components/meter_display/lang/`, those of the core in its own
  folder.
- With an EZO EC the main picture shows salinity instead of pH, in fresh water conductivity, and in the variant
  "temperature only" the temperature in large. That one has no calibration in its menu.
- It has only run on a computer so far (section 9, mock server). The colours, the direction of the picture and the clock
  of the SPI bus (20 MHz for now) have to be checked on the built board.

### 7.7 Base

It comes from `lgal_core` and works as in the Doser: LAN with Wi-Fi as fallback, setup Wi-Fi with wizard, sign-in,
maintenance page, updates over the network with rollback, time from NTP with the clock module as fallback. Its
behaviour and its API (`/api/v1/auth`, `system`, `net`, `ota` and `mqtt`) are described in the
[technical documentation of the Doser](https://github.com/ssiergl/lgal-doser/blob/main/docs/technical.md#access).
In the meter:

- **Names:** the host name is `lgal-meter-ph-xxxx`, by variant (6.9) with `ec` or `temp`, and `xxxx` from the MAC
  address, until the device gets a name of its own in the settings. The variant is also part of the model name ("LGAL
  Meter pH"), and `GET /api/v1/system/info` gives it as `kind`. Without a stored variant it is `lgal-meter-xxxx`.
- **Start:** its steps are those of every LGAL device (`lgal/start.h` in the core), `main/main.cpp` puts those of the
  meter in between. A part that does not start is only missing and the meter measures without it: LAN or Wi-Fi, clock
  module, web server.
- **Watchdog:** the tasks of the probe and of the temperature are under the task watchdog, like the idle tasks of both
  cores. If one of them hangs for 10 s, the meter writes a crash report and restarts. Otherwise it would show its last
  value for ever, and no alarm would come.
- **Emergency mode:** a device that crashes again and again hardly measures. After three crashes in a row, each less
  than 10 minutes after the start, the meter starts without the network and all that belongs to it (LAN, Wi-Fi, web
  server, MQTT, updates) and goes on measuring. After an hour it restarts with the network, at once when the button is
  held for 3 s or after a power cut. If it crashes three times without the network as well, that is not the cause, and
  it starts with it again. Before the setup there is no emergency mode, as the setup needs the network
  (`lgal/emergency.h`).
- **New firmware** is only kept when the meter can be reached with it and measures, otherwise the previous one comes
  back. A sensor or an EZO that does not answer is no reason for that. While somebody calibrates no update starts
  (`409`, `calibration_running`), and during an update no calibration: an update ends in a restart.
- **Supply voltage:** measured at GPIO 6, shown by `GET /api/v1/system/info` (`supply` with `state` and `volts`, next
  to the revision of the board, `board_rev`). Both thresholds have 0.5 V of hysteresis.

  | State | Voltage | Meaning |
  |---|---|---|
  | `ok` | from 10 V | |
  | `low` | 7 to 10 V | warning. A 12 V power supply never goes that low in normal use |
  | `missing` | below 7 V | USB power only: the 5 V regulator needs 8 V. The 3.3 V rail then only gets current through the pins of the ESP32, so LAN, clock module and measuring stay off. After the setup the device opens the setup Wi-Fi for 30 minutes, so that it can be reached without LAN. When the supply is back, it restarts |

  On an ESP board without the circuit of the meter, GPIO 6 at 3.3 V stands for a supply.
- **Status light**, highest priority first:

  | Colour | Meaning |
  |---|---|
  | red, fast blinking | no 12–24 V supply, a value beyond its limit (7.4), or the emergency mode |
  | white, fast blinking | firmware update running |
  | magenta, pulsing | a calibration is running. Without an answer of the EZO the light is yellow |
  | white, slowly pulsing | setup Wi-Fi on |
  | yellow, slow blinking | warning: supply below 10 V, no valid time, clock module not answering, no network or no web server, a fault of the probe (7.1) or of the temperature (7.5) |
  | green | ready, connected via LAN or Wi-Fi |
  | white fading in | start |

- **Button SW1**, on release: held for 3 s it opens the setup Wi-Fi for 30 minutes (light white), for 10 s it resets
  the device to the factory state (light red). Pressed at power-on = ESP download mode.

## 8. Interfaces

### REST (same sign-in as the Doser)

Every API key may read (`GET`). `PUT` and `POST` need one with "Control", as in the Doser; otherwise the answer is
`403` with `key_not_allowed`.

`GET /api/v1/meter/state` gives the current readings. A value that is not known is `null`:

```json
{
  "probe": {
    "state": "ok", "kind": "ph", "ph": 8.213, "condition": "good", "limit": null,
    "calibration": {"points": 2, "calibrated_at": 1798470000, "due_at": 1830006000, "due": false},
    "compensation": {"celsius": 25.43, "source": "sensor"}, "firmware": "2.17"
  },
  "temperature": {"state": "ok", "celsius": 25.43, "measured": 25.26, "limit": null, "ohms": 1098.4},
  "alarms": {"critical": false, "warning": false, "conditions": []}
}
```

- `state`: see 7.1 and 7.5
- `kind`: what the EZO is made for, `ph`, `ec` or `other`. It is `null` until one has been found, then the rest is
  missing. With `wrong_ezo` only `firmware` follows.
- `ph`: with an EZO EC `us_cm` (conductivity in µS/cm) and `psu` (salinity) are there instead.
- `condition`: rating of the pH probe (7.3), `null` with an EZO EC or without a calibration
- `limit`: `low` or `high` while the value is beyond this limit (7.4)
- `calibration`: how many points the EZO has, when that was done (UTC in seconds, `null` if not known), when the next one
  is due (`due_at`, `null` without a reminder, 7.3) and whether that time has come (`due`)
- `measured`: the temperature without its adjustment (7.5)
- `compensation`: the temperature that the EZO works with, and its `source`: `sensor`, `last` or `fixed` (5.3)
- `firmware`: version of the EZO
- `ohms`: resistance of the PT-1000. It is also there with `implausible`, to find the cause.
- `alarms`: what the meter has to report, the same as over MQTT (see there)

`GET /api/v1/meter/probe` gives what is behind the rating, and the last calibrations, the newest first:

```json
{
  "slope": {"acid": null, "base": 92.1, "offset_mv": -9.4}, "k": null,
  "calibrations": [
    {
      "calibrated_at": 1798470000, "kind": "ph",
      "steps": [
        {"point": "mid", "value": 7.00, "bottle_celsius": 25}, {"point": "high", "value": 10.00, "bottle_celsius": 25}
      ],
      "slope": {"acid": null, "base": 92.1, "offset_mv": -9.4}, "condition": "good"
    }
  ]
}
```

- `slope`: of the pH probe, in % of the ideal one below (`acid`) and above pH 7 (`base`). `null` for a side that was not
  calibrated. `offset_mv` is `null` before firmware 2.13 of the EZO.
- `k`: cell constant of the conductivity probe, only with an EZO EC
- `steps`: as for `/api/v1/meter/cal` below

`GET /api/v1/meter/config` gives the settings. `PUT` changes those that are in its body and gives back all of them:

```json
{
  "temperature_source": "sensor", "fixed_celsius": 25.00, "remind_months": 12, "water": "sea",
  "limits": {
    "ph": {"low": 7.80, "high": 8.60}, "psu": {"low": null, "high": null},
    "us_cm": {"low": null, "high": null}, "celsius": {"low": 24.00, "high": 27.00}
  }
}
```

- `temperature_source`: where the EZO gets the temperature of the water from, `sensor` (PT-1000) or `fixed` (5.3).
  An LGAL Meter Temp always uses the sensor.
- `fixed_celsius`: 0 to 50 °C
- `remind_months`: after so many months the calibration of a pH probe is `due` again, 1 to 24, 0 = never
- `water`: `sea` or `fresh`, it decides with which solutions a calibration starts (7.2)
- `limits`: `low` and `high` of each value (7.4), `null` = none. The device only looks at the values it has. Largest
  ones: 14 for `ph`, 50 for `psu`, 500 000 for `us_cm`, 50 for `celsius`. `PUT` also takes single ones, e.g.
  `{"limits": {"ph": {"high": 8.5}}}`.

`GET /api/v1/meter/cal` shows how far a calibration (7.2) is. While none is running, only `state` and `failure` are
there:

```json
{
  "state": "waiting", "failure": null, "kind": "ph", "can_restore": true,
  "steps": [
    {"point": "mid", "value": 7.00, "bottle_celsius": 25, "stored": true},
    {"point": "high", "value": 10.00, "bottle_celsius": 25, "stored": false}
  ],
  "step": 1, "expected": 10.04, "reading": 9.713, "steady": 60, "fits": true,
  "solution": {"celsius": 21.50, "source": "sensor"}
}
```

- `state`:

  | State | Meaning |
  |---|---|
  | `idle` | none is running |
  | `preparing` | the old calibration is read out, a few seconds |
  | `waiting` | for the probe in the solution of `step`, then for `store` |
  | `storing` | the EZO takes over the point, a few seconds |
  | `done` | all points are stored, the probe goes back into the water. The new calibration with its rating is the first one of `calibrations` (`/api/v1/meter/probe`) already, `/api/v1/meter/state` has it after `finish` |
  | `restoring` | given up, the EZO gets its old calibration back. If it does not answer, this waits for it |
  | `clearing` | the calibration is being deleted |

- `failure`: what went wrong with the last point (`not_stored`), or why the last calibration was not completed:
  `forgotten` (nobody went on for 30 minutes), `interrupted` (restart in the middle), `not_restored` (the old one is
  lost), `not_cleared`. Otherwise `null`.
- `can_restore`: `false` when the EZO cannot get its old calibration back
- `steps`: the points in their order, each with the value on the bottle of its solution and the temperature that it is
  for, 25 or 20 °C (`bottle_celsius`). `step` is the index of the current one.
  - pH: `mid` (pH 7), `low` (below) and `high` (above)
  - conductivity in µS/cm: `dry` (without a bottle, both are `null`), then `single` or `low` and `high`
- `expected`: what the current solution has at its temperature
- `reading`: what the EZO shows in it
- `steady`: 0 to 100 %. With 100 the reading stands still and the point can be stored.
- `fits`: `false` when this cannot be the solution of the current point
- `solution`: its temperature and where that comes from, `sensor` or `typed`

`POST /api/v1/meter/cal` goes on with it. The answer is the same as with `GET`, the EZO does its work after it:

| Body | |
|---|---|
| `{"action": "start"}` | starts with the points for the water of the settings, or for the one in `"water": "fresh"`, or with those in `"points": ["mid", "low", "high"]`. `"k": 10` with an EZO EC: cell constant of another probe, 0.1 to 10. `"bottle_celsius": 20`: for all solutions, otherwise it is that of the last calibration |
| `{"action": "set", "value": 9.00, "bottle_celsius": 20, "celsius": 21.5}` | what is on the bottle of the current solution, and its temperature; one of them is enough. `bottle_celsius` is for the solutions after it as well. `celsius` only counts while there is no sensor, `null` deletes it |
| `{"action": "store"}` | stores the current point. What `set` changes is possible here too |
| `{"action": "finish"}` | the probe is back in the water |
| `{"action": "cancel"}` | gives up |
| `{"action": "clear"}` | deletes the calibration of the EZO |

What it cannot do is refused, with `400` and `invalid_param` (the message is the name of the member) or with `409`:

| Code | |
|---|---|
| `no_ezo` | there is no EZO that can be calibrated |
| `calibration_running`, `no_calibration` | `start` or `clear` while one is running, everything else while none is |
| `busy` | the EZO is still working on the last request |
| `ota_in_progress` | `start` or `clear` while a firmware update is running |
| `points_missing`, `all_stored` | `finish` before the last point is stored, `store` after it |
| `no_temperature` | there is no sensor, `celsius` is needed |
| `not_steady` | the reading is still moving |
| `wrong_solution` | the reading does not fit the value |

`GET /api/v1/meter/temp/cal` gives the adjustment of the temperature (7.5), `POST` replaces it. Each of its points, at
most two, has the `measured` value of the sensor and the `actual` one of the reference thermometer. Without points the
temperature is not adjusted, and `adjusted_at` is `null`:

```json
{"adjusted_at": 1798470000, "points": [{"measured": 25.26, "actual": 25.43}]}
```

A request only needs the points. It is refused with `409` and `too_far` (more than 5 °C of difference), `too_close`
(two points less than 10 °C apart) or `points_differ` (they do not fit together).

`GET /api/v1/meter/history?from=1798383600&to=1798470000&step=5` gives the values of the history (7.4) between two times
(UTC in seconds), in steps of so many minutes (5 without `step`), at most 400:

```json
{
  "keep_days": 90, "from": 1798383600, "step": 5, "count": 288,
  "ph": [[8.213, 8.206, 8.221], null], "celsius": [[25.43, 25.41, 25.46], [25.44, 25.42, 25.46]]
}
```

- Each step has the mean, the lowest and the highest value, or `null` without any. The first one begins at `from`.
- `ph`, `us_cm`, `psu` and `celsius`: only those that there is something of
- `keep_days`: so long the meter keeps everything

`GET /api/v1/meter/history.csv?from=…&to=…` gives the value of every minute, with the time in UTC and in the time zone of
the device.

`GET /api/v1/meter/events` gives the events, the newest first. All parameters are optional: `from` and `to` as above,
`kind`, `limit` (50, at most 200) and `offset`. `more` says whether there are others after these:

```json
{
  "more": false,
  "events": [
    {"utc": 1798470000, "kind": "alarm", "code": "alarm", "what": "ph_low", "by": "device"},
    {"utc": 1798466400, "kind": "settings", "code": "settings", "what": "limits", "by": "browser"}
  ]
}
```

| `kind` | `code` | `what` |
|---|---|---|
| `alarm` | `alarm`, `warning`, `over` | the condition, as over MQTT |
| `calibration` | `calibration`, `cleared`, `restored`, for the temperature `adjusted` and `unadjusted` | for `calibration` the rating of a pH probe (7.3) |
| `settings` | `settings`, `network`, `mqtt`, `time_set`, `password`, `key_added`, `key_removed` | for `settings`: `measuring`, `limits`, `language`, `time`, `led` or `name` |
| `system` | `start`, `updated` | for `start`: `power_on`, `restart`, `power_low` or `crash`, for `updated` the firmware before and now: `0.1.0/0.2.0` |

`by` is `device`, `browser` or `api_key`.

### WebSocket `/api/v1/ws`

It comes from the core. Its status message has the readings (`probe`, `temperature` and `alarms` as in
`/api/v1/meter/state`) and how far a calibration is (`cal`, as `/api/v1/meter/cal` gives it):

```json
{
  "type": "status", "seq": 42, "utc": 1798470000, "time_valid": true,
  "probe": {}, "temperature": {}, "alarms": {}, "cal": {}
}
```

The device sends it after connecting, on every change (it looks every 250 ms) and at least every 10 s. It takes up to
4 connections. The sign-in is the same as for REST.

### MQTT / Home Assistant

With a broker in the settings (web UI or `PUT /api/v1/mqtt`) the meter announces itself in Home Assistant.
These entities are its own:

| Entity | Device | |
|---|---|---|
| pH | LGAL Meter pH | |
| Conductivity, Salinity | LGAL Meter EC | in µS/cm and PSU |
| Temperature | all | not with a fixed temperature (5.3) |
| Probe condition | LGAL Meter pH | `good`, `aging`, `worn` or `doubtful` (7.3) |
| Last calibration | pH and EC | |
| Next calibration | LGAL Meter pH | not without a reminder (`remind_months`) |

- What every LGAL device has comes from the core (`lgal/ha.h`): alarm, warning, supply voltage and the update of the
  firmware.
- A value goes out every 30 s, as it moves a little all the time and Home Assistant stores each change. A new state goes
  out at once.
- As long as there is no value, such as during a calibration, the entity is unknown.
- A device without a stored variant (6.9) has the entities of the EZO that it finds.

The topics lie below `lg-aquatic-life/meter/lgal-meter-ph-xxxx`, unless the settings name another base topic. What is
not known is `null`:

| Topic | Content |
|---|---|
| `<base>/probe/state` | `{"state": "ok", "ph": 8.213, "condition": "good", "calibrated_at": "2026-12-28T15:00:00+00:00", "due_at": "2027-12-28T15:00:00+00:00"}`, with an EZO EC `us_cm` and `psu` instead of `ph` |
| `<base>/temperature/state` | `{"state": "ok", "celsius": 25.43}` |
| `<base>/status` | `online` or `offline` |
| `<base>/state` | `{"critical": false, "warning": true, "conditions": ["probe_no_ezo"], "supply_v": 23.9}` |
| `<base>/update` | installed and newest version, progress of an update |
| `<base>/update/set` | `install` starts the update, if the settings allow control over MQTT |

`critical` and `warning` are what the status light shows (7.7), except that only the light shows a missing network.
`conditions` says why:

| Condition | Meaning |
|---|---|
| `supply_missing` | alarm: no 12–24 V supply |
| `ph_low`, `ph_high`, also with `salinity_`, `conductivity_` and `temperature_` | alarm: the value is beyond this limit (7.4) |
| `supply_low` | supply below 10 V. This and all others are warnings |
| `rtc_fault`, `time_invalid` | the clock module does not answer, there is no valid time |
| `probe_uncalibrated`, `probe_implausible`, `probe_wrong_ezo`, `probe_no_ezo` | state of the probe (7.1) |
| `temperature_no_sensor`, `temperature_implausible`, `temperature_no_converter` | state of the temperature (7.5) |

The integration [LG Aquatic Life for Home Assistant](https://github.com/ssiergl/lgal-ha) knows the meter as well
(`meter.py` and `meter_entities.py` there). It works without MQTT, over the REST API with an API key, and also has the
settings and the limits.

## 9. Web UI

`http://lgal-meter-ph-xxxx.local/` opens it (names: 7.7). It has two parts:

- The **frame**, the same on every LGAL device, comes from the [core](https://github.com/ssiergl/lgal-core#web-ui)
  (`components/lgal_core/www/ui/`): header, menu and languages, the pages for settings and maintenance, and the
  engineering area. They work as in the
  [Doser](https://github.com/ssiergl/lgal-doser/blob/main/docs/technical.md#web-ui-m5).
- The **pages of the meter** are in `components/webui/www/`. `app.js` hands them to the frame, `lib/data.js` adds the
  readings to the data it loads, and `lib/texts.js` replaces the texts of the core that say more on the meter, e.g.
  that nothing is measured without the 12–24 V supply.

Both are packed into the firmware, so UI and API always match. There is no Node build, `idf.py build` is enough. The
look comes from `brand/web/`, and `style.css` only has what is the meter's own.

| Topic | Behaviour |
|---|---|
| View | **Simple** or **Pro**, stored per browser. Pro adds the details, here and on the pages of the core |
| Probe | The page of the meter: pH and temperature in large, each with its state (7.1, 7.5) and its limits (7.4) and, if something is wrong, with what to do about it. A small curve of the last 24 hours leads to the history. Pro: the temperature that the EZO works with and where it comes from, the firmware of the EZO, the resistance of the PT-1000. Below them the condition of the probe (7.3) with what that means and what to do, the date of its last calibration and of the next one. Pro: slope and offset, with an EZO EC the cell constant, and the last calibrations with their solutions and slopes. All that is set for the probe is here as well: the limits of the values that this device has (7.4), and in the card "Settings" (section 8) the water, the temperature of the sensor or a fixed one and, with an EZO pH, the reminder |
| Calibrating | In a dialog over the page, one step after the other (7.2). **Start:** the water, stored as the setting, and what is needed for it. **Each point:** what to do with the probe, its reading, how still it stands, the value on the bottle, for pH also the temperature that it is for, and, without a sensor, the temperature of the solution. **End:** the rating, with a doubtful, aging or worn probe also the way back to the old calibration. The meter keeps count: when the dialog is closed or the page is loaded again, the calibration goes on, and the page leads back to it, in another browser as well. Pro: one to three solutions, the cell constant of an EZO EC, slope and offset, deleting the calibration |
| History | The values of the last 24 hours, of 7 or 30 days or of a period of whole days (7.4): one chart for each, with its mean, the range from the lowest to the highest value and its limits, a dot where the probe was calibrated, and the same as a table. Pointing at or tapping one chart shows the values of that moment in all of them. Pro: the events, all or one kind, and the export as CSV |
| Adjusting | The card of the temperature has a dialog for it (7.5): what the meter shows, and a field for what the reference thermometer shows. Pro: a second point, and by how much the temperature is adjusted |
| Settings | Only what belongs to the whole device: the cards of the core. In the Doser it is the same, there each pump head has its settings on its own page |
| LGAL Meter EC | It shows the salinity in PSU and the conductivity below it, in fresh water (`water`, section 8) only the conductivity |
| LGAL Meter Temp | It only shows the temperature with its limits, there is nothing else to set |
| Live values | Over the WebSocket (section 8). Without this connection the page asks every 2 s |

### Mock server (without a device)

`tools/mock/meter.py` plays the meter on the computer, for trying out the web UI and for its tests. It only needs
Python:

```bash
python3 tools/mock/meter.py
```

Then open `http://localhost:8767/`, password `test-admin-pw`, engineering key `test-eng-key`. The pages come straight
from their folders, after a change a reload is enough. Water, probe and temperature are made up. A calibration follows
the rules of the firmware, only faster: a reading stands still after 3 s.

`http://localhost:8767/mock/display` is the front of the device: the display (7.6), the light and the two buttons, held
with the mouse or the keys ← and →. The pictures are drawn by the code of the firmware, which the mock builds for the
computer the first time. That needs a C++ compiler and LVGL, which a build of the firmware puts into
`managed_components/`. Beside it stands what can be tried out: a missing sensor, a worn probe, a low supply.

The environment sets which of the three devices the mock is and the state it starts in:

```bash
MOCK_KIND=ec MOCK_TEMPERATURE=no_sensor python3 tools/mock/meter.py
```

The file lists these variables, the
[mock of the core](https://github.com/ssiergl/lgal-core#pages-without-a-device) those of every device. With
`MOCK_DEMO=1` it plays a clean device for the pictures of the guides, `tests/e2e/screenshots.config.js` takes them.

## 10. Shared base: `lgal-core`

[lgal-core](https://github.com/ssiergl/lgal-core) is a repository of its own and included as the Git submodule
`components/lgal_core`, as in the Doser. The same goes for `brand/`
([lgal-brand](https://github.com/ssiergl/lgal-brand)).

**What belongs where (decided):**

| Place | What | Examples |
|---|---|---|
| Core | what every device needs, whatever its job | start with emergency mode, network, web server, updates, MQTT, clock module, time zones, supply voltage, light, button, pins of the base (6.1), frame of the web UI with its design, languages and settings, tools, build settings, steps of the CI and the release |
| Core, optional | what only some devices have, but in the same way. In a folder of its own in the core; a device switches it on with one line in its `CMakeLists.txt`, the others do not even build it | display with brightness and its card in the web UI, front buttons and basic pictures (`lgal_display`) |
| Device | what makes the device. Not in the core, not even as an option | EZO, PT-1000, measuring, calibrating, limits, history, pictures with readings; in the Doser pumps, dosing and schedules |

Every device uses all that the core has, so MQTT with Home Assistant as well. Only the optional parts are a matter of
choice.

Parts move into the core only when a device really needs them there. Later perhaps: a KiCad library of the base.

## 11. Working with the Doser (later)

- The Doser can use the pH value as a condition, e.g. suspend kalkwasser or an alkalinity dose above a limit.
- The Doser checks the condition. If the value is missing or invalid, an adjustable rule applies (dose and
  warn, or suspend).
- The meter stays a pure measuring device and controls nothing itself.

## 12. Project structure and building

```
lgal_meter/
├─ CMakeLists.txt         default board; the core does the rest (cmake/device.cmake there)
├─ boards/                model name and pin header per board ID, e.g. m1v1
├─ variants/              configuration per module variant (flash size)
├─ partitions*.csv        partition table per flash size (can only be changed over USB)
├─ components/
│  ├─ lgal_core/          submodule lgal-core
│  ├─ meter_hal/          pins per board, drivers: ADS1115, PT-1000, EZO
│  ├─ meter_app/          pH, conductivity, temperature, calibrating, settings, limits, alarms, history, REST, MQTT
│  ├─ meter_display/      pictures of the display with readings, their texts in lang/
│  └─ webui/              web UI: pages of the meter for the frame of the core
├─ brand/                 submodule lgal-brand: logo and shared web design
├─ main/                  start of the firmware: the steps of the core, those of the meter in between
├─ tools/                 provisioning, update upload, release build: they start the tools of the core;
│                         mock/ (the meter without a device)
├─ hardware/              KiCad, enclosure
├─ .github/workflows/     CI and release: they put the steps of the core together
├─ tests/                 host/ (tests without a device, chips and EZO are simulated), fuzz/, lint/ (cppcheck),
│                         tools/ (mock and firmware), display/ (its pictures), e2e/ (web UI in the browser)
└─ docs/
```

Framework: **ESP-IDF v6.1.1**, C++, FreeRTOS. Installing it is described in the
[technical documentation of the Doser](https://github.com/ssiergl/lgal-doser/blob/main/docs/technical.md#toolchain).

This repository with its two submodules (in an existing checkout: `git submodule update --init`):

```bash
git clone --recursive https://github.com/ssiergl/lgal-meter.git
```

Build, in a shell with the ESP-IDF environment (`source ~/esp/esp-idf-v6.1.1/export.sh`):

```bash
idf.py build
```

The settings of ESP-IDF come from three files, what comes later wins: those of all LGAL devices
(`components/lgal_core/sdkconfig.defaults`), those of the meter (`sdkconfig.defaults`) and those of the module variant.
`components/lgal_core/cmake/device.cmake` puts them together. After changes to them, `sdkconfig` must be regenerated
(`rm sdkconfig && idf.py build`).

- **Board:** `idf.py -DBOARD=m1v1 build`, `m1v1` is also the default. The ID reads m = meter, first board,
  v = circuit board version. A board consists of `boards/<id>.cmake` (model name, pin header) and
  `components/meter_hal/include/meter/boards/<id>.h` (pins, supply thresholds). `meter/pins.h` lists the names a board
  header needs and refuses a GPIO that is used twice or belongs to the module. Every image carries its board ID, a
  device takes only updates for its own board.
- **Module variant:** they differ only in the flash size and thus in the partition table. Another variant builds into
  its own directory: `idf.py -B build-N8R8 -DVARIANT=N8R8 build`.

  | Variant | Flash | Partition table | App slots | Storage (history) |
  |---|---|---|---|---|
  | `N16R8` (default) | 16 MB | `partitions.csv` | 2 × 5 MB | 5.75 MB |
  | `N8R8` | 8 MB | `partitions_8mb.csv` | 2 × 3 MB | 1.75 MB |

- **First start-up:** flash over USB, then give the device its secret and its variant (6.9) with
  `tools/provision.py --kind`, see the [build guide](build-guide.md#5-flashing-and-provisioning-the-firmware).
  `--board-rev 1.1` also stores the revision of the circuit board (1.0 without it). `tools/ap_password.py` computes the
  values of the rating plate again from the MAC address.
- **Update over the network:** `python3 tools/ota_upload.py lgal-meter-ph-xxxx.local --key` asks for an API key that may
  do everything (`--password`: for the admin password) and installs the last build of the folder `build/`; another
  image: `--bin`.
- **Release:** `tools/release.sh` builds every board in every variant into `dist/`: the image for updates
  (`lgal_meter-<version>-<board>-<variant>.bin`), one with bootloader and partition table for the first USB flash
  (`…-full.bin`), the SBOM of each build and the update manifest `manifest.json`. On GitHub
  `.github/workflows/release.yml` does it for a tag `v<version>` that matches `version.txt`, and publishes only when
  the whole CI passed. When only publishing fails, "Re-run failed jobs" goes on where it stopped. Tags with a
  pre-release part (`v0.1.0-rc.1`) go to the beta channel. It works as in the
  [Doser](https://github.com/ssiergl/lgal-doser/blob/main/docs/technical.md#release).
- **Licenses of other software:** `tools/third_party_notices.py` writes
  [THIRD-PARTY-NOTICES.txt](../THIRD-PARTY-NOTICES.txt) from the license files of ESP-IDF and the components. Run it
  after an update of ESP-IDF or of a component; it stops at a component whose license it does not know.
- **Checks**, also run by the CI:

  | Check | Command | |
  |---|---|---|
  | Host tests | `tests/host/run.sh` | They only need a C++ compiler. With `SAN=1` they run under AddressSanitizer and UndefinedBehaviorSanitizer |
  | Fuzzer | `tests/fuzz/run.sh [rounds] [seed]` | The parsers that see input from outside the device |
  | Static analysis | `tests/lint/cppcheck.sh` | Needs cppcheck |
  | Image size | `python3 components/lgal_core/tools/check_image_size.py <build directory>` | The image fills at most 85 % of its OTA slot |
  | Mock and firmware | `python3 -m pytest tests/tools` | Addresses, names, error codes and the access of API keys are the same in the mock and in the sources of the firmware. The browser tests only see the mock |
  | Display | `python3 -m pytest tests/display` | Where the two buttons lead, and that every text has its place in every language. The pictures are those of the firmware, on the computer (section 9, mock server). Needs a C++ compiler and a build of the firmware, which loads LVGL |
  | Web UI in the browser | `npx --prefix components/lgal_core/tests/e2e playwright test -c tests/e2e` | The pages of the meter in Chromium, WebKit (Safari, iPhone) and Firefox: what they show and do, accessibility, the size of a phone. How to install Playwright is in `components/lgal_core/tests/e2e/config.js` |
  | Translations | `python3 components/lgal_core/tools/check_translations.py` | Every language of the web UI and of the display has all texts |
  | ESLint | see `components/lgal_core/tests/lint/eslint.config.js`, for `components/webui/www`, `brand/web` and `tests/e2e` | Wrong names and other mistakes in the JavaScript |

  The core tests its own parts in its repository, its pages as well. The CI runs in Debian containers; its steps and
  those of the release are building blocks that the core has for all LGAL devices
  (`components/lgal_core/.github/actions/`).

## 13. Milestones

| Phase | Content | Result |
|---|---|---|
| **0 – First board** | schematic and layout `m1v1` with base, EZO channel and temperature channel, soldered by hand. In parallel: EZO driver at the devkit with a carrier board | assembled board, EZO driver runs |
| **1 – `lgal-core`** | done, see 10 | core as a repository of its own |
| **2 – Start-up** | base first, then the EZO channel: measure the isolated voltage, check the isolation (no continuity between GND and GND_ISO, not even with the PT-1000 plugged in), then plug in the EZO. Temperature first with fixed resistors, then with the PT-1000 against a reference thermometer. Measure in the tank with lab probe, then industrial probe, with running pumps and heater | noise, stability, calibration and temperature adjustment checked |
| **3 – Firmware** | measuring, calibration wizard, REST, MQTT, web UI, display. Written and tested on the computer (7 to 9), not on the device yet | measuring and calibrating through web UI and display, values and alarms in Home Assistant over MQTT |
| **4 – Home Assistant** | done, see 8 | the meter in the integration |
| **5 – Enclosure and board revision** | corrections from phase 2 in a new board version | finished device |
| **6 – Long-term test** | weeks in operation, comparison with a reference measurement, network and power failures | release |

## 14. Open decisions

1. **Place of the industrial probe:** sump, pipe (with a low point) or outlet of a calcium reactor?

## License

GPL-3.0-or-later, see [LICENSE](../LICENSE); hardware CC BY-NC-SA 4.0, see
[LICENSE-hardware.md](../LICENSE-hardware.md).
