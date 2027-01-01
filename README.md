<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

<p align="center"><a href="https://github.com/ssiergl/lgal-brand"><img src="https://raw.githubusercontent.com/ssiergl/lgal-brand/main/logo/lgal-plaque.svg" width="200" alt="LG Aquatic Life"></a></p>

# LGAL Meter

*English · [Deutsch](README.de.md)*

[![CI](https://github.com/ssiergl/lgal-meter/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/ssiergl/lgal-meter/actions/workflows/ci.yml)
[![Beta](https://img.shields.io/github/v/release/ssiergl/lgal-meter?include_prereleases&sort=semver&label=beta)](https://github.com/ssiergl/lgal-meter/releases)
[![License](https://img.shields.io/badge/license-GPL--3.0%20%7C%20CC%20BY--NC--SA%204.0-blue)](#license)
[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v6.1.1-E7352C)](https://github.com/espressif/esp-idf/releases/tag/v6.1.1)

Open measuring device for reef aquariums by **LG Aquatic Life**. It measures around the clock and
reports to its web UI, to Home Assistant and later to the
[LGAL Doser](https://github.com/ssiergl/lgal-doser). One circuit board makes three devices:

- **LGAL Meter pH:** pH and temperature, with an Atlas Scientific EZO pH
- **LGAL Meter EC:** conductivity / salinity and temperature, with an EZO EC
- **LGAL Meter Temp:** temperature only, without an EZO and with fewer parts

<p align="center"><img src="hardware/m1v1/enclosure/v1.0/enclosure_v1.0.png" width="70%" alt="Enclosure of the LGAL Meter with the lid off"></p>

<h3 align="center">Dashboard – Desktop</h3>
<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/en/probe-dark.png">
    <img src="docs/images/en/probe-light.png" width="90%" alt="Web UI with pH, temperature and the condition of the probe">
  </picture>
</p>

<h3 align="center">Dashboard – Mobile</h3>
<p align="center"><img src="docs/images/en/probe-phone.png" width="300" alt="The same page on a phone"></p>

<h3 align="center">Display – at the device</h3>
<p align="center"><img src="docs/images/en/display-front.png" width="420" alt="Front of the device: display with pH, temperature and the curve of the last 24 hours, two buttons and the status light"></p>

> **Important:** This is a design. Circuit board and enclosure are drawn but not built, and the
> firmware has not run on a device yet. Read the [project status](#project-status) before you buy parts.

## Features

- **pH or conductivity:** Atlas Scientific EZO pH or EZO EC on a galvanically isolated channel, so
  that pumps and heaters in the water do not disturb the measurement. For a lab probe (SMA, or BNC
  with an adapter) or an industrial probe with built-in PT-1000.
- **Temperature** from a PT-1000 for temperature compensation and display.
- **Calibrating step by step,** in the browser or at the device: it waits until the value stands still, refuses the
  wrong solution and tells how good the probe is and when it is due again.
- **Limits and history:** an alarm when a value is too low or too high, the readings of the last 90 days as charts.
- **Web UI** right on the device, no cloud and no app: **simple** and **pro** view, dark and light theme, in English,
  German, French, Spanish, Italian, Dutch, Polish, Turkish and Chinese (all but English and German
  machine-translated).
- **3.5" display** with value, temperature, 24-hour chart and calibration guide, in the same languages; two buttons.
- **Networked:** LAN as the main connection, Wi-Fi as fallback, time via NTP with a clock module as
  fallback.
- **Home Assistant:** over MQTT, or without a broker with the integration
  [lgal-ha](https://github.com/ssiergl/lgal-ha).
- **Updates over the network** with automatic rollback, on the shared firmware base
  [lgal-core](https://github.com/ssiergl/lgal-core).
- **12–24 V supply**, works with the power supply of the LGAL Doser.
- **Made to be built at home:** only through-hole parts to solder, suitable for beginners.

## Hardware at a glance

| Assembly | Part |
|---|---|
| Controller | Waveshare ESP32-S3-DEV-KIT-N16R8 |
| Probe | Atlas Scientific EZO pH or EZO EC, isolated on the board |
| Temperature | PT-1000 on an ADS1115 module |
| Network | USR-ES1 (W5500) for LAN, Wi-Fi in the ESP32-S3 |
| Clock | DS3231 with backup battery |
| Controls | 3.5" IPS display, two front buttons, RGB status light, setup button |
| Supply | 12–24 V external |
| Enclosure | 3D-printed, for a DIN rail, all sockets on the underside |

Pin assignment and circuit: [CLAUDE.md](CLAUDE.md).

## Documentation

| Document | For |
|---|---|
| [User guide](docs/user-guide.md) | owners: setup, calibrating, daily use, troubleshooting |
| [Build guide](docs/build-guide.md) | makers: parts list, electrical safety, soldering, assembly and test |
| [Technical documentation](docs/technical.md) | developers: design of circuit and firmware, API, MQTT, decisions |
| [Changelog](CHANGELOG.md) | what changed from version to version |
| [Security](SECURITY.md) | reporting vulnerabilities privately |

German versions of the README and the guides are in [README.de.md](README.de.md) and
[docs/de/](docs/de/).

## Project status

Circuit board v1.0 (12/2026) and its enclosure are designed. The electrical and design rule checks
of KiCad report no errors, but nothing has been built or tested.

The firmware has its base: LAN with Wi-Fi as fallback, setup Wi-Fi with a wizard, sign-in, maintenance
page, updates over the network, time via NTP with the clock module, supply voltage, status light and
button. It measures pH or conductivity and the temperature, leads through calibrating, shows the readings
on its display, in its web UI and in Home Assistant over MQTT, keeps a history of them and gives an alarm when a
value is beyond its limits. It builds and passes its tests, but has not run on a device. The
[release candidates](https://github.com/ssiergl/lgal-meter/releases) are for trying it on the board; 0.1.0 comes after
that.

You can try the web UI and the display in the browser without a device:

```bash
python3 tools/mock/meter.py
```

Then open `http://localhost:8767/`, password `test-admin-pw`; the front of the device with its display is at
`http://localhost:8767/mock/display`. More in the
[technical documentation](docs/technical.md#mock-server-without-a-device).

## Repository

```
components/   firmware (ESP-IDF components) and web UI; lgal_core/ is the shared core (submodule lgal-core)
brand/        logo and shared web design (submodule lgal-brand)
main/         firmware start-up
tools/        provisioning, update upload, release build, device mock
tests/        host tests, checks of the firmware sources, browser tests of the web UI
docs/         documentation, German versions in docs/de/
hardware/     enclosure (STL …) and circuit board (schematic, Gerber …), one folder per version
```

## Reporting bugs

Please open an issue with the "Bug report" template, in English or German. Security vulnerabilities
must not be reported publicly; see [SECURITY.md](SECURITY.md).

## Safety and liability

**Wrong readings can harm animals** if you or another device act on them. A probe that has not been
calibrated, has aged or has dried out shows wrong values. Therefore:

- Calibrate regularly and compare with an independent measurement.
- Never let a single reading alone decide about dosing.

The device runs on 12–24 V from an external power supply. Use only a certified power supply with
safety extra-low voltage (SELV), protect the electronics from splash and salt water, and plug
the power supply into a socket protected by a residual current device (RCD).

This project is provided without any warranty (see the licenses). Building and operating it is
at your own risk; the authors are not liable for damage to animals, aquarium, furnishings or
other property.

## License

- Firmware and software: **GPL-3.0-or-later**, see [LICENSE](LICENSE) and
  [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt).
- Hardware (enclosure, schematic, circuit board, Gerber): **CC BY-NC-SA 4.0**, see
  [LICENSE-hardware.md](LICENSE-hardware.md). Commercial use only with written permission.
- Name and logo of LG Aquatic Life: not covered by these licenses, see
  [TRADEMARKS.md](TRADEMARKS.md).

Each source and documentation file names its copyright holder and license in an SPDX header
at the top. Files that cannot hold a comment (KiCad, Gerber, STL, PDF, JSON) follow the list
above.

Copyright © 2026 Lars Greiss / LG Aquatic Life
