<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# LGAL Meter – build guide

*English · [Deutsch](de/nachbau.md)*

This guide describes how to build the meter yourself: parts, electrical safety, soldering, assembly
and test. It is meant for makers who can solder and measure with a multimeter. All parts to solder
are through-hole.

> **Status:** circuit board v1.0 (12/2026) and the enclosure are designed, but nobody has built them
> yet, and the firmware is not complete. Until then this guide is a plan: expect changes. KiCad project,
> bill of materials, Gerber files and enclosure (OpenSCAD source and STL files) are in
> [`hardware/`](../hardware/).

> **Wrong readings can harm animals.** Test a self-built device against an independent measurement
> first (section [Test run](#8-test-run-against-a-reference)). Building and operating it is at your
> own risk, see [Safety and liability](../README.md#safety-and-liability).

## Contents

1. [Parts list](#1-parts-list)
2. [Tools](#2-tools)
3. [Electrical safety](#3-electrical-safety)
4. [Building and checking the board](#4-building-and-checking-the-board)
5. [Flashing and provisioning the firmware](#5-flashing-and-provisioning-the-firmware)
6. [Assembly](#6-assembly)
7. [Start-up and test](#7-start-up-and-test)
8. [Test run against a reference](#8-test-run-against-a-reference)

## 1. Parts list

Quantities for one device. The example part numbers show the type; equivalent parts from other
makers fit as well.

### Circuit board

The board is the same for all three devices. The bill of materials lists all parts with references,
values, footprints and example part numbers:

| Version | Parts | Bill of materials | Gerber and drill files | Enclosure |
|---|---|---|---|---|
| v1.0 (12/2026) | 100, temperature only 77 | [`bom.csv`](../hardware/m1v1/pcb/v1.0/bom.csv) | [`gerber/`](../hardware/m1v1/pcb/v1.0/gerber/) | [`enclosure/v1.0/`](../hardware/m1v1/enclosure/v1.0/) |

**Measure before you have the board made:** pin spacing, pin order and size of the ADS1115 module.
Buy the module first.

Parts that are easy to get wrong:

- **SMA sockets (J101, J201):** the long type, e.g. Ziisor SMA-KWE-20. The short SMA-KWE fits the
  board but only reaches about 3 mm out of the enclosure, too little to screw a plug on. No RP-SMA:
  its centre contact is the other way round. The maker does not guarantee an insulation value, so
  check the pH channel with buffers during start-up.
- **5 V regulator (U2):** R-78E5.0-1.0. The R-7850-10 is no replacement, it only takes 18 V.
- **Reference resistor (R203):** 1.00 kΩ, 0.1 %. Do not mix it up with the 1 % resistors.
- **DC/DC module (PS101):** check the pin order in its data sheet: 1 −in, 2 +in, 3 −out, 4 +out.
- **Socket strips:** ordinary ones for square pins, all **7 mm** high. Many are 8.5 mm high: on those the
  network socket sits too far to the front for its opening in the enclosure. The square pins of the
  modules do not fit into precision strips with round contacts.

### Modules and device parts

| Item | Qty | Part | Type / example | Note |
|---|---|---|---|---|
| 1 | 1 | Circuit board LGAL Meter v1.0 | with the parts from its bill of materials | see [above](#circuit-board) |
| 2 | 1 | ESP32-S3 board (U1) | Waveshare ESP32-S3-DEV-KIT-N16R8 | 16 MB flash, 8 MB PSRAM |
| 3 | 1 | EZO circuit (U103) | Atlas Scientific EZO pH or EZO EC | not for temperature only; must be in UART mode, as delivered |
| 4 | 1 | ADS1115 module (U201) | 10 pins: VDD, GND, SCL, SDA, ADDR, ALRT, A0–A3, about 28.3 × 18 mm, e.g. BerryBase ADS1115 | modules with another pin order do not fit |
| 5 | 1 | Ethernet module W5500 | USR-ES1 (e.g. Joy-IT SBC-USR-ES1) | row spacing 20.32 mm, as in the LGAL Doser |
| 6 | 1 | Clock module DS3231 with AT24C32 EEPROM | ZS-042 type (about 38 × 22 mm) | with a cable to J5: JST-XH 4-pin plug to 2.54 mm sockets, **wired by the labels**: J5 has 3.3 V, SDA, SCL, GND |
| 7 | 1 | Backup battery for the clock module | LIR2032 (3.6 V, rechargeable) | a CR2032 **only after removing the charging diode** on the module, see [safety](#3-electrical-safety) |
| 8 | 1 | Display | Waveshare 3.5inch Capacitive Touch LCD (ST7796S), no. 29318 | with cable, see [cables to the lid](#cables-to-the-lid) |
| 9 | 2 | Front button | 12 mm push button, momentary, normally open, plastic, M12 thread, head about 17.5 mm, e.g. type PBS-33B | plastic because of the salt water; must not latch |
| 10 | 1 | RGB light, common anode, with plug | Mentor 2660.8302 | needs a 2 × 2 extension (2.54 mm, socket to pins, about 10 cm) |
| 11 | 1 | Temperature probe | PT-1000 with SMA plug | or with bare wires at the terminal J202, never both |
| 12 | 1 | Probe | pH or conductivity probe | SMA; a probe with BNC needs an adapter |
| 13 | 1 | Power supply 12–24 V DC, safety extra-low voltage (SELV) | the one of the LGAL Doser fits | barrel plug 5.5 × 2.1 mm, centre positive |
| 14 | 1 | Enclosure | STL files in [`hardware/m1v1/enclosure/`](../hardware/m1v1/enclosure/) | screws, heat-set inserts, foam tape and DIN rail clip: see the [enclosure README](../hardware/m1v1/enclosure/README.md#print-and-parts) |
| 15 | 1 | Sticker for the rating plate | up to 30 × 60 mm | device password and setup Wi-Fi name |

### Temperature only

An LGAL Meter Temp has no EZO, and these parts are left out: R101–R105, C101–C107, L101, Q101, U101, U102,
U104, PS101, J101, the socket strips of U103 and the IC sockets of U101 and U104. **R106 stays fitted**,
it keeps the input GPIO 5 at a fixed level. The enclosure is the same; a small second cover
(`cover_probe`) closes the PROBE opening. A temperature device can be extended later by soldering in the
missing parts, taking this cover out and [storing the new variant](#5-flashing-and-provisioning-the-firmware).

### Example: article numbers at Reichelt

Prices in the shop on 26 and 27 December 2026, with German VAT, without shipping. Buy a few spares of the
small parts.

| Reference | Qty | Article number | Total € |
|---|---|---|---|
| R201 | 1 | `METALL 100` | 0.09 |
| R9, R10, R101, R105 | 4 | `METALL 470` | 0.28 |
| R8, R14, R204–R207 | 6 | `METALL 1,00K` | 0.48 |
| R5–R7, R11, R12, R102, R106 | 7 | `METALL 4,70K` | 0.70 |
| R202 | 1 | `METALL 6,80K` | 0.07 |
| R3, R4, R13, R15–R17, R103, R104 | 8 | `METALL 10,0K` | 0.56 |
| R1, R2 | 2 | `METALL 100K` | 0.18 |
| R203 | 1 | `MPR 1,00K` | 0.28 |
| C1 | 1 | `RAD FR 100/63` | 0.29 |
| C2, C3, C101–C104, C201 | 7 | `FR-A 10U 50` | 1.05 |
| C4–C8, C10, C12, C13, C105–C107, C202, C205 | 13 | `X7R-5 100N` | 0.65 |
| L101 | 1 | `L-07HCP 10µ` | 0.60 |
| D1 | 1 | `ZD 12` | 0.05 |
| D2 | 1 | `P6KE 30A` | 0.21 |
| D3 | 1 | `1N 5819` | 0.05 |
| D201–D204 | 4 | `1N 4148` | 0.08 |
| Q1 | 1 | `IRF 4905` | 1.12 |
| Q2–Q4 | 3 | `BC 547B` | 0.18 |
| Q5, Q101 | 2 | `BC 327-40` | 0.16 |
| U3 | 1 | `R-78E33-05` | 3.55 |
| U101, U104 | 2 | `H11L1M` | 1.08 |
| U101, U104 (IC socket) | 2 | `GS 6P` | 0.32 |
| U102 | 1 | `LP 2950 ACZ3,3` | 0.39 |
| PS101 | 1 | `CRE1S0505SC` | 3.15 |
| F1 (holder) | 1 | `LITT 56000001009` | 0.86 |
| SW1 | 1 | `TASTER 3FTH9` | 2.20 |
| J4 | 1 | `MPE 087-2-004` | 0.11 |
| J5, J6 | 2 | `JST XH4P ST` | 0.40 |
| J9, J10 | 2 | `JST XH2P ST` | 0.34 |
| J202 | 1 | `MSTBA 2-G 5,08` | 0.60 |
| J202 (plug) | 1 | `MSTB 2-ST 5,08` | 1.40 |
| U1, J2, J3 (1 × 6) | 4 | `BL 1X06G7 2,54` | 1.72 |
| U1 (1 × 8) | 4 | `BL 1X08G7 2,54` | 2.28 |
| U201 (1 × 10) | 1 | `BL 1X10G7 2,54` | 0.71 |
| plug for J5 | 1 | `JST XH4P BU` | 0.07 |
| plugs for J9, J10 | 2 | `JST XH2P BU` | 0.10 |
| contacts for all plugs, also J7, AWG 30–26 | 23 | `JST XH2 CKS` | 0.92 |
| RGB light | 1 | `MEN 2660.8302` | 5.90 |
| USR-ES1 | 1 | `DEBO SPI RJ45` | 12.30 |
| | | **Total** | **45.48** |

Temperature only: 38.73 €.

Not in this list, from other shops:

| Reference | Qty | Part | Example source |
|---|---|---|---|
| U2 | 1 | Recom R-78E5.0-1.0 | Mouser, DigiKey |
| J101, J201 | 2 | Ziisor SMA-KWE-20 | LCSC C2987685 |
| F1 | 1 | Littelfuse 37211000411 (TR5, 1 A slow-blow), plus a spare | DigiKey, TME |
| C203, C204 | 2 | WIMA MKS2C031001A00KSSD | Bürklin, DigiKey |
| J1 | 1 | barrel jack 5.5 × 2.1 mm, type DC-005 | LCSC |
| J7 | 1 | JST-XH header 15-pin, B15B-XH-A(LF)(SN) | LCSC C158020 |
| plug for J7 | 1 | JST-XH housing 15-pin, XHP-15 | LCSC C157885 |
| U103 | 2 | socket strip 1 × 3, 2.54 mm, 7 mm high | any, or a 1 × 7 cut through its middle contact |
| front buttons | 2 | 12 mm push button, type PBS-33B, momentary | any |
| U201 | 1 | [ADS1115 module](https://www.berrybase.de/ads1115-4-kanal-16-bit-ad-wandler-breakout-board) | BerryBase |
| display | 1 | [Waveshare 29318](https://www.waveshare.com/3.5inch-capacitive-touch-lcd.htm) | Waveshare, [Eckstein](https://eckstein-shop.de/waveshare-3-5inch-capacitive-touch-lcd-lcd-display-unit-320x480-29318), BerryBase |

Pin assignment and circuit: [CLAUDE.md](../CLAUDE.md).

## 2. Tools

- Soldering station, solder, desoldering braid
- Flux remover or isopropyl alcohol and a brush, for the EZO channel
- Multimeter (voltage, continuity, resistance)
- Socket for the nuts of the front buttons (14 or 15 mm, measure the nut; at most 21 mm outside), soldering
  iron tip for heat-set inserts
- Crimping tool for JST-XH, or ready-made JST-XH cables with loose ends to solder on
- Buffers pH 7 and pH 4 (pH meter) or a conductivity standard (EC meter), a reference thermometer
- 3D printer for the enclosure

## 3. Electrical safety

The meter itself only works with **12–24 V DC**. The danger lies in the combination of power supply,
water and salt:

- **Power supply:** use only a finished, certified power supply with CE marking and safety
  extra-low voltage (SELV), short-circuit and overload proof. Never build or open the mains side
  (230 V) yourself.
- **The isolation of the EZO channel protects the measurement, not people.** It is no protective
  separation from mains voltage.
- **Fusing:** the board has a fuse in the input (F1, 1 A slow-blow, TR5). Replace it only with the
  same value, never bridge it.
- **Residual current device:** plug the power supply into a socket protected by an RCD (30 mA) –
  required at an aquarium for all devices anyway.
- **Water:** the enclosure is not splash-proof. Place device and power supply above the water level
  and out of splash water, lay cables with a drip loop, mind salt creep.
- **Backup battery:** many DS3231 modules charge the battery through a diode and are meant for a
  rechargeable LIR2032. A non-rechargeable **CR2032 may only be used without this charging
  diode**, otherwise it can leak or burst.
- **Measure first, then fit:** see the next section.

## 4. Building and checking the board

1. Assemble the board according to the [bill of materials](../hardware/m1v1/pcb/v1.0/bom.csv); the
   references are printed on the board. Start with the flat parts. Mind the polarity of the
   electrolytic capacitors and the cathode of the diodes. Of the optocouplers U101 and U104 solder in
   only the IC sockets, with the notch as in the print: the two notches face each other. Push Q1 down
   as far as it goes (at most 18.8 mm high) and cut its leads to at most 2 mm. Do **not** plug in any
   module or optocoupler yet.
2. **Clean the EZO channel:** remove all flux from the isolated side and from the isolation gap.
   Residues create leakage paths and falsify the pH measurement.
3. **Visual check:** solder bridges, cold joints, polarity of the parts.
4. **Measure without power:** no short between the 12–24 V input and GND, 5 V and GND, 3.3 V and
   GND, VCC_ISO and GND_ISO. **No continuity between GND and GND_ISO.**
5. **First power without modules:** apply 12 V (ideally from a lab supply with current limit) and
   measure at the empty sockets: 5 V between 5V and GND of the ESP board (a little less because of
   D3), 3.3 V between VDD and GND of the ADS1115 module. Then 3.3 V between the test points VCC_ISO
   and GND_ISO.
6. Disconnect the power again.

### Cables to the lid

Display and front buttons each have their own JST-XH connector on the board. Left and right are meant as seen
from the front. Pin 1 is at the corner that is marked in the print, at J7 that is the right end.

**Display and touch (J7, 15-pin):** the display comes with a cable for its 15-pin GH1.25 socket. Cut off the
other end and crimp JST-XH contacts onto all 15 wires. Each wire goes to the same pin number as on the display:

| Pin of J7 and display | Signal |
|---|---|
| 1 | VCC, 3.3 V |
| 2 | 3V3, not used |
| 3 | GND |
| 4 | MISO |
| 5 | MOSI |
| 6 | SCLK |
| 7 | SD_CS, not used |
| 8 | LCD_CS |
| 9 | LCD_DC |
| 10 | LCD_RST |
| 11 | LCD_BL |
| 12 | TP_SDA |
| 13 | TP_SCL |
| 14 | TP_INT |
| 15 | TP_RST |

The board does not use the pins 2 and 7. Their wires go into the plug all the same, so that no end is loose:
pin 2 carries voltage.

**Front buttons (J9 left, J10 right, 2-pin):** solder two thin wires (0.14 mm², AWG 26) of about 15 cm to the
lugs of each button (quickly, at most 3 s each, the housing is plastic) and crimp a 2-pin plug onto the other
end. The buttons have no polarity.

Before plugging in, check with the multimeter that 3.3 V and GND of the display are not swapped.

## 5. Flashing and provisioning the firmware

The first firmware is flashed over USB **before the ESP board is plugged in**. After that all updates run over
the network. It needs the ESP-IDF environment, see the
[technical documentation](technical.md#12-project-structure-and-building).

Every device needs its own secret, from which it derives the device password and the engineering key. There are
two ways:

**A – with your own manufacturer master (recommended if you build several devices):**

1. Once, create a file `factory.secret` with a long random line in the project folder and keep it safe. A master
   that you already use for other LGAL devices works too: copy the file.

   ```bash
   (umask 077; python3 -c "import secrets; print(secrets.token_hex(32))" > factory.secret)
   ```

   `umask 077` keeps it readable for yourself only.

2. Flash the firmware – from a [release](https://github.com/ssiergl/lgal-meter/releases) the complete file matching the
   ESP board (N16R8):

   ```bash
   python -m esptool --chip esp32s3 write-flash 0x0 lgal_meter-0.1.0-m1v1-N16R8-full.bin
   ```

   or built yourself with `idf.py -p /dev/cu.usbmodem* flash`.

3. Provision. This writes the device secret, stores which of the three devices it is, and shows the values for the
   rating plate. `--kind` is `ph`, `ec` or `temp`:

   ```bash
   python3 tools/provision.py -p /dev/cu.usbmodem* --kind ph
   ```

   The values can be computed again from the MAC address at any time (`tools/ap_password.py <MAC> --engineering`).

**To make another device of it later**, such as an LGAL Meter EC instead of pH, run step 3 again with the other
`--kind`. Nothing has to be flashed. The settings stay, with the same `factory.secret` the passwords too. Only the host
name changes.

**B – without a master (single device):** at the first start the device creates a random secret itself and shows
**device password and engineering key exactly once** on the serial console. So that this output is not lost, the
board must not start right after flashing, but only when the monitor is open. Flash without a restart, from a release:

```bash
python -m esptool --chip esp32s3 --after no-reset write-flash 0x0 lgal_meter-0.1.0-m1v1-N16R8-full.bin
```

or built yourself:

```bash
idf.py build && (cd build && python -m esptool --chip esp32s3 --after no-reset write-flash "@flash_args")
```

Then open the monitor:

```bash
idf.py -p /dev/cu.usbmodem* monitor
```

The monitor restarts the board, the values appear at the first start. Write both down at once: nobody can compute
them again. Provisioning by way A replaces them later.

This way the device does not know which of the three it is. It works with the EZO that it finds, its host name is
`lgal-meter-xxxx`, and it always reports a missing EZO. So an LGAL Meter Temp needs way A.

Afterwards write the device password and the name of the setup Wi-Fi (`LG-Aquatic-Life-Setup-XXXX`) on the
**rating plate**. Keep the engineering key separately; it does not belong on the rating plate.

## 6. Assembly

1. Power off. Plug in the optocouplers, the ESP board, the ADS1115 module, the Ethernet module and the EZO:
   - **Optocouplers (U101, U104) the right way round:** the dot on the chip is pin 1. With the notch of the
     socket at the top, the dot belongs at the top left.
   - **ESP board the right way round:** antenna at the print ANTENNA (right edge), USB sockets at the
     print USB. The other way round, 5 V reach a data pin and can destroy it.
   - ADS1115 and EZO: the names of the pins match the print on the board. Ethernet module: the RJ45
     points to the lower edge.
   - A used EZO that was switched to I²C has to be set back to UART first (Atlas data sheet, "Manual
     switching to UART mode").
2. Enclosure: follow the order in its [README](../hardware/m1v1/enclosure/README.md#print-and-parts).
   The DIN rail clip goes on before the board.
3. Connect clock module (J5), display (J7), front buttons (J9 left, J10 right) and the RGB light (J4, black
   wire at the print BK).
4. Covers: slide the cover of the PT-1000 terminal into the lid from the back as far as it goes; leave it out
   only if the PT-1000 has bare wires. LGAL Meter Temp: the same with the cover of the PROBE opening. They can
   slide out of the open lid: check before closing it.
5. Close the lid. Stick the rating plate onto the back, beside the DIN rail clip: on the rail nobody can
   read the password in passing.
6. Mount the device with about 60 mm of free space below it for plugs and cables. Connect probe (PROBE),
   PT-1000 (TEMP), LAN and the power supply last. PROBE and TEMP have the same socket: mind the labels.

## 7. Start-up and test

1. **Without a PT-1000:** choose a fixed temperature in the web UI (page "Probe", card "Settings"). Otherwise the
   meter reports the missing sensor as a fault, and the light stays yellow.
2. **Temperature:** first with fixed resistors instead of the PT-1000 (1000 Ω = 0 °C, 1100 Ω ≈ 25.7 °C,
   0.1 %), then with the PT-1000 against a reference thermometer. The web UI shows the value, in the
   pro view also the resistance.
3. **Isolation:** with the PT-1000 plugged in there is still no continuity between GND and GND_ISO.
4. **pH or conductivity:** calibrate with fresh buffers or standards, the page "Probe" of the web UI leads through it
   ([user guide](user-guide.md#7-calibrating)). Then check noise and drift for a few hours.
5. **Display and buttons:** after about 3 seconds with the logo the display shows the readings. The picture must be
   upright and its colours right, and each button does what the display shows above it.
6. **LAN, Wi-Fi, clock:** as in the LGAL Doser.

## 8. Test run against a reference

1. Probe in the tank, pumps and heaters running. Switch them off and on one by one: the reading must
   not jump.
2. Compare with an independent measurement for at least a week.
3. Simulate a power cut and check that time and calibration are kept.
4. Only then use the values for alarms or for other devices.

Please report problems with the build as an issue; security vulnerabilities not publicly, but as
described in [SECURITY.md](../SECURITY.md).
