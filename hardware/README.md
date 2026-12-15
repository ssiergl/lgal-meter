<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: CC-BY-NC-SA-4.0 -->

# Hardware

Design files of the LGAL Meter, one folder per board ID. The board ID is the one the firmware
will use, as in the [LGAL Doser](https://github.com/ssiergl/lgal-doser/tree/main/hardware). Board
versions with the same pin assignment share the board ID and the firmware build.

| Board ID | Device | Measures | Board | Status |
|---|---|---|---|---|
| [m1v1](m1v1/) | LGAL Meter pH, LGAL Meter EC, LGAL Meter Temp | pH or conductivity / salinity, each with temperature, or temperature only | v1.0 (12/2026) | designed, not built. KiCad project, bill of materials, schematic PDF, Gerber and drill files and the enclosure are published |

Each board ID folder holds:

| Folder | Content |
|---|---|
| `pcb/` | schematic (KiCad and PDF), PCB layout, Gerber and drill data, bill of materials |
| `enclosure/` | enclosure and mechanical parts: OpenSCAD source and STL files |

Both hold one subfolder per board version (`v1.0/`, …).

A changed pin assignment gets a new board ID and folder (e.g. `m1v2`). If it keeps the
enclosure of an earlier version, its README points there instead of copying the files.

Pin assignment and circuit: [CLAUDE.md](../CLAUDE.md). Assembly and parts list:
[build guide](../docs/build-guide.md).

**License:** all files in this folder are licensed under CC BY-NC-SA 4.0, see
[LICENSE-hardware.md](../LICENSE-hardware.md). Commercial use (e.g. selling boards, kits,
enclosures or finished devices) only with written permission.
