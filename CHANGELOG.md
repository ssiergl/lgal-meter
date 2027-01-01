<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Changelog

All notable changes to the LGAL Meter. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), versions follow
[Semantic Versioning](https://semver.org/). The current version is in `version.txt`.

## Unreleased – 0.1.0

First firmware, for circuit board m1v1 v1.0. Tested with host tests, fuzzers, browser tests and the device mock. It has
not run on a device yet.

### Measuring and calibrating

- pH, or conductivity and salinity, from an EZO pH or EZO EC, compensated with the temperature of the
  water. A state says when the EZO is missing or not calibrated or the probe not connected.
- Temperature from the PT-1000, with a state when the sensor is missing, broken or of another type
  (`GET /api/v1/meter/state`). A device without a PT-1000 uses a fixed temperature (`GET/PUT /api/v1/meter/config`).
- Setting for the water of the tank, sea or fresh (`water`): a calibration starts with the solutions for it.
- Calibrating pH step by step, for sea water with pH 7 and 10, for fresh water with 7 and 4. The meter
  waits until the reading stands still, refuses the wrong solution and gives the EZO its old calibration
  back when it is given up or the power fails, also after a factory reset (`GET/POST /api/v1/meter/cal`).
- Calibrating conductivity, with the dry probe and one solution (53 mS/cm for sea water, 1413 µS/cm for
  fresh water) or two.
- Both take the value from the bottle, which is for 25 °C, for pH also 20 °C: the meter works out what the
  solution has at its temperature.
- Condition of the pH probe after calibrating: good, aging or worn. The meter keeps the last 8 calibrations
  with their date (`GET /api/v1/meter/probe`) and tells when the next one is due, after 12 months or another
  time (`remind_months`).
- Adjusting the temperature to a reference thermometer, with one point or in the pro view with two.
- Watchdog for measuring: if the task of the probe or of the temperature hangs for 10 seconds, the meter restarts
  instead of showing its last value for ever.

### Limits and history

- Limits for pH, salinity or conductivity and the temperature: a value that is beyond one for a minute is an alarm,
  with the red light, in the web UI and in Home Assistant. They are off until they are set.
- History: the values of every minute and what has happened, starts and updates of the firmware too, for 90 days. The
  web UI has a page for it with charts of a day, 7 or 30 days or any period, the same as a table, and in the pro view
  the events and the export as CSV. The page of the probe shows the last 24 hours.

### Display

- pH, or salinity or conductivity, the temperature, a curve of the last 24 hours and the state of the meter,
  with two buttons below it. It leads through a calibration, shows an alarm in red, opens the setup Wi-Fi and gives
  the address of the meter. Its brightness and a night mode are in the settings of the web UI, its language is the one
  of the web UI.

### Web UI

- pH, or salinity or conductivity, the temperature and how the probe is, with what to do when something is wrong.
  A simple and a pro view, for computer and phone. Settings and maintenance are those of every LGAL device.
- Calibrating step by step in a dialog: which solutions are needed, how still the reading stands,
  when a value can be stored and how good the probe is afterwards. It goes on after a reload, and the old calibration
  comes back when it is given up. In the pro view with one to three solutions and the cell constant.
- Condition of the probe, with what to do about it and when it was calibrated, in the pro view also
  slope, offset or cell constant and the last calibrations.
- Settings of the probe on its page: water of the tank, temperature from the sensor or a fixed one,
  and after how many months a pH probe has to be calibrated again.
- Live values over the WebSocket (`/api/v1/ws`): the readings and how far a calibration is.
- Nine languages, as on the display: English and German, plus machine-translated French, Spanish, Italian,
  Dutch, Polish, Turkish and Chinese.
- `tools/mock/meter.py` shows the web UI without a device, the front of the device with its display at
  `http://localhost:8767/mock/display`.

### Home Assistant

- Over MQTT the meter announces itself with pH or conductivity and salinity, the temperature,
  the condition of the probe, the last and the next calibration, its alarm and its warning with the reasons,
  its supply voltage and the update of its firmware.

### Device, network and updates

- Firmware base on the shared core [lgal-core](https://github.com/ssiergl/lgal-core): LAN with Wi-Fi as
  fallback, setup Wi-Fi with wizard, sign-in, API keys that only read, also control or may do everything,
  maintenance page, updates over the network, time via NTP with the clock module, supply voltage, status
  light and button. For board m1v1 with 16 MB or 8 MB of flash.
- The name of a device tells which of the three it is: `lgal-meter-ph-xxxx`, `lgal-meter-ec-xxxx` or
  `lgal-meter-temp-xxxx` in the network, "LGAL Meter pH" and so on in the web pages. `tools/provision.py --kind`
  stores it over USB and can change it later, the settings stay. An EZO that belongs to another variant is
  reported and not used, and an LGAL Meter Temp does not miss one.
- Emergency mode: after three crashes in a row, each within 10 minutes after the start, the meter starts
  without the network and goes on measuring; the light blinks red. After an hour it tries the network
  again, at once when the button is held for 3 seconds or after a power cut.
- An update is taken back when the meter does not measure or cannot be reached with it. No update starts
  while somebody calibrates, and no calibration during an update.
- The light pulses magenta during a calibration, as in the Doser.
- Tools as in the Doser: `tools/provision.py` gives a device its secret and prints the values for the
  rating plate, `tools/ap_password.py` computes them again, `tools/ota_upload.py` installs a build over
  the network.

### Hardware and documentation

- Circuit board m1v1 v1.0: KiCad project, bill of materials, schematic PDF, Gerber and drill files.
  Designed, not built.
- Enclosure for board v1.0: OpenSCAD source and STL files. Designed, not printed.
- User guide (`docs/user-guide.md`): setup, calibrating, looking after the probe, limits and history, the display,
  settings, and what to do when something does not work.
- Build guide and technical documentation (design of hardware and firmware), in English and German.
