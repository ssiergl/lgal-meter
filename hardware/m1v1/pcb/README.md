<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: CC-BY-NC-SA-4.0 -->

# m1v1 – circuit board

Circuit board of the LGAL Meter (board ID `m1v1`), the same for pH, conductivity and temperature.

| Version | Folder | Status |
|---|---|---|
| v1.0 (12/2026) | [`v1.0/`](v1.0/) | designed, not built; ERC and DRC without errors |

![Board v1.0 from above](v1.0/m1v1-top.png)

Each version folder holds:

| File | Purpose |
|---|---|
| `m1v1.kicad_pro`, `m1v1.kicad_sch`, `m1v1.kicad_pcb` | KiCad 10 project: schematic and layout for editing |
| `base.kicad_sch`, `iso_ezo.kicad_sch`, `rtd.kicad_sch` | sheets of the schematic: LGAL base, isolated EZO channel, temperature channel |
| `m1v1.kicad_dru` | design rule for the isolation gap around the EZO channel; zones are only filled correctly with this file next to the board |
| `lgal_meter.kicad_sym`, `lgal_meter.pretty/` | project symbol and footprint library (ESP32-S3 socket, EZO socket, ADS1115 socket, Multimec 3F button), registered with project-relative paths in `sym-lib-table` and `fp-lib-table` |
| `bom.csv` | bill of materials: all parts with reference, value, footprint and example part number |
| `m1v1-schematic.pdf` | schematic for reading without KiCad |
| `m1v1-top.png` | picture of the board from above |
| `gerber/` | Gerber and drill files for the board maker |

Manufacturing options: 100 × 100 mm, 4 layers, 1.6 mm. The quantities in `bom.csv` are for one
LGAL Meter pH or EC; the column "Qty temperature only" says what an LGAL Meter Temp needs. Plug-in
modules, probes, power supply and other device parts are listed in the
[build guide](../../../docs/build-guide.md#1-parts-list).

**Check before having the board made:** pin spacing, pin order and size of the ADS1115 module. Its
seller only gives approximate dimensions.

The ESP32-S3 pin assignment and the circuit are described in [CLAUDE.md](../../../CLAUDE.md), the
reasons behind them in the [technical documentation](../../../docs/technical.md).

License: CC BY-NC-SA 4.0, see [LICENSE-hardware.md](../../../LICENSE-hardware.md).
