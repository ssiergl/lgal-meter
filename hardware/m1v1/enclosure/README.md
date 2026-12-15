<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: CC-BY-NC-SA-4.0 -->

# m1v1 – enclosure

This folder holds the enclosure and mechanical parts of the LGAL Meter, one folder per board
version, like the [circuit board](../pcb/):

| Version | Folder | Board |
|---|---|---|
| v1.0 | [`v1.0/`](v1.0/) | board v1.0 |

Each version folder holds:

| File | Purpose |
|---|---|
| `enclosure_v1.0.scad` | OpenSCAD source |
| `enclosure_v1.0_base.stl`, `_lid.stl`, `_cover_terminal.stl`, `_cover_probe.stl`, `_clamp.stl`, `_clamp_mirrored.stl` | print files, one file per part, in print orientation, exported from the source |
| `enclosure_v1.0.png`, `_underside.png`, `_back.png` | pictures |

**Status:** designed, not printed. Some part sizes are estimates, see
[below](#to-measure-before-printing).

## Enclosure for board v1.0

![Enclosure with the lid off](v1.0/enclosure_v1.0.png)

![Underside with the sockets](v1.0/enclosure_v1.0_underside.png)

![Back with the DIN rail clip](v1.0/enclosure_v1.0_back.png)

Flat box for a DIN rail, 109 × 122.5 × 43 mm without the clip.

- **Lid:** 3.5" display in landscape, two front buttons side by side below it and the status light in the middle below them. The underside belongs to the
  lid: its slots are open to the back and slide over the sockets, so the board goes in from the
  front with all its sockets on.
- **Connectors:** all on the underside. From the left, seen from the front: pH probe (SMA),
  PT-1000 (SMA, next to it the terminal), network (RJ45), power. The labels are on the underside too,
  in front of the sockets. The two SMA sockets are the same, so mind the labels PROBE and TEMP. Leave
  about 60 mm of free space below the device for plugs and cables.
- **Socket strips of the modules:** 7 mm high, as on the LGAL Doser. The opening for the RJ45 fits only
  this height.
- **Covers:** a small cover closes the opening of the PT-1000 terminal, and on an LGAL Meter Temp a second one the
  PROBE opening. Lips of the lid hold them on the left, on the right and in front, so they do not depend on the
  board. With the lid off, slide a cover in from the back as far as it goes. The base closes the way back when the
  lid is on; a cover can slide out of the open lid, so check before closing it. If you use the terminal, leave its
  cover out.
- **Display:** four printed clamps, one in each corner, reach over the edge of the glass to the smaller board behind
  it, right beside its four threaded bosses. The bosses themselves are not used. The towers of the clamps and the upper screw blocks reach behind the edge of the
  glass, with room for glass up to 1.6 mm thick.
  Its own glass is the front, there is no extra pane. A soft foam tape (5 × 1 mm) lies in a step around the window
  and keeps splashes out of the gap; the glass presses it down to 0.6 mm.
- **Front buttons:** 42 mm apart, each below its half of the display, which shows what it does. Round holes
  of 12.2 mm for push buttons with an M12 thread, room around the nuts for a socket of up to 21 mm outside.
- **Clock module (DS3231):** lies above the board, held at its four corners by base and lid.
- **DIN rail:** one clip (35 × 47 × 2.5 mm, holes 20 mm apart, the same as on the LGAL Doser) in the middle of
  the back. Two M3 countersunk screws go through it into M3 nuts that lie in hex nests on the inside. The board
  covers the nuts, so the clip has to go on before the board. No solder joint of the board lies within
  9 mm of the screws.
- **Rating plate:** a sticker of up to 30 × 60 mm on the back, beside the DIN rail clip, with the device
  password and the name of the setup Wi-Fi. On the rail it is not visible from outside.
- **Reset/setup button (SW1):** on the board behind the display, only reachable with the lid off. The setup
  Wi-Fi is planned for the menu of the display too, the factory reset only for this button.
- The enclosure is **not splash-proof**. Mount it above and beside the tank, not in the splash zone.

## Print and parts

| Part | Qty | Print |
|---|---|---|
| base | 1 | PA12 (MJF), or PETG/ASA; back down, no supports |
| lid | 1 | PA12 (MJF), or PETG/ASA; front down, no supports; the same for all three devices |
| cover_terminal | 1 | closes the opening of the PT-1000 terminal; same material; rim down, no supports |
| cover_probe | 1, only for an LGAL Meter Temp | closes the PROBE opening; same as the other cover |
| clamp | 2 | upper left and lower right, seen from the front; same material; top down, no supports |
| clamp_mirrored | 2 | the other two corners; same as the clamp |

| Hardware | Qty | Use |
|---|---|---|
| heat-set insert M3 × 5.7 (e.g. ruthex RX-M3x5.7) | 12 | 4 board, 4 lid, 4 clamps |
| M3 × 8 countersunk (ISO 10642) | 8 | 4 lid (from the sides), 4 clamps |
| M3 × 6 pan head (ISO 7045) | 4 | board |
| EPDM foam tape, self-adhesive, 5 × 1 mm | 0.3 m | around the window, four strips |
| DIN rail clip 35 × 47 × 2.5 mm, two countersunk holes 3.2 mm, 20 mm apart | 1 | back |
| M3 × 8 countersunk (ISO 10642) + M3 nut (ISO 4032) | 2 | DIN rail clip; **not longer**, the board is close behind |

Assembly: melt in the inserts; nuts into their nests and the DIN rail clip onto the back; board into the base,
four screws; clock module into its two pockets; foam tape into the step around the window, four strips butted
at the corners without a gap; both buttons and status light into the lid, then display and clamps (they cover
part of the room for the socket); cover of the terminal (LGAL Meter Temp: both covers) into the lid from the
back, rim inside, as far as it goes; plug in the cables (the one of the status light needs a 2 × 2 extension
of about 10 cm); lid on from the front, four screws from the sides; rating plate onto the back beside the DIN
rail clip.

## To measure before printing

Known sizes come from the KiCad board and its 3D models, from the LGAL Doser (USR-ES1,
ESP32 kit, DS3231, status light, inserts), from the seller's drawing of the DIN rail clip, from the model of the SMA socket (SMA-KWE-20), from the
[data sheet](https://github.com/SeeedDocument/Bazaar_Document/raw/master/PBS-33b.pdf) of the front buttons (type PBS-33B:
hole 12 mm; 0.2 mm added for printing) and from the
maker's drawing of the [display](https://www.waveshare.com/3.5inch-capacitive-touch-lcd.htm).
These are **estimates**:

| What | Value in the file |
|---|---|
| Display: position of its board behind the glass | `pcb_x` 2.2 mm, `pcb_z` 0.6 mm, read from the picture; the clamps have about 0.8 mm to spare |
| Plug of the PT-1000 terminal | `term_w` 10.9 mm, `term_h` 17 mm |
| Heights of EZO and ADS1115 on their sockets, height of C1 | preview only, enough room |

Push Q1 down as far as it goes (at most 18.8 mm high): it stands just below the board of the display.
Cut the leads of Q1 to at most 2 mm on the solder side, there are 5 mm to the back wall.

License: CC BY-NC-SA 4.0, see [LICENSE-hardware.md](../../../LICENSE-hardware.md).
