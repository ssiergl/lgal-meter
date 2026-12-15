// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: CC-BY-NC-SA-4.0

// =====================================================================
//  LGAL Meter - enclosure for board m1v1 v1.0
//   - flat box, all five connectors on the underside
//   - 3.5" display (landscape), two front buttons and status light in the lid
//   - the underside belongs to the lid: its slots are open to the back and slide over the
//     sockets, so the board goes in from the front with its sockets on
//   - four M3 screws from the sides hold the lid, none in the front
//   - four printed clamps in the corners hold the display board, right beside its metal bosses
//   - clock module (DS3231) lies above the board, held at its four corners
//   - one clip for a 35 mm DIN rail on the back, as on the LGAL Doser
//   - probe and PT-1000 connect by SMA; a small cover closes the opening of the PT-1000 terminal,
//     leave it out to use the terminal
//   - a second cover closes the PROBE opening of the device that only measures temperature
//   - lips on the left, on the right and in front hold the covers in the lid
//  Parts: base, lid (with the underside), cover_terminal, cover_probe (only without a probe),
//  clamp (2x), clamp_mirrored (2x).
//  Material: PA12 (MJF) or PETG/ASA; M3 heat-set inserts.
//
//  Coordinates (OpenSCAD, right-handed):
//   X: seen from the front, positive to the RIGHT, 0 in the middle
//   Y = 0 at the wall behind the device, NEGATIVE to the front
//   Z = 0 at the underside
//  Board (KiCad top view = view from the front): X = x - 100, Z = board_z + 150 - y
//
//  NOT BUILT YET. Values marked "estimate" have to be measured on the real part first.
//
//  Output:  part = "base" | "lid" | "cover_terminal" | "cover_probe" | "clamp" | "clamp_mirrored" | "assembly"
// =====================================================================

part = "assembly";
probe = true;           // preview: false shows the device that only measures temperature, its PROBE opening closed
lid_open = 60;          // preview: how far the lid is off
$fn = 64;

// ---------- General ----------
in_x     = 52;          // half of the inside width: board 100 mm + 2 mm on each side
wall     = 2.5;
back_t   = 3;           // back wall
lid_t    = 2.5;
corner_r = 4;
slide_gap = 0.2;        // clearance between lid and base

// ---------- Board m1v1 v1.0 (100 x 100 mm) ----------
board_t  = 1.6;
board_z  = 4;           // lower edge above the underside
standoff = 5;           // solder side to the back wall
comp_h   = 30.9;        // room in front of the board: RJ45 24.0 mm, clock module and display
strip    = 16;          // room above the board: clock module
// mounting holes, KiCad (54,54) (135,54) (76.5,145.5) (146.3,120)
holes    = [[-46, board_z + 96], [35, board_z + 96], [-23.5, board_z + 4.5], [46.3, board_z + 30]];
supports = [[23, board_z + 7], [-42, board_z + 4], [-16, board_z + 4]];  // plain posts beside RJ45 and SMA, clear of the solder joints

out_x  = in_x + wall;
in_z   = board_z + 100 + strip;
out_z  = in_z + wall;
board_y = back_t + standoff;      // solder side
seam_y = board_y + board_t;       // component side, also the joint in the underside
in_y   = seam_y + comp_h;         // inside of the front
out_y  = in_y + lid_t;

// ---------- Connectors (X, axis or height above the board from the KiCad models) ----------
probe_x = -33.06;                                  // SMA of the pH probe
sma_x  = -8.1;                                     // SMA of the PT-1000
sma_h  = 6.4;     sma_w = 7.2;                     // both, SMA-KWE-20 (LCSC C2987685): axis height
sma_len = 17.3;                                    // middle of the pins to the open end
term_x = 3.24;    term_w = 10.9;  term_h = 17;     // plug of the terminal: estimate
lan_x  = 22.84;   lan_w = 17.1;   lan_h = 24.8;    // RJ45 on the USR-ES1, as on the Doser: its top is at 24.0 mm
                                                   // on socket strips of 7 mm
dc_x   = 40.9;    dc_w = 12.4;    dc_h = 12.6;

// ---------- Display: Waveshare 3.5inch Capacitive Touch LCD, landscape ----------
// Sizes from the maker's drawing. The board is smaller than the glass and sits off the middle.
disp_w = 92.44;   disp_h = 61;    // glass, the picture is in its middle
disp_t = 6.33;                    // front of the glass to the back of the board
disp_x = 0;       disp_z = 0;     // offset of the glass to the window
pcb_w = 83.44;    pcb_h = 55.16;  // board of the display
pcb_x = 2.2;      pcb_z = 0.6;    // its offset, to the right and up: read from the picture, about 0.5 mm
disp_behind = 3.98;               // bosses and connector behind the board
view_w = 74.5;    view_h = 50;    // window, active area 73.44 x 48.96 (maker)
view_z = 81.3;                    // middle of the window: 16.2 mm above it, as much as below the status light
// The glass of the display lies against the inside of the lid, left and right of the seal. A step around the
// window takes a soft self-adhesive foam tape, 5 x 1 mm; the glass presses it down to the depth of the step.
seal_w = 5.1;
seal_h = 0.6;                     // depth of the step
boss_x = pcb_w/2 - 4.8;           // the four metal bosses on the display board, from its middle
boss_z = pcb_h/2 - 4.8;
boss_d = 6.8;
clamp_t = 3;
clamp_foot = 1.5;                 // the towers stand this much behind the display board
clamp_side = 1.62;                // middle of a tower to the middle of its boss, inwards
clamp_arm = 10;                   // from the middle of the tower inwards
tower_off = 2.9;                  // middle of a tower to the edge of the glass, which reaches into its foot
disp_clr = 0.5;                   // room around glass and board of the display

// ---------- Two buttons side by side, status light below them ----------
// Each button sits below its half of the picture, which shows what it does. Clear of the glass, of the
// clamp towers (room for a 14 mm socket of up to 21 mm outside) and, with their solder lugs, of the RJ45
control_z = 39.65;
button_x  = 21;                   // left and right of the middle
button_d  = 13.8;                 // APEM ISR3SAD (IS series): 13.6 mm hole, plus 0.2 mm for printing
button_flat = 13.1;               // width across the flat that keeps it from turning: 12.9 mm, plus 0.2 mm
light_z   = 21;                   // in the middle, below the buttons
light_d   = 8;                    // Mentor 2660.8302, as on the Doser

// ---------- Covers for the openings of the terminal and of the PROBE socket ----------
// A cover is a plate that fills the opening and a wider rim on the inside. The rim slides from the back under
// lips of the underside, on the left, on the right and in front. The base closes the way back when the lid is on;
// a cover can slide out of the open lid. 0.6 mm of play in each direction, because either part can be 0.3 mm off.
cover_play  = 0.3;                // plate: on each side of the opening
cover_rim   = 1.8;                // rim: width on the left and right,
cover_front = 9;                  // reach in front of the plate,
cover_rim_t = 1;                  // thickness, the board starts 1.5 mm above the underside,
cover_rim_y = seam_y - 1.3;       // rear end, below the board
lip_t    = 1.6;                   // lips and the walls that carry them
lip_play = 0.3;                   // beside and in front of the rim
lip_gap  = 0.6;                   // above the rim
// [X, width and reach above the board of the opening, radius of its front corners, end of the base behind it,
//  height above the board from which the lips run: clear of the terminal and the Ethernet module, or of the board]
term_cover  = [term_x, term_w, term_h, 1, seam_y - 1.5, 11.1];
probe_cover = [probe_x, sma_w, sma_h + sma_w/2, sma_w/2, seam_y, 0.5];

// ---------- Labels on the underside, distance of the baseline from the wall ----------
label_y  = 27.6;
label_lan_y = 36.2;

// ---------- Clock module DS3231 (ZS-042), measured for the Doser ----------
rtc_x0 = -14.25;  rtc_x1 = 24.25; // 38.5 mm long, header on the left
rtc_t  = 1.6;
rtc_w  = 22;
rtc_y  = board_y;                 // rear edge
rtc_z  = board_z + 109.2;
rtc_clr = 0.3;
rtc_grip = 1.7;

// ---------- Screws ----------
ins_d = 4.0;  ins_h = 6.5;        // heat-set insert M3 x 5.7
scr_d = 3.4;  csk_d = 6.6;        // M3, countersunk 90 degrees
screw_y  = in_y - 6;
screw_zs = [8, in_z - 6];

// ---------- DIN rail clip, the same as on the Doser ----------
// 35 x 47 x 2.5 mm, two countersunk holes 3.2 mm, 20 mm apart (seller's drawing).
// One clip in the middle. M3 x 8 countersunk screws from the back into M3 nuts that lie in hex nests on the inside,
// so the weight of the device pulls the nuts against the wall. The board covers them. The holes sit
// where the board has no solder joints within 9 mm; the screws reach less than 1 mm beyond the pad.
din_z     = 71.5;                 // middle of the clip
din_dist  = 20;
din_d     = 3.4;
din_pad   = 2;                    // the wall is this much thicker around the nuts
din_nut_af = 5.5 + 0.3;           // nest for an M3 nut (5.5 mm across flats, 2.4 mm high)
din_nut_h  = 2.6;

px    = in_x - slide_gap;         // lid parts between the side walls
top_z = in_z - slide_gap;
mx    = disp_x;                   // middle of the display board
mz    = view_z + disp_z;
tower_h  = disp_t + clamp_foot;
// One tower near each corner boss of the display board, clear of the buttons with room for a socket. The clamp
// passes the boss and stands on the board right beside it, on the inner side
tower_l = mx + pcb_x - boss_x + clamp_side;
tower_r = mx + pcb_x + boss_x - clamp_side;
tower_at = [[tower_l, mz - disp_h/2 - tower_off], [tower_r, mz - disp_h/2 - tower_off],
            [tower_l, mz + disp_h/2 + tower_off], [tower_r, mz + disp_h/2 + tower_off]];

// =====================================================================
e = 0.01;
// Extrudes a 2D shape (X, Z) from depth a to depth b in front of the wall
module slab(a, b) { translate([0, -a, 0]) rotate([90, 0, 0]) linear_extrude(b - a) children(); }
module rrect(w, h, c = [0, 0], r = 0) {
    translate(c) if (r > 0) offset(r) square([w - 2*r, h - 2*r], center = true); else square([w, h], center = true);
}
module outline(o = 0) { offset(delta = -o) rrect(2*out_x, out_z, [0, out_z/2], corner_r); }
// Outline with a chamfer of c at depth a (dir 1: narrow end at a, dir -1: narrow end at b)
module bevelled(a, b, c, rear) {
    hull() {
        slab(rear ? a + c : a, rear ? b : b - c) outline();
        slab(rear ? a : b - e, rear ? a + e : b) outline(c);
    }
}
module slot2d(p, q, w) { hull() for (c = [p, q]) translate(c) circle(d = w); }

module base() {
    difference() {
        union() {
            difference() {
                bevelled(0, in_y, 0.8, true);
                // inside
                slab(back_t, in_y + 1) translate([-in_x, wall]) square([2*in_x, in_z - wall]);
                // the underside in front of the board belongs to the lid
                slab(seam_y, in_y + 1) translate([-in_x, -1]) square([2*in_x, wall + 2]);
                // room for the lower side of the terminal plug and of the barrel jack
                translate([term_x - term_w/2, -seam_y - 1.5, -1]) cube([term_w, 3, wall + 2]);
                translate([dc_x - 5.5, -seam_y - 0.6, -1]) cube([11, 1.2, wall + 2]);
            }
            // closes the gap below the RJ45, which sits 10.6 mm above the board
            translate([lan_x - 8.15, -(seam_y + 10.3), 0]) cube([16.3, 12.3, wall]);
            // standoffs with inserts, and plain posts behind the sockets
            slab(back_t - e, board_y) {
                for (h = holes) translate(h) circle(d = 7);
                for (s = supports) translate(s) circle(d = 6);
            }
            // pad for the nuts of the DIN rail clip
            slab(back_t - e, back_t + din_pad) rrect(13, din_dist + 13, [0, din_z], 2);
            // pockets for the rear corners of the clock module
            slab(back_t - e, rtc_y + rtc_grip) rtc_blocks();
        }
        // DIN rail clip: holes for M3 and nests for the nuts
        for (z = [din_z - din_dist/2, din_z + din_dist/2]) {
            slab(-1, back_t + din_pad + 1) translate([0, z]) circle(d = din_d);
            slab(back_t + din_pad - din_nut_h, back_t + din_pad + 1) translate([0, z]) circle(d = din_nut_af/cos(30), $fn = 6);
        }
        // inserts for the board screws
        slab(board_y - ins_h, board_y + 1) for (h = holes) translate(h) circle(d = ins_d);
        slab(rtc_y - rtc_clr, rtc_y + rtc_grip + 1) rtc_slot();
        // lid screws from the sides, countersunk
        for (s = [1, -1], z = screw_zs) translate([s*out_x, -screw_y, z]) rotate([0, -90*s, 0]) {
            translate([0, 0, -1]) cylinder(d = scr_d, h = wall + 1.5);
            translate([0, 0, -e]) cylinder(d1 = csk_d + 2*e, d2 = scr_d, h = (csk_d - scr_d)/2 + e);
        }
    }
}
module rtc_blocks() {
    for (x = [rtc_x0 + 1.35, rtc_x1 - 1.35]) rrect(7.3, 6.2, [x, rtc_z + rtc_t/2]);
}
module rtc_slot() {
    rrect(rtc_x1 - rtc_x0 + 2*rtc_clr, rtc_t + 2*rtc_clr, [(rtc_x0 + rtc_x1)/2, rtc_z + rtc_t/2]);
}

// slot in the underside, open to the back: X, width, reach above the board
module socket(x, w, h, r = 0) {
    translate([0, 0, -1]) linear_extrude(wall + 2)
        rrect(w, seam_y + h + 10, [x, (10 - seam_y - h)/2], r);
}
module socket_round(x, d, axis) {
    translate([0, 0, -1]) linear_extrude(wall + 2) slot2d([x, -(seam_y + axis)], [x, 10], d);
}

// everything on the inside of the lid that stands beside or behind the edge of the display
module lid_holders() {
    // blocks for the side screws
    for (s = [1, -1]) slab(in_y - 12, in_y + 0.5) {
        rrect(8, 12, [s*(px - 4), 7]);
        translate([s*(px - 4) - 4, screw_zs[1] - 5]) square([8, top_z - screw_zs[1] + 5]);
    }
    // towers for the clamps
    slab(in_y - tower_h, in_y + e) for (t = tower_at) translate(t) circle(d = 8);
    // forks for the front corners of the clock module
    slab(rtc_y + rtc_w - rtc_grip, in_y + e) rtc_blocks();
}
// The glass is only 1.6 mm thick, behind it the board of the display is smaller
module display_room() {
    slab(in_y - 1.6 - 0.4, in_y) rrect(disp_w + 2*disp_clr, disp_h + 2*disp_clr, [mx, mz]);
    slab(in_y - disp_t - disp_clr, in_y) rrect(pcb_w + 2*disp_clr, pcb_h + 2*disp_clr, [mx + pcb_x, mz + pcb_z]);
}

module lid() {
    rtc_front = rtc_y + rtc_w;
    difference() {
        union() {
            difference() {
                union() {
                    bevelled(in_y, out_y, 1, false);
                    // underside
                    slab(seam_y + slide_gap, in_y + 0.5) intersection() {
                        outline();
                        translate([-px, 0]) square([2*px, wall]);
                    }
                }
                socket_round(probe_x, sma_w, sma_h);
                socket_round(sma_x, sma_w, sma_h);
                socket(term_x, term_w, term_h, 1);
                socket(lan_x, lan_w, lan_h, 0.4);
                socket(dc_x, dc_w, dc_h, 1.5);
            }
            // rim inside the walls, keeps them straight and covers the joint
            slab(in_y - 3.5, in_y + e) {
                rrect(89, 2, [0, top_z - 1]);
                for (s = [1, -1]) rrect(2, 97, [s*(px - 1), 61]);     // from the lower to the upper screw block
            }
            for (c = [term_cover, probe_cover]) cover_lips(c);
            // blocks for the side screws, towers and forks, with room for the display
            difference() {
                lid_holders();
                display_room();
            }
            // low ribs around the display board, 0.5 mm play
            slab(in_y - 3, in_y + e) for (s = [1, -1]) {
                rrect(1.5, 24, [mx + s*(disp_w/2 + 1.25), mz]);
                rrect(12, 1.5, [mx, mz + s*(disp_h/2 + 1.25)]);
            }
        }
        slab(in_y - tower_h - 1, in_y - tower_h + ins_h) for (t = tower_at) translate(t) circle(d = ins_d);
        slab(rtc_front - rtc_grip - 1, rtc_front + rtc_clr) rtc_slot();
        for (s = [1, -1], z = screw_zs) translate([s*(px + 1), -screw_y, z]) rotate([0, -90*s, 0]) cylinder(d = ins_d, h = ins_h + 1);
        // step for the foam tape, from the inside; window with a bevel to the front
        slab(in_y - e, in_y + seal_h) rrect(view_w + 2*seal_w, view_h + 2*seal_w, [0, view_z], 1);
        slab(in_y, out_y + 1) rrect(view_w, view_h, [0, view_z], 1.5);
        hull() {
            slab(out_y - 0.5, out_y - 0.5 + e) rrect(view_w, view_h, [0, view_z], 1.5);
            slab(out_y, out_y + e) rrect(view_w + 1, view_h + 1, [0, view_z], 2);
        }
        // buttons and status light
        slab(in_y - 1, out_y + 1) {
            for (s = [1, -1]) translate([s*button_x, control_z]) intersection() {
                circle(d = button_d);
                translate([-button_d/2, -button_d/2]) square([button_flat, button_d]);
            }
            translate([0, light_z]) circle(d = light_d);
        }
        // labels on the underside, in front of the sockets
        label("PROBE", probe_x, label_y);
        label("TEMP", sma_x, label_y);
        label("LAN", lan_x, label_lan_y);
        label("12–24 V", dc_x, label_y);
    }
}
// Seen from below, the front of the device is at the top
module label(t, x, y) {
    translate([x, -y, 0.6]) rotate([180, 0, 0]) linear_extrude(1.6)
        text(t, size = 3.2, font = "Liberation Sans:style=Bold", halign = "center");
}

// Outline of an opening in the underside, grown by o, from depth `rear` to its front end
module opening(c, o, rear) {
    r = c[3] + o;
    hull() {
        for (s = [1, -1]) translate([c[0] + s*(c[1]/2 + o - r), -(seam_y + c[2] + o - r)]) circle(r);
        translate([c[0] - c[1]/2 - o, -rear - e]) square([c[1] + 2*o, e]);
    }
}
// Extrudes a side view [depth, Z] over the width 2*w around X = x
module side_view(x, w, points) {
    translate([x - w, 0, 0]) rotate([90, 0, 90]) linear_extrude(2*w) polygon([for (p = points) [-p[0], p[1]]]);
}
function plate_front(c) = seam_y + c[2] - cover_play;
function rim_w(c)       = c[1]/2 - cover_play + cover_rim;             // from the middle
function rim_front(c)   = plate_front(c) + cover_front;

// U-shaped pocket on the underside for the rim of a cover, open to the back. The slope in front prints without supports
module cover_lips(c) {
    y0 = seam_y + c[5];
    y1 = rim_front(c) + lip_play;
    z1 = wall + cover_rim_t + lip_gap;
    z2 = z1 + lip_t;
    difference() {
        side_view(c[0], rim_w(c) + lip_play + lip_t, [[y0, wall - e], [y0, z2], [y1 + lip_t, z2], [y1 + lip_t + z2 - wall, wall - e]]);
        side_view(c[0], rim_w(c) + lip_play, [[y0 - e, wall - 1], [y0 - e, z1 + 0.6], [y0 + 0.6, z1], [y1, z1], [y1, wall - 1]]);
        linear_extrude(2*z2) opening(c, cover_play, 0);                // clear of the plug or socket in the opening
    }
}

module cover(c) {
    y0 = cover_rim_y;
    y1 = rim_front(c);
    linear_extrude(wall + cover_rim_t) opening(c, -cover_play, c[4] + cover_play);
    difference() {
        translate([0, 0, wall]) linear_extrude(cover_rim_t) rrect(2*rim_w(c), y1 - y0, [c[0], -(y0 + y1)/2], 0.8);
        // clear of the base, over which it slides when the lid closes
        side_view(c[0], rim_w(c) + 1, [[y0 - 1, wall - 1], [y0 - 1, wall + 0.3], [seam_y + 2*slide_gap, wall + 0.3], [seam_y + 2*slide_gap, wall - 1]]);
    }
}

// origin: middle of the tower, on its top; +Y points to the display, +X inwards. The foot reaches over the edge of
// the glass to the board of the display. This one fits upper left and lower right, the mirrored one the other two
module clamp() {
    foot_x = boss_d/2 - clamp_side + 0.8;       // 0.8 mm beside the boss
    foot_y = tower_off + 2.7;
    difference() {
        union() {
            linear_extrude(clamp_t) {
                translate([-4, -4]) offset(1.5) offset(-1.5) square([8, 9.8]);
                translate([foot_x, -1]) square([clamp_arm - foot_x, foot_y + 3.2 + 1]);
                translate([0, -1]) square([foot_x + e, 6.8]);
            }
            translate([foot_x, foot_y, -clamp_foot]) cube([clamp_arm - foot_x, 3.2, clamp_foot + e]);
        }
        translate([0, 0, -1]) cylinder(d = scr_d, h = clamp_t + 2);
        translate([0, 0, clamp_t - (csk_d - scr_d)/2]) cylinder(d1 = scr_d, d2 = csk_d + 2*e, h = (csk_d - scr_d)/2 + e);
    }
}
module clamps_in_place() {
    for (i = [0:3]) translate([tower_at[i][0], tower_h - in_y, tower_at[i][1]])
        rotate([-90, 0, 0]) rotate([0, 0, i < 2 ? 180 : 0]) mirror([i == 0 || i == 3 ? 1 : 0, 0, 0]) clamp();
}

// ---------- Preview: bounding boxes of the parts ----------
// from the KiCad board and the module sizes, modules in socket strips of 7 mm:
// [x0, x1, height above the board from, to, z0, z1]
module comp(x0, x1, h0, h1, z0, z1) { translate([x0, -(seam_y + h1), z0]) cube([x1 - x0, h1 - h0, z1 - z0]); }
module board_preview() {
    color("green") difference() {
        slab(board_y, seam_y) translate([-50, board_z]) square(100);
        slab(0, 20) for (h = holes) translate(h) circle(d = 3.2);
    }
    color("#23262b") comp(-14.4, 49.2, 0, 14.3, 70.1, 95.5);                       // ESP32-S3 kit
    color("#1f4e8c") { comp(11.4, 34.4, 8.5, 10.6, 4, 30.9); comp(14.8, 30.9, 10.6, 24.0, 2.5, 23.8); }  // USR-ES1
    if (probe) color("#111827") comp(-40.1, -26.1, 0, 12.6, 16.3, 36.5);           // EZO
    color("#1f4e8c") comp(-12, 16, 0, 12.2, 49.6, 67.2);                           // ADS1115
    color("green") comp(-2.8, 9.3, 0, 8.6, 4, 16);                                 // terminal, header
    color("black") comp(28, 38.2, 0, 18.8, 46.3, 50.7);                            // Q1
    color("gold") for (x = probe ? [probe_x, sma_x] : [sma_x]) {
        translate([x, -(seam_y + sma_h), board_z + 5 - sma_len]) cylinder(d = 6.2, h = sma_len);
        comp(x - 3, x + 3, 0, sma_h + 3, board_z + 2, board_z + 8);
    }
    color("black") comp(dc_x - 4.5, dc_x + 4.5, 0, 11, 2.2, 16);
    color("#1f4e8c") { translate([rtc_x0, -(rtc_y + rtc_w), rtc_z]) cube([rtc_x1 - rtc_x0, rtc_w, rtc_t]);
        translate([rtc_x0 + 23.5, -(rtc_y + 11.5), rtc_z - 8]) cylinder(d = 23, h = 8);
        translate([rtc_x0 - 20, -(rtc_y + 19), rtc_z + 4]) cube([20, 16, 2.6]); }      // plug of its cable
}
module din_clip_preview() {        // fixed hook at the top; profile of the hooks read from the picture
    color("#3b4048") difference() {
        union() {
            slab(-2.5, 0) rrect(35, 47, [0, din_z - 3.4]);
            slab(-4, -2.5) { rrect(35, 2.4, [0, din_z + 18.9]); rrect(35, 8, [0, din_z - 22.9]); }
            slab(-7, -4) { rrect(35, 4.2, [0, din_z + 18]); rrect(35, 9.7, [0, din_z - 22.05]); }
        }
        slab(-3, 1) for (x = [-10, 0, 10]) translate([x, din_z]) circle(d = 4.5);
        for (s = [1, -1]) {
            slab(-3, 1) translate([0, din_z + s*din_dist/2]) circle(d = 3.2);
            translate([0, 2.5 + e, din_z + s*din_dist/2]) rotate([90, 0, 0]) cylinder(d1 = csk_d, d2 = 3.2, h = (csk_d - 3.2)/2);
        }
    }
}
module display_preview() {
    c = [mx + pcb_x, mz + pcb_z];
    back = in_y - disp_t;
    color("#1e3a8a") slab(back, back + 1.6) rrect(pcb_w, pcb_h, c, 1);
    color("#1f2937") slab(back + 1.6, in_y - 1.6) rrect(80, 54, c);
    color("#0b1220") slab(in_y - 1.6, in_y) rrect(disp_w, disp_h, [mx, mz], 6);
    color("silver") slab(back - disp_behind, back) for (s = [1, -1], t = [1, -1])
        translate(c + [s*boss_x, t*boss_z]) circle(d = boss_d);
    color("white") slab(back - disp_behind, back) rrect(5.3, 24, [mx + 37.8, mz + 1.5]);
    // APEM ISR3SAD: 17.5 mm head on a 0.5 mm seal, 13 mm deep below the head
    for (b = [1, -1]) translate([b*button_x, 0, control_z]) rotate([90, 0, 0]) translate([0, 0, out_y + 0.5]) {
        color("#1f2937") { cylinder(d = 17.5, h = 1.5); translate([0, 0, 1.5]) cylinder(d1 = 17.5, d2 = 14, h = 3.5); }
        color("#1f2937") translate([0, 0, 5]) cylinder(d1 = 12, d2 = 6.2, h = 2);
        color("#1f2937") { translate([0, 0, -7.6]) cylinder(d = 12, h = 7.6); translate([0, 0, -9.8]) cylinder(d = 8.6, h = 3); }
        color("silver") translate([0, 0, -5.2]) cylinder(d = 14/cos(30), h = 2.2, $fn = 6);
        color("silver") for (s = [1, -1]) translate([s*2.54 - 0.25, -1.4, -13]) cube([0.5, 2.8, 3.5]);
    }
    color("orange") slab(in_y, out_y + 1.2) translate([0, light_z]) circle(d = 9.6);
}

module print_cover(c) { translate([-c[0], 0, wall + cover_rim_t]) rotate([180, 0, 0]) cover(c); }     // rim down

if (part == "base") rotate([-90, 0, 0]) base();                                   // back down
else if (part == "lid") translate([0, 0, out_y]) rotate([90, 0, 0]) lid();        // front down
else if (part == "cover_terminal") print_cover(term_cover);
else if (part == "cover_probe") print_cover(probe_cover);
else if (part == "clamp") translate([0, 0, clamp_t]) rotate([180, 0, 0]) clamp(); // top down
else if (part == "clamp_mirrored") translate([0, 0, clamp_t]) rotate([180, 0, 0]) mirror([1, 0, 0]) clamp();
else if (part == "base_inplace") base();
else if (part == "lid_inplace") lid();
else if (part == "clamps_inplace") clamps_in_place();
else if (part == "assembly") {
    color("dimgray") base();
    din_clip_preview();
    board_preview();
    translate([0, -lid_open, 0]) {
        color("slategray") lid();
        color("gray") { cover(term_cover); if (!probe) cover(probe_cover); }
        display_preview();
        color("gray") clamps_in_place();
    }
}
