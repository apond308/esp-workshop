// SPDX-License-Identifier: CC-BY-SA-4.0
// =====================================================================
//  RotoPD Pro Wi-Fi bench supply - enclosure (base + lid)
//  Sister design of the PicoPD Pro case: same stack, same methods.
//  OpenSCAD 2021.01+.  Units: mm.
//
//  Render one part:  openscad -D 'part="base"' -o base.stl rotopd_enclosure.scad
//  part = "base" | "lid" | "assembly" | "exploded" | "section" | "print"
//
//  Frame: X runs along the case, 0 = outer face of the rear (USB-C) wall.
//         Y = 0 on the RotoPD's centre line, +Y = the side away from its
//         8-pin header (the output/MOSFET side).  Z = 0 under the base.
//
//  Values marked  [MEASURE]  are guesses. Check them with calipers on your
//  own parts before printing; everything else follows from them.
//  Values marked  [CAD]  come from CentyLab's KiCad PCB / STEP / drawing
//  (github.com/CentyLab/RotoPD_Pro, Rev 1.2).
// =====================================================================

part = "assembly";
$fn = 48;

// The board ships with a 5 mm screw terminal (loose).  Default: leave it off
// and solder the 18 AWG output wires straight into its two holes; the case is
// then 5.5 mm lower.  Set true to keep the terminal.
keep_terminal = false;
encoder = false; // rotary encoder lid variant: COMING SOON (CLI: -D encoder=true)
assert(!encoder, "The rotary encoder lid is coming soon; render with encoder=false for now.");

// ---------------- RotoPD Pro  [CAD] ----------------
rp_l   = 35.80;   // board length (USB edge to far edge)
rp_w   = 24.40;   // board width
rp_t   = 1.60;
// mounting holes: 2 at the USB end only, M2.5 (2.7 mm), 18.00 apart
rp_hole_dx = 3.23;   // from USB edge
rp_hole_y  = [-8.96, 9.04];
rp_hole_d  = 2.70;
// USB-C receptacle (mid-mount, sticks out 0.87 past the board edge)
usb_w    = 8.94;
usb_zlo  = 0.50;     // underside of shell, above board UNDERSIDE
usb_zhi  = 4.70;     // top of shell, above board underside (3.1 over the top face)
usb_over = 0.87;
usb_y    = 0.04;
rp_parts_h = 3.11;   // tallest SMD part on top (USB-C 3.11, JST-SH 3.06, inductor 2.8)
// output holes of the screw-terminal footprint (1.3 mm drill, 2.6 mm pads)
out_hole_dx = 31.905;          // from USB edge
out_plus_y  = 9.485;           // VOUT  (+)
out_gnd_y   = 4.485;           // GND   (-)
// screw terminal body (only if keep_terminal)
term_h   = 10.0;
term_y   = [1.83, 11.99];
term_dx  = [27.7, 35.9];
// Qwiic JST-SH connector (lid presses lightly on its top)
jst_y    = [-11.9, -7.64];
jst_dx   = [28.2, 34.2];
jst_h    = 3.06;

// ---------------- ESP32-C3 Super Mini Plus (same as PicoPD build) ----------------
sm_l   = 22.52;
sm_w   = 18.00;
sm_t   = 1.00;    // [MEASURE] PCB thickness
sm_under = 3.30;  // [MEASURE] tallest part on its component side (its USB-C)
sm_over  = 5.00;  // antenna end sticks out past the RotoPD's far edge
sm_y     = 0.80;  // centre line: keeps its edge 1 mm clear of the header pads
tape_t   = 1.00;
led_from_ant = 10.0; // [MEASURE] RGB LED centre, distance from antenna end
led_dy       = 3.0;  // [MEASURE] RGB LED offset from SM centre line (+ = light-pipe side)

// ---------------- XT30 female (XT30U-F) ----------------
xt_w   = 10.20;   // [MEASURE]
xt_h   =  5.20;   // [MEASURE]
xt_L   = 10.00;   // [MEASURE]
xt_cup =  3.50;
xt_protrude = 1.0;
xt_zc  =  8.00;

// ---------------- 0.91" 128x32 SSD1306 I2C OLED (generic 4-pin module) ----------------
has_oled   = false;  // false = main case; true = OLED lid variant (print only the lid)
oled_pcb   = [38.0, 12.0, 1.2];   // [MEASURE] module board L x W x thickness (pins on one short end)
oled_glass = [30.0, 11.5, 1.6];   // [MEASURE] glass panel L x W x height above the board
oled_glass_dx = 1.5;              // [MEASURE] glass start, measured from the end WITHOUT pins
oled_active = [22.4, 5.6];        // active area (typical for 0.91" 128x32)
oled_active_dx = 2.0;             // [MEASURE] active area start inside the glass, from the same end
oled_back  = 0.5;                 // parts on the module's back, if any
oled_x0    = 10.0;                // case X of the module's pin-free end
oled_y     = -1.2;                // module centre line; keeps it clear of the output-end lid finger
oled_pins_front = true;           // pins toward the XT30 end, near the Super Mini (wires, no header)

// ---------------- Case ----------------
wall    = 1.80;
rear_w  = 2.00;
floor_t = 1.60;
lid_t   = 1.60;
side_gap= 0.35;
end_gap = 0.20;
inner_h = keep_terminal ? 17.5 : 12.0;
corner_r= 2.5;
fit     = 0.15;
lip_d   = 1.6;
preload = 0.15;
key_gap  = 0.8;    // v4.4 (0.5 in v4.3): extra gap between the lid's U-slot key and the top of the USB-C opening
clamp_trim = 1.0; // v4.1: far-end lid clamps shortened. Printed v4 with the boards taped in sat ~1-1.5 mm higher
                  // than designed (foam tape/Super Mini stack), so the clamps held the lid open. Tune to your tape.
fil_d   = 1.75;
usb_plug_recess = [12.4, 6.8, 1.0];

// ---------------- Derived ----------------
rp_z   = sm_under + sm_t + tape_t;            // RotoPD underside above floor (5.3)
rp_x0  = rear_w + end_gap + usb_over;         // USB edge of board
rp_x1  = rp_x0 + rp_l;
sm_x1  = rp_x1 + sm_over;
sm_x0  = sm_x1 - sm_l;
xt_in  = xt_L - xt_protrude - wall;
xi1    = sm_x1 + 2.0 + xt_cup + xt_in;
L      = xi1 + wall;
Wi     = rp_w + 2*side_gap;
W      = Wi + 2*wall;
H      = floor_t + inner_h;                   // base height = lid seat
// The OLED variant is a lid swap only: same base, same internals. Its lid has a 2.4 mm
// riser skirt so the module clears the output wires; HL is the lid's underside.
oled_riser = (has_oled && !keep_terminal) ? 2.4 : 0;
HL     = H + oled_riser;
Z0     = floor_t;
rp_bot = Z0 + rp_z;
rp_top = rp_bot + rp_t;
usb_zc = rp_bot + (usb_zlo+usb_zhi)/2;
usb_hh = usb_zhi - usb_zlo;
led_x  = sm_x1 - led_from_ant;
led_y  = sm_y + led_dy;
fil_z  = Z0 + 1.10;
xt_x0  = xi1 - xt_in;
boss_x = xi1 - 3.2;
boss_y = Wi/2 - 2.7;

echo(str("CASE OUTSIDE  L=", L, "  W=", W, "  H=", HL + lid_t));
echo(str("RotoPD underside z=", rp_bot, "  top z=", rp_top, "  parts top z=", rp_top+(keep_terminal?term_h:rp_parts_h)));

// =====================================================================
module rrect(l, w, r, h) {
    translate([0, -w/2, 0]) hull() for (x=[r, l-r], y=[r, w-r]) translate([x, y, 0]) cylinder(r=r, h=h);
}
module shell_outer() {
    hull() {
        translate([0.4, 0, 0]) rrect(L-0.8, W-0.8, corner_r-0.4, 0.01);
        translate([0, 0, 0.4]) rrect(L, W, corner_r, H-0.4);
    }
}
// v4.3 lid lettering: printed v4 text (0.4 mm deep, 4 mm) blobbed on a textured bed and the B read as an 8.
// Now bigger, 0.6 mm deep (3 layers at 0.2), strokes widened 0.12 mm each side so they come out ~0.9 mm wide.
label_depth = 0.6;
module label(t, size) linear_extrude(label_depth+0.01) offset(delta=0.12)
    text(t, size=size, spacing=1.1, halign="center", valign="center", font="Liberation Sans:style=Bold");
// v4.5: the XT30 opening follows the connector face (rectangle with two 45 deg chamfered corners at one end)
// instead of a plain rounded rectangle, so there is no visible gap around it.
rib_trim        = 0.6;  // v4.5: lid XT30 hold-down rib shortened by this much
xt_chamfer      = 1.5;  // [MEASURE] chamfer leg on the XT30U-F face corners
xt_chamfer_side = 1;    // +1 = chamfered end toward +Y (as Andrew fitted it in v4.4), -1 = toward -Y
module xt30_profile(c) {  // 2D, already in the rotate([0,90,0]) frame: x = -Z, y = Y; c = clearance per side
    w = xt_w + 2*c;  h = xt_h + 2*c;  k = xt_chamfer + 0.41*c;
    pts = [[-w/2,-h/2],[w/2-k,-h/2],[w/2,-h/2+k],[w/2,h/2-k],[w/2-k,h/2],[-w/2,h/2]];   // (y, z)
    polygon([for (p = pts) [-p[1], xt_chamfer_side*p[0]]]);
}
module slot(len, wid) { hull() for (s=[-1,1]) translate([s*(len-wid)/2, 0]) circle(d=wid); }

// ---------------- BASE ----------------
module base() {
    difference() {
        union() {
            difference() {
                shell_outer();
                translate([rear_w, 0, Z0]) rrect(xi1-rear_w, Wi, 0.8, H);
            }
            // RotoPD posts at its two M2.5 holes, with locating pins (no screws)
            for (y=rp_hole_y) translate([rp_x0+rp_hole_dx, y, Z0-0.01]) {
                cylinder(d=4.4, h=rp_z+0.01);                        // sits on the copper ring only
                cylinder(d=rp_hole_d-0.3, h=rp_z+rp_t-0.2);
                translate([0,0,rp_z+rp_t-0.2]) cylinder(d1=rp_hole_d-0.3, d2=1.4, h=0.5);
            }
            // Super Mini corner pads (2x2) with L-shaped locating lips
            for (sx=[-1,1], sy=[-1,1]) {
                cx = (sx<0) ? sm_x0 : sm_x1;
                cy = sm_y + sy*sm_w/2;
                translate([cx - (sx>0?2:0), cy - (sy>0?2:0), Z0-0.01]) cube([2, 2, sm_under+0.01]);
                translate([cx + (sx>0?0.4:-1.2), cy + (sy>0?-2.6:-1.2), Z0-0.01]) cube([0.8, 3.8, sm_under+1.0]);
                translate([cx + (sx>0?-2.6:-0.4), cy + (sy>0?0.4:-1.2), Z0-0.01]) cube([3.0, 0.8, sm_under+1.0]);
            }
            // light-pipe rib
            translate([led_x-1.7, led_y-1.5, Z0-0.01]) cube([3.4, Wi/2-led_y+1.5+0.01, 1.30]);
            // XT30 cradle
            translate([xt_x0, -(xt_w/2+0.15+1.2), Z0-0.01])
                cube([xt_in+0.01, xt_w+0.3+2.4, xt_zc - xt_h/2 - 0.15 + 0.01]);
            for (s=[-1,1]) translate([xt_x0, s>0 ? xt_w/2+0.15 : -(xt_w/2+0.15+1.2), Z0-0.01])
                cube([xt_in+0.01, 1.2, xt_zc + xt_h/2 + 0.01]);
            // M2 screw bosses for the lid (front corners)
            for (s=[-1,1]) translate([boss_x, s*boss_y, Z0-0.01]) cylinder(d=5.0, h=inner_h+0.01);
        }
        // USB-C opening + outer plug recess
        translate([-1, usb_y, usb_zc]) rotate([0,90,0])
            linear_extrude(rear_w+2) offset(r=1.0) square([usb_hh+0.6-2, usb_w+0.6-2], center=true);
        translate([-0.01, usb_y, usb_zc]) rotate([0,90,0])
            linear_extrude(usb_plug_recess[2]+0.01) offset(r=2.0) square([usb_plug_recess[1]-4, usb_plug_recess[0]-4], center=true);
        // v4: open the USB-C cutout and its plug recess through the top of the rear wall (U-slot).
        // v3 left a ~0.1 mm strip over the recess that had to be bridged and printed badly; the lid key closes the top now.
        translate([-1, usb_y-(usb_w+0.6)/2, usb_zc]) cube([rear_w+2, usb_w+0.6, H]);
        translate([-0.01, usb_y-usb_plug_recess[0]/2, usb_zc]) cube([usb_plug_recess[2]+0.01, usb_plug_recess[0], H]);
        // XT30 opening
        translate([xt_x0-0.01, 0, Z0+xt_zc]) rotate([0,90,0])
            linear_extrude(L) xt30_profile(0.15);
        // light pipe
        translate([led_x, led_y-1.0, fil_z]) rotate([-90,0,0]) cylinder(d=fil_d+0.15, h=W);
        translate([led_x-(fil_d+0.15)/2, led_y-1.0, fil_z]) cube([fil_d+0.15, Wi/2-led_y+1, 3]);
        translate([led_x, led_y-1.0, fil_z]) rotate([45,0,0]) translate([-1.1,-1.1,0]) cube([2.2, 2.2, 3]);
        // side vents beside the MOSFETs, shunt and buck (both sides, at board-top level)
        for (s=[-1,1], i=[0:6]) translate([rp_x0+7+i*2.8, s*W/2, rp_top+0.8]) rotate([90,0,0])
            translate([0,0,-3]) linear_extrude(6) hull() for (z=[0, min(3.2, H-lip_d-rp_top-2.4)]) translate([0, z]) circle(d=1.3);
        // v4: no rear lid-tongue slot. The wall above the USB-C is now open (U-slot), so the lid key
        // below fills it and locates the lid at this end instead.
        // pilot holes for M2 self-tappers
        for (s=[-1,1]) translate([boss_x, s*boss_y, Z0+1.0]) cylinder(d=1.7, h=inner_h);
        // rubber-foot recesses
        for (x=[7, L-7], s=[-1,1]) translate([x, s*(W/2-5.4), -0.01]) cylinder(d=8.3, h=0.61);
        // underside marking
        translate([L/2, 0, -0.01]) linear_extrude(0.41) mirror([0,1,0])
            text("5A  5-48V  PD3.1", size=2.6, halign="center", valign="center");
    }
}

// ---------------- LID ----------------
module lid() {
    press_top = keep_terminal ? rp_top + term_h : rp_top;   // what the output-end finger lands on
    difference() {
        union() {
            translate([0,0,HL]) rrect(L, W, corner_r, lid_t);
            if (oled_riser > 0) difference() {                       // riser skirt (OLED lid only)
                translate([0,0,H]) rrect(L, W, corner_r, oled_riser+0.01);
                translate([rear_w, 0, H-1]) rrect(xi1-rear_w, Wi, 0.8, oled_riser+2);
            }
            if (oled_riser > 0) for (s=[-1,1]) translate([boss_x, s*boss_y, H]) cylinder(d=5.0, h=oled_riser+0.01);  // screw columns
            difference() {
                translate([rear_w+fit, 0, H-lip_d]) rrect(xi1-rear_w-2*fit, Wi-2*fit, 0.6, lip_d+0.01);
                translate([rear_w+fit+1.2, 0, H-lip_d-1]) rrect(xi1-rear_w-2*fit-2.4, Wi-2*fit-2.4, 0.3, lip_d+2);
                for (s=[-1,1]) translate([boss_x, s*boss_y, H-lip_d-1]) cylinder(d=5.6, h=lip_d+1);
                // v4: notch over the XT30 end. In v3 the front band of this lip landed on the XT30 cradle
                // cheeks (top 0.2 mm above the lip's underside) and on the XT30 itself, so the lid could not seat at that end.
                translate([xt_x0, -(xt_w/2+0.15+1.2+0.4), H-lip_d-1]) cube([xi1, xt_w+0.3+2.4+0.8, lip_d+1]);
                // v4.4: notch over the USB-C end too. The rim's rear band crossed right over the USB-C shell, which sticks
                // out past the board edge, with only ~0.3 mm to spare; on Andrew's print the shell sat higher and held the lid up.
                translate([-1, usb_y-(usb_w/2+0.6), H-lip_d-1]) cube([rear_w+fit+1.2+1.01, usb_w+1.2, lip_d+1]);
            }
            // v4: key that drops into the open top of the USB-C U-slot (replaces the old rear tongue).
            // It closes the top of the USB-C opening, behind the plug recess, with fit side clearance.
            translate([usb_plug_recess[2]+fit, usb_y-(usb_w+0.6)/2+fit, usb_zc+(usb_hh+0.6)/2+key_gap]) cube([rear_w-usb_plug_recess[2]+0.01, usb_w+0.6-2*fit, H-(usb_zc+(usb_hh+0.6)/2+key_gap)+0.02]);
            // clamp tubes onto the two mounting-hole copper rings (over the base pins)
            for (y=rp_hole_y) translate([rp_x0+rp_hole_dx, y, rp_top+0.1])   // v4.3: 0.1 mm clear instead of 0.15 preload (USB end must not lift the lid)
                difference() { cylinder(d=4.2, h=HL-rp_top-0.1+0.01); translate([0,0,-1]) cylinder(d=2.6, h=2.6); }
            // far-end clamp 1: pad on top of the Qwiic connector (presses the board onto the Super Mini)
            translate([rp_x0+jst_dx[0]+1.0, jst_y[0]+0.6, rp_top+jst_h-preload+clamp_trim])
                cube([jst_dx[1]-jst_dx[0]-2.0, 2.3, HL-(rp_top+jst_h)+preload-clamp_trim+0.01]);
            // far-end clamp 2: finger between the output pads (or on the terminal body)
            translate([rp_x0+33.9, (out_plus_y+out_gnd_y)/2-0.6, press_top-preload+clamp_trim])
                cube([1.6, 1.6, HL-press_top+preload-clamp_trim+0.01]);
            // v4.4: the light pad over the USB-C shell is gone (with v4.3's 0.6 mm gap it held nothing down).
            if (has_oled) oled_holder();
            // XT30 hold-down rib
            // v4.5: 0.6 mm shorter (rib_trim). On Andrew's v4.4 print it held the lid ~0.5 mm open at the XT30 end.
            translate([xt_x0+0.5, -(xt_w/2-0.8), Z0+xt_zc+xt_h/2+0.15-preload+rib_trim])
                cube([xt_in-0.5-fit, xt_w-1.6, HL-(Z0+xt_zc+xt_h/2+0.15)+preload-rib_trim+0.01]);
        }
        for (s=[-1,1]) translate([boss_x, s*boss_y, 0]) {
            translate([0,0,H-1]) cylinder(d=2.3, h=lid_t+oled_riser+2);
            translate([0,0,HL+lid_t-0.9]) cylinder(d=4.2, h=1);
        }
        // vent grille over the MOSFETs and shunt (+Y edge; shorter with the OLED)
        for (i=[0:4]) translate([rp_x0+8+i*2.6, has_oled ? 9.0 : 6.2, HL-1]) linear_extrude(lid_t+2) rotate(90) slot(has_oled ? 4.2 : 9, 1.2);
        // vents over the 5 V buck (centre; without the OLED only)
        if (!has_oled) for (i=[0:2]) translate([rp_x0+21.5+i*2.6, -1.0, HL-1]) linear_extrude(lid_t+2) rotate(90) slot(7, 1.2);
        // OLED window: active area + 0.6 mm each side, 0.8 mm chamfer outward
        if (has_oled) translate([oled_win_x(), oled_y, HL-0.01]) hull() {
            translate([0,0,0]) linear_extrude(0.01) square([oled_active[0]+1.2, oled_active[1]+1.2], center=true);
            translate([0,0,lid_t+0.02]) linear_extrude(0.01) square([oled_active[0]+1.2+1.6, oled_active[1]+1.2+1.6], center=true);
        }
        translate([rp_x0+25, -9.6, HL+lid_t-label_depth]) label("TinyBench", 4.0);
        translate([L-4.0, xt_w/2-1.5, HL+lid_t-0.4]) linear_extrude(0.5) text("+", size=3, halign="center", valign="center");
        translate([L-4.0, -(xt_w/2-1.5), HL+lid_t-0.4]) linear_extrude(0.5) text("-", size=3, halign="center", valign="center");
    }
}

// ---------------- OLED holder (hangs under the lid) ----------------
function oled_xa() = oled_pins_front ? oled_x0 : oled_x0;                 // pin-free end
function oled_dir() = oled_pins_front ? 1 : -1;
function oled_win_x() = oled_x0 + oled_dir()*(oled_glass_dx + oled_active_dx + oled_active[0]/2);
module oled_holder() {
    // A frame round the module board. The glass rests on the lid underside, the board hangs
    // just below it, and two 0.4 mm snap lips on the long walls catch the board's lower edge.
    // The pin end of the frame is left open for the four wires.
    c = 0.3;  t = 1.0;  hgt = oled_glass[2] + oled_pcb[2];
    xc = oled_x0 + oled_dir()*oled_pcb[0]/2;
    lo = oled_pcb[0]+2*c;  wo = oled_pcb[1]+2*c;
    translate([xc, oled_y, 0]) difference() {
        union() {
            translate([-lo/2-t, -wo/2-t, HL-hgt-0.6]) cube([lo+2*t, wo+2*t, hgt+0.61]);
        }
        translate([-lo/2, -wo/2, HL-hgt-1]) cube([lo, wo, hgt+1.01]);                         // pocket
        translate([oled_dir()*(lo/2+t/2), 0, HL-hgt-1]) cube([t+0.02, wo-4, 2*hgt+2], center=true);   // wire gap at pin end
    }
    // snap lips (0.4 mm) under the board's long edges, middle 14 mm
    for (s=[-1,1]) translate([xc-7, oled_y + s*(wo/2) - (s>0?0.4:0), HL-hgt-0.6]) cube([14, 0.4, 0.6]);
}
module ghost_oled() {
    xc = oled_x0 + oled_dir()*oled_pcb[0]/2;
    color([0.1,0.15,0.45]) translate([xc-oled_pcb[0]/2, oled_y-oled_pcb[1]/2, HL-oled_glass[2]-oled_pcb[2]]) cube(oled_pcb);
    color([0.05,0.05,0.05]) translate([oled_x0+oled_dir()*oled_glass_dx - (oled_dir()<0?oled_glass[0]:0), oled_y-oled_glass[1]/2, HL-oled_glass[2]]) cube(oled_glass);
}

// ---------------- Reference parts (views only) ----------------
module ghosts() {
    color([0.15,0.3,0.2]) difference() {
        translate([rp_x0, -rp_w/2, rp_bot]) hull() {
            for (y=[3.2, rp_w-3.2]) translate([3.2, y, 0]) cylinder(r=3.2, h=rp_t);
            translate([rp_l-0.1, 0, 0]) cube([0.1, rp_w, rp_t]);
        }
        for (y=rp_hole_y) translate([rp_x0+rp_hole_dx, y, 0]) cylinder(d=rp_hole_d, h=50);
    }
    color("silver") translate([rp_x0-usb_over, usb_y-usb_w/2, rp_bot+usb_zlo]) cube([7.3, usb_w, usb_hh]);
    color([0.12,0.12,0.12]) for (dx=[7.5, 11.6]) translate([rp_x0+dx, 7.5, rp_top]) cube([3.8, 3.8, 1.0]);  // MOSFETs
    color([0.12,0.12,0.12]) translate([rp_x0+23.6, -5.0, rp_top]) cube([5.2, 5.2, 2.8]);                   // buck inductor
    color([0.95,0.95,0.9]) translate([rp_x0+jst_dx[0], jst_y[0], rp_top]) cube([jst_dx[1]-jst_dx[0], jst_y[1]-jst_y[0], jst_h]); // Qwiic
    if (keep_terminal) color([0.1,0.6,0.25]) translate([rp_x0+term_dx[0], term_y[0], rp_top]) cube([term_dx[1]-term_dx[0], term_y[1]-term_y[0], term_h]);
    color([0.1,0.2,0.6]) translate([sm_x0, sm_y-sm_w/2, Z0+sm_under]) cube([sm_l, sm_w, sm_t]);
    color([0.9,0.9,0.9]) translate([sm_x1-4, sm_y-sm_w/2+3, Z0+sm_under-1.0]) cube([3, 12, 1.0]);
    color([1,0.2,0.8]) translate([led_x-1, led_y-1, Z0+sm_under-0.9]) cube([2,2,0.9]);
    color([1,0.9,0.6,0.8]) translate([sm_x0, sm_y-sm_w/2, Z0+sm_under+sm_t]) cube([rp_x1-sm_x0, sm_w, tape_t]);
    // output wires (18 AWG) from the terminal holes; + runs through the fuse
    color("red")   hull() { translate([rp_x0+out_hole_dx, out_plus_y, rp_top]) sphere(d=1.8); translate([rp_x0+out_hole_dx, out_plus_y, rp_top+2.5]) sphere(d=1.8); }
    color("black") hull() { translate([rp_x0+out_hole_dx, out_gnd_y, rp_top]) sphere(d=1.8); translate([rp_x0+out_hole_dx, out_gnd_y, rp_top+2.5]) sphere(d=1.8); }
    color("red")   hull() { translate([rp_x0+out_hole_dx, out_plus_y, rp_top+2.5]) sphere(d=1.8); translate([xt_x0-xt_cup, 2.5, Z0+xt_zc]) sphere(d=1.8); }
    color("black") hull() { translate([rp_x0+out_hole_dx, out_gnd_y, rp_top+2.5]) sphere(d=1.8); translate([xt_x0-xt_cup, -2.5, Z0+xt_zc]) sphere(d=1.8); }
    color([0.8,0.6,0.3]) translate([rp_x1+0.3, 7.2, rp_top+2.0]) rotate([0,90,-30]) cylinder(d=2.4, h=7.2);  // 6.3 A Pico II fuse
    color([0.2,0.2,0.2]) translate([xt_x0-2.2, -2.3, Z0+xt_zc-1.8]) cube([2.2, 4.6, 3.6]);                  // SMBJ48A across the cups
    color([0.95,0.85,0.1]) translate([xt_x0, -xt_w/2, Z0+xt_zc-xt_h/2]) cube([xt_L, xt_w, xt_h]);
    if (has_oled) ghost_oled();
    color([0.85,0.95,1.0]) translate([led_x, led_y-0.4, fil_z]) rotate([-90,0,0]) cylinder(d=fil_d, h=W/2-led_y+0.4);
}

module cutbox() translate([-5, sm_y+led_dy, -5]) cube([L+10, W, H+20]);

if (part=="base") base();
else if (part=="lid") lid();
else if (part=="print") { base(); translate([0, W+6, HL+lid_t]) mirror([0,0,1]) lid(); }
else if (part=="exploded") {
    color([0.92,0.92,0.95]) base();
    translate([0,0,10]) ghosts();
    color([0.92,0.92,0.95]) translate([0,0,30]) lid();
}
else if (part=="section") {
    color([0.85,0.85,0.9]) intersection() { base(); cutbox(); }
    color([0.7,0.75,0.85]) intersection() { lid(); cutbox(); }
    intersection() { ghosts(); cutbox(); }
}
else if (part=="lid_under") { translate([0,0,HL+lid_t]) mirror([0,0,1]) lid(); }
else {
    color([0.92,0.92,0.95]) base();
    ghosts();
    %lid();
}
