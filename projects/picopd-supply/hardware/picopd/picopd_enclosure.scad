// SPDX-License-Identifier: CC-BY-SA-4.0
// =====================================================================
//  PicoPD Pro mini bench supply - enclosure (base + lid)
//  OpenSCAD 2021.01+.  Units: mm.
//
//  Render one part:  openscad -D 'part="base"' -o base.stl picopd_enclosure.scad
//  part = "base" | "lid" | "assembly" | "exploded" | "print"
//
//  Frame: X runs along the case, 0 = outer face of the rear (USB-C) wall.
//         Y = 0 on the centre line.  Z = 0 under the base.
//
//  Values marked  [MEASURE]  are guesses. Check them with calipers on your
//  own parts before printing; everything else follows from them.
//  Values marked  [CAD]  come from CentyLab's KiCad/STEP/dimension PDF.
// =====================================================================

part = "assembly";
oled = false;   // true = OLED variant lid (same base). CLI: -D oled=true
encoder = false; // rotary encoder lid variant: COMING SOON (CLI: -D encoder=true)
assert(!encoder, "The rotary encoder lid is coming soon; render with encoder=false for now.");
$fn = 48;

// ---------------- PicoPD Pro  [CAD] ----------------
pd_l   = 51.05;   // board length (dimension PDF)
pd_w   = 20.57;   // board width
pd_t   = 1.60;    // board thickness
pd_hole_usb_dx = 2.05;   // USB-end holes: distance from USB edge
pd_hole_usb_dy = 6.00;   // +/- from centre line (12.00 apart), dia 1.6
pd_hole_far_dx = 2.60;   // far-end holes: distance from far edge
pd_hole_far_dy = 5.725;  // +/- (11.45 apart), dia 2.1 (hidden by Super Mini)
pd_hole_d      = 1.60;
pd_parts_h     = 3.16;   // tallest part above board top (USB-C shell)
usb_w   = 8.94;          // USB-C receptacle width
usb_h   = 3.16;          // shell height above board top
usb_over= 1.24;          // receptacle sticks out past the board edge

// ---------------- ESP32-C3 Super Mini Plus ----------------
sm_l   = 22.52;   // [CAD-ish] vendor drawing
sm_w   = 18.00;
sm_t   = 1.00;    // [MEASURE] PCB thickness
sm_under = 3.30;  // [MEASURE] tallest part on its component side (its USB-C)
sm_over  = 5.00;  // how far its antenna end sticks out past the PicoPD
tape_t   = 1.00;  // foam tape between the boards
led_from_ant = 8.2;  // LED centre, distance from antenna end (v4.2: from Andrew's board photo; was a 10.0 guess)
led_dy       = 5.2;  // LED centre, distance from SM centre line toward its wire/LED edge (v4.2: from photo)
pipe_side    = -1;   // v4.2: once the stack is flipped into the base the LED is on the -Y side (same side as the
                     // 4 board wires), so the light pipe now exits the -Y wall. v4.1 and earlier had it on +Y, the wrong side.

// ---------------- XT30 female (XT30U-F) ----------------
xt_w   = 10.20;   // [MEASURE] face width (lies horizontal)
xt_h   =  5.20;   // [MEASURE] face height
xt_L   = 10.00;   // [MEASURE] body length, front face to rear of housing
xt_cup =  3.50;   // solder cups + wire bend behind the housing
xt_protrude = 1.0;// how far the face stands proud of the front wall
xt_zc  =  8.00;   // centre height above the inside floor

// ---------------- 0.91in 128x32 SSD1306 OLED (generic 4-pin I2C module), OLED variant only ----------------
oled_pcb   = [38.0, 12.0, 1.0];  // [MEASURE] module PCB length, width, thickness
oled_glass = [30.0, 11.5, 1.4];  // [MEASURE] glass panel on top of the PCB
oled_glass_end = 1.0;            // [MEASURE] glass to the PCB end AWAY from the 4 pins
oled_aa    = [22.4, 5.6];        // active (lit) area, from the SSD1306 0.91in panel spec
oled_aa_dx = 0.0;                // [MEASURE] active-area centre offset from glass centre (+ toward pins)
oled_x0    = 9.5;                // pin end of the module PCB, from the case rear outer face
oled_lip   = 0.6;                // lid skin left over the glass edges (the window border)

// ---------------- Case ----------------
wall    = 1.80;
rear_w  = 2.00;   // rear wall (USB-C side)
floor_t = 1.60;
lid_t   = oled ? 2.40 : 1.60;   // OLED lid is 0.8 mm thicker so the module sits mostly inside it
side_gap= 0.35;   // board to wall, each side
end_gap = 0.20;   // USB edge of board to rear wall
inner_h = 12.0;   // floor top to lid underside: ~1.9 mm over the USB-C, ~4 mm over flat board areas for the output wires and fuse
corner_r= 2.5;
fit     = 0.15;   // print clearance for lid lip
lip_d   = 1.6;    // lid lip depth
preload = 0.15;   // lid clamp interference on boards
key_gap  = 0.8;    // v4.4 (0.5 in v4.3): extra gap between the lid's U-slot key and the top of the USB-C opening
clamp_trim = 1.0; // v4.1: far-end lid clamps shortened. Printed v4 with the boards taped in sat ~1-1.5 mm higher
                  // than designed (foam tape/Super Mini stack), so the clamps held the lid open. Tune to your tape.
fil_d   = 1.75;   // light pipe = clear PLA/PETG filament
usb_plug_recess = [12.4, 6.8, 1.0]; // outer pocket so fat cable overmolds seat fully

// ---------------- Derived positions ----------------
pd_z   = sm_under + sm_t + tape_t;            // PicoPD underside above floor (5.3)
pd_x0  = rear_w + end_gap;                    // USB edge of PicoPD
pd_x1  = pd_x0 + pd_l;                        // far edge
sm_x1  = pd_x1 + sm_over;                     // antenna end of Super Mini
sm_x0  = sm_x1 - sm_l;
xt_in  = xt_L - xt_protrude - wall;           // housing length inside the case
xi1    = sm_x1 + 2.0 + xt_cup + xt_in;        // inner face of front wall
L      = xi1 + wall;
Wi     = pd_w + 2*side_gap;
W      = Wi + 2*wall;
H      = floor_t + inner_h;                   // base height
Z0     = floor_t;                             // inside floor level
pd_top = Z0 + pd_z + pd_t;
led_x  = sm_x1 - led_from_ant;
fil_z  = Z0 + 1.10;
xt_x0  = xi1 - xt_in;                         // rear of XT30 housing
boss_x = xi1 - 3.2;
boss_y = Wi/2 - 2.7;

echo(str("CASE OUTSIDE  L=", L, "  W=", W, "  H=", H + lid_t));
echo(str("PicoPD underside z=", Z0+pd_z, "  top z=", pd_top, "  parts top z=", pd_top+pd_parts_h));

// =====================================================================
module rrect(l, w, r, h) {            // rounded rectangle slab, corner at origin, centred in Y
    translate([0, -w/2, 0]) hull() for (x=[r, l-r], y=[r, w-r]) translate([x, y, 0]) cylinder(r=r, h=h);
}
module shell_outer() {                 // outer body with a 0.4 mm anti-elephant-foot chamfer
    hull() {
        translate([0.4, 0, 0]) rrect(L-0.8, W-0.8, corner_r-0.4, 0.01);
        translate([0, 0, 0.4]) rrect(L, W, corner_r, H-0.4);
    }
}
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
            // PicoPD posts at the two USB-end holes, with locating pins
            for (s=[-1,1]) translate([pd_x0+pd_hole_usb_dx, s*pd_hole_usb_dy, Z0-0.01]) {
                cylinder(d=3.6, h=pd_z+0.01);
                cylinder(d=pd_hole_d-0.25, h=pd_z+pd_t-0.2);
                translate([0,0,pd_z+pd_t-0.2]) cylinder(d1=pd_hole_d-0.25, d2=0.8, h=0.4);
            }
            // Super Mini corner pads (2x2) each with an L-shaped locating lip outside the corner
            // v4.1: no pad at the inner corner on the -Y side (sx=-1, sy=-1). The 4
            // board-to-board wires run along that side of the Super Mini and Andrew had to snip it off.
            for (sx=[-1,1], sy=[-1,1]) if (!(sx<0 && sy<0)) {
                cx = (sx<0) ? sm_x0 : sm_x1;      // corner of the Super Mini outline
                cy = sy*sm_w/2;
                translate([cx - (sx>0?2:0), cy - (sy>0?2:0), Z0-0.01]) cube([2, 2, sm_under+0.01]);
                // lip: 0.4 clearance, 0.8 thick, 3 long each way, 1 mm above the pad
                translate([cx + (sx>0?0.4:-1.2), cy + (sy>0?-2.6:-1.2), Z0-0.01]) cube([0.8, 3.8, sm_under+1.0]);
                translate([cx + (sx>0?-2.6:-0.4), cy + (sy>0?0.4:-1.2), Z0-0.01]) cube([3.0, 0.8, sm_under+1.0]);
            }
            // light-pipe rib: holds the filament in an open-top channel
            pipe_mirror() translate([led_x-1.7, led_y_world()-1.5, Z0-0.01]) cube([3.4, Wi/2-led_y_world()+1.5+0.01, 1.30]);
            // XT30 cradle (floor block + cheeks)
            translate([xt_x0, -(xt_w/2+0.15+1.2), Z0-0.01])
                cube([xt_in+0.01, xt_w+0.3+2.4, xt_zc - xt_h/2 - 0.15 + 0.01]);
            for (s=[-1,1]) translate([xt_x0, s>0 ? xt_w/2+0.15 : -(xt_w/2+0.15+1.2), Z0-0.01])
                cube([xt_in+0.01, 1.2, xt_zc + xt_h/2 + 0.01]);
            // M2 screw bosses for the lid (front corners)
            for (s=[-1,1]) translate([boss_x, s*boss_y, Z0-0.01]) cylinder(d=5.0, h=inner_h+0.01);
        }
        // USB-C opening + outer plug recess
        translate([-1, 0, Z0+pd_z+pd_t+usb_h/2]) rotate([0,90,0])
            linear_extrude(rear_w+2) offset(r=1.0) square([usb_h+0.6-2, usb_w+0.6-2], center=true);
        translate([-0.01, 0, Z0+pd_z+pd_t+usb_h/2]) rotate([0,90,0])
            linear_extrude(usb_plug_recess[2]+0.01) offset(r=2.0) square([usb_plug_recess[1]-4, usb_plug_recess[0]-4], center=true);
        // v4: open the USB-C cutout and its plug recess through the top of the rear wall (U-slot).
        // v3 left a ~0.1 mm strip over the recess that had to be bridged and printed badly; the lid key closes the top now.
        translate([-1, -(usb_w+0.6)/2, Z0+pd_z+pd_t+usb_h/2]) cube([rear_w+2, usb_w+0.6, H]);
        translate([-0.01, -usb_plug_recess[0]/2, Z0+pd_z+pd_t+usb_h/2]) cube([usb_plug_recess[2]+0.01, usb_plug_recess[0], H]);
        // XT30 opening in front wall
        translate([xt_x0-0.01, 0, Z0+xt_zc]) rotate([0,90,0])
            linear_extrude(L) xt30_profile(0.15);
        // light pipe: open channel in the rib + hole through side wall and lip
        pipe_mirror() translate([led_x, led_y_world()-1.0, fil_z]) rotate([-90,0,0]) cylinder(d=fil_d+0.15, h=W);
        pipe_mirror() translate([led_x-(fil_d+0.15)/2, led_y_world()-1.0, fil_z]) cube([fil_d+0.15, Wi/2-led_y_world()+1, 3]);
        // 45 deg pocket under the LED so the cut filament end can face up
        pipe_mirror() translate([led_x, led_y_world()-1.0, fil_z]) rotate([45,0,0]) translate([-1.1,-1.1,0]) cube([2.2, 2.2, 3]);
        // side vents beside the PD MOSFETs (both sides)
        for (s=[-1,1], i=[0:4]) translate([pd_x0+5+i*2.8, s*W/2, Z0+pd_z+pd_t+1.0]) rotate([90,0,0])
            translate([0,0,-3]) linear_extrude(6) hull() for (z=[0, 3.2]) translate([0, z]) circle(d=1.3);
        // v4: no rear lid-tongue slot. The wall above the USB-C is now open (U-slot), so the lid key
        // below fills it and locates the lid at this end instead.
        // screw pilot holes for M2 self-tapping screws
        for (s=[-1,1]) translate([boss_x, s*boss_y, Z0+1.0]) cylinder(d=1.7, h=inner_h);
        // rubber-foot recesses (8 mm bumpers)
        for (x=[7, L-7], s=[-1,1]) translate([x, s*(W/2-5.4), -0.01]) cylinder(d=8.3, h=0.61);
        // pin-1 / USB-side marking on the underside
        translate([10, 0, -0.01]) linear_extrude(0.41) mirror([0,1,0]) rotate(-90)
            text("5A  3.3-21V PPS", size=2.4, halign="center", valign="center");
    }
}
// v4.3 lid lettering: printed v4 text (0.4 mm deep, 4 mm) blobbed on a textured bed and the B read as an 8.
// Now bigger, 0.6 mm deep (3 layers at 0.2), strokes widened 0.12 mm each side so they come out ~0.9 mm wide.
label_depth = 0.6;
module label(t, size) linear_extrude(label_depth+0.01) offset(delta=0.12)
    text(t, size=size, spacing=1.1, halign="center", valign="center", font="Liberation Sans:style=Bold");
function led_y_world() = led_dy;
module pipe_mirror() { if (pipe_side < 0) mirror([0,1,0]) children(); else children(); }  // light-pipe features are drawn on +Y
function oled_glass_x0() = oled_x0 + oled_pcb[0] - oled_glass_end - oled_glass[0];
function oled_pcb_pocket_x0() = oled_x0 - 0.3;
function oled_aa_cx()    = oled_glass_x0() + oled_glass[0]/2 - oled_aa_dx;
// how far the module hangs below the lid underside (glass + PCB minus what fits inside the lid)
function oled_hang()     = max(0.4, oled_glass[2] + oled_pcb[2] - (lid_t - oled_lip));
if (oled) echo(str("OLED bottom z=", H - oled_hang(), "  (PicoPD parts top z=", Z0+pd_z+pd_t+pd_parts_h, ", buttons ~", Z0+pd_z+pd_t+2.75, ")"));

// ---------------- LID ----------------
module lid() {
    // built upside down in final position (z = H .. H+lid_t); see "print" for print orientation
    difference() {
        union() {
            translate([0,0,H]) rrect(L, W, corner_r, lid_t);
            // locating lip, with gaps for the screw bosses
            difference() {
                translate([rear_w+fit, 0, H-lip_d]) rrect(xi1-rear_w-2*fit, Wi-2*fit, 0.6, lip_d+0.01);
                translate([rear_w+fit+1.2, 0, H-lip_d-1]) rrect(xi1-rear_w-2*fit-2.4, Wi-2*fit-2.4, 0.3, lip_d+2);
                for (s=[-1,1]) translate([boss_x, s*boss_y, H-lip_d-1]) cylinder(d=5.6, h=lip_d+1);
                // v4: notch over the XT30 end. In v3 the front band of this lip landed on the XT30 cradle
                // cheeks (top 0.2 mm above the lip's underside) and on the XT30 itself, so the lid could not seat at that end.
                translate([xt_x0, -(xt_w/2+0.15+1.2+0.4), H-lip_d-1]) cube([xi1, xt_w+0.3+2.4+0.8, lip_d+1]);
                // v4.4: notch over the USB-C end too. The rim's rear band crossed right over the USB-C shell, which sticks
                // out past the board edge, with only ~0.3 mm to spare; on Andrew's print the shell sat higher and held the lid up.
                translate([-1, 0-(usb_w/2+0.6), H-lip_d-1]) cube([rear_w+fit+1.2+1.01, usb_w+1.2, lip_d+1]);
            }
            // rear tongue into the rear-wall slot
            // v4: key that drops into the open top of the USB-C U-slot (replaces the old rear tongue).
            // It closes the top of the USB-C opening, behind the plug recess, with fit side clearance.
            translate([usb_plug_recess[2]+fit, -(usb_w+0.6)/2+fit, Z0+pd_z+pd_t+usb_h/2+(usb_h+0.6)/2+key_gap]) cube([rear_w-usb_plug_recess[2]+0.01, usb_w+0.6-2*fit, H-(Z0+pd_z+pd_t+usb_h/2+(usb_h+0.6)/2+key_gap)+0.02]);
            // clamp tubes over the two FAR PicoPD holes (press PicoPD + tape + Super Mini onto the floor pads)
            // v2: the USB-end tubes were removed. At y = +/-6 they overlapped the 8.94 mm USB-C shell
            // and pushed the lid up. The USB end is held by the base pins plus the rear-wall cutout
            // around the receptacle, and by a light pad on top of the USB-C shell below.
            for (s=[-1,1])
                translate([pd_x1-pd_hole_far_dx, s*pd_hole_far_dy, pd_top-preload+clamp_trim])
                    difference() { cylinder(d=3.4, h=H-pd_top+preload-clamp_trim+0.01); translate([0,0,-1]) cylinder(d=1.9, h=2.5); }
            // v4.4: the light pad over the USB-C shell is gone (with v4.3's 0.6 mm gap it held nothing down).
            // OLED fence: locates the module PCB under the lid (open at the pin end for the wires)
            if (oled) difference() {
                translate([oled_x0-0.3-0.8, -(oled_pcb[1]/2+0.3+0.8), H-oled_hang()-0.01]) cube([oled_pcb[0]+0.6+1.6, oled_pcb[1]+0.6+1.6, oled_hang()+0.02]);
                translate([oled_x0-0.3, -(oled_pcb[1]/2+0.3), H-oled_hang()-1]) cube([oled_pcb[0]+0.6, oled_pcb[1]+0.6, oled_hang()+2]);
                translate([oled_x0-2, -(oled_pcb[1]/2-1.0), H-oled_hang()-1]) cube([3, oled_pcb[1]-2.0, oled_hang()+2]);
            }
            // XT30 hold-down rib
            // v4.5: 0.6 mm shorter (rib_trim). On Andrew's v4.4 print it held the lid ~0.5 mm open at the XT30 end.
            translate([xt_x0+0.5, -(xt_w/2-0.8), Z0+xt_zc+xt_h/2+0.15-preload+rib_trim])
                cube([xt_in-0.5-fit, xt_w-1.6, H-(Z0+xt_zc+xt_h/2+0.15)+preload-rib_trim+0.01]);
        }
        // counterbored M2 clearance holes
        for (s=[-1,1]) translate([boss_x, s*boss_y, 0]) {
            translate([0,0,H-1]) cylinder(d=2.3, h=lid_t+2);
            translate([0,0,H+lid_t-0.9]) cylinder(d=4.2, h=1);
        }
        // small top vent grille over the hot end (MOSFETs at ~10.8 mm from USB edge); OLED lid has none
        if (!oled) for (i=[0:3]) translate([pd_x0+6+i*2.6, 0, H-1]) linear_extrude(lid_t+2) rotate(90) slot(10, 1.2);
        // OLED glass pocket (from underneath) and viewing window with a 45 deg chamfer on top
        if (oled) {
            translate([oled_glass_x0()-0.2, -(oled_glass[1]/2+0.2), H-0.01]) cube([oled_glass[0]+0.4, oled_glass[1]+0.4, lid_t-oled_lip+0.01]);
            translate([oled_pcb_pocket_x0(), -(oled_pcb[1]/2+0.3), H-0.01]) cube([oled_pcb[0]+0.6, oled_pcb[1]+0.6, max(0.01, lid_t-oled_lip-oled_glass[2])+0.01]);
            translate([oled_aa_cx(), 0, H+lid_t-oled_lip-0.01]) hull() {
                cube([oled_aa[0]+1.0, oled_aa[1]+1.0, 0.02], center=true);
                translate([0,0,oled_lip+0.02]) cube([oled_aa[0]+1.0+2*oled_lip, oled_aa[1]+1.0+2*oled_lip, 0.02], center=true);
            }
        }
        // label debossed on top
        // OLED lid: runs along the long edge beside the window, where the lid is full thickness
        translate([oled ? oled_aa_cx() : L/2+6, oled ? -9.3 : 0, H+lid_t-label_depth]) label("TinyBench", oled ? 3.6 : 5.5);
        // polarity marks beside the XT30
        translate([L-4.0, xt_w/2-1.5, H+lid_t-0.4]) linear_extrude(0.5) text("+", size=3, halign="center", valign="center");
        translate([L-4.0, -(xt_w/2-1.5), H+lid_t-0.4]) linear_extrude(0.5) text("-", size=3, halign="center", valign="center");
    }
}

// ---------------- Reference parts (for views only) ----------------
module ghosts() {
    color([0.1,0.45,0.2]) difference() {
        translate([pd_x0, -pd_w/2, Z0+pd_z]) cube([pd_l, pd_w, pd_t]);
        for (s=[-1,1]) {
            translate([pd_x0+pd_hole_usb_dx, s*pd_hole_usb_dy, 0]) cylinder(d=pd_hole_d, h=50);
            translate([pd_x1-pd_hole_far_dx, s*pd_hole_far_dy, 0]) cylinder(d=2.1, h=50);
        }
    }
    if (oled) {
        color([0.1,0.1,0.15]) translate([oled_x0, -oled_pcb[1]/2, H+lid_t-oled_lip-oled_glass[2]-oled_pcb[2]]) cube([oled_pcb[0], oled_pcb[1], oled_pcb[2]]);
        color([0.15,0.3,0.6]) translate([oled_glass_x0(), -oled_glass[1]/2, H+lid_t-oled_lip-oled_glass[2]]) cube([oled_glass[0], oled_glass[1], oled_glass[2]]);
        color([0.9,0.95,1]) translate([oled_aa_cx()-oled_aa[0]/2, -oled_aa[1]/2, H+lid_t-oled_lip]) cube([oled_aa[0], oled_aa[1], 0.05]);
    }
    color("silver") translate([pd_x0-usb_over, -usb_w/2, pd_top]) cube([7.35, usb_w, usb_h]);
    color([0.15,0.15,0.15]) translate([pd_x0+8.5, -3.5, pd_top]) cube([5, 7, 1.0]);       // MOSFET area
    color([0.15,0.15,0.15]) translate([pd_x0+34, -3.5, pd_top]) cube([7, 7, 1.0]);        // RP2040
    color([0.1,0.2,0.6]) translate([sm_x0, -sm_w/2, Z0+sm_under]) cube([sm_l, sm_w, sm_t]);
    color([0.9,0.9,0.9]) translate([sm_x1-4, -sm_w/2+3, Z0+sm_under-1.0]) cube([3, 12, 1.0]); // ceramic antenna
    pipe_mirror() color([1,0.2,0.8]) translate([led_x-1, led_dy-1, Z0+sm_under-0.9]) cube([2,2,0.9]);     // WS2812
    color([1,0.9,0.6,0.8]) translate([0,0,Z0]) translate([sm_x0, -sm_w/2, sm_under+sm_t]) cube([sm_l-sm_over, sm_w, tape_t]);
    color([0.2,0.2,0.2]) translate([xt_x0-2.2, -2.2, Z0+xt_zc-1.1]) cube([2.2, 4.4, 2.2]);   // SMBJ33A TVS across the XT30 solder cups
    color([0.95,0.85,0.1]) translate([xt_x0, -xt_w/2, Z0+xt_zc-xt_h/2]) cube([xt_L, xt_w, xt_h]);
    pipe_mirror() color([0.85,0.95,1.0]) translate([led_x, led_dy-0.4, fil_z]) rotate([-90,0,0]) cylinder(d=fil_d, h=W/2-led_dy+0.4);
}

module cutbox() translate([-5, 4, -5]) cube([L+10, W, H+20]);

if (part=="base") base();
else if (part=="lid") lid();
else if (part=="print") { base(); translate([0, W+6, H+lid_t]) mirror([0,0,1]) lid(); }
else if (part=="exploded") {
    color([0.92,0.92,0.95]) base();
    translate([0,0,8]) ghosts();
    color([0.92,0.92,0.95]) translate([0,0,26]) lid();
}
else if (part=="section") {   // cut along y = 4 (through a post, pins and the LED path)
    color([0.85,0.85,0.9]) intersection() { base(); cutbox(); }
    color([0.7,0.75,0.85]) intersection() { lid(); cutbox(); }
    intersection() { ghosts(); cutbox(); }
}
else { // assembly
    color([0.92,0.92,0.95]) base();
    ghosts();
    %lid();
}
