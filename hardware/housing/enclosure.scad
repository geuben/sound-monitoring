// =============================================================================
// sound-monitoring outdoor enclosure (Phase: housing)
// Wemos D1 mini + DFRobot SEN0232 sound level meter.
//
// Deployment: pole-mounted, fully rain-exposed, boards side-by-side, sensor mic
// facing DOWN over an acoustic port on the underside. See ADR 0010.
//
// Render one part at a time by setting `part` below (or -D part=... on the CLI):
//   "base"    - tray with board cradles, acoustic port, pole mount, cable exit
//   "lid"     - overhanging rain hood that caps the base
//   "raincap" - small clip-on baffle under the acoustic port
//   "all"     - everything laid out flat (preview only, not for printing)
//
// !!! DIMENSIONS MARKED [VERIFY] ARE ESTIMATES — measure your parts and update !!!
// Especially the SEN0232 block: confirm board size, mic diameter/height, and mic
// position before printing.
// =============================================================================

part = "all";   // "base" | "lid" | "raincap" | "all"

$fn = 64;
eps = 0.01;          // tiny overlap to keep CSG clean

// ---- Wemos D1 mini ---------------------------------------------------------
d1_len        = 34.2;   // along X (well documented)
d1_wid        = 25.6;   // along Y
d1_thick      = 1.2;    // PCB thickness
d1_comp_h     = 25.0;   // measured: tall because of headers (drives box height —
                        //   trim/omit headers for a much more compact box)
d1_usb_w      = 9.0;    // [VERIFY] USB connector width
d1_usb_h      = 3.0;    // [VERIFY] USB connector height above PCB

// ---- DFRobot SEN0232 sound level meter (measured) --------------------------
sen_len       = 60.4;   // board length along X
sen_wid       = 42.6;   // board width along Y
sen_thick     = 1.7;    // PCB thickness
sen_comp_h    = 5.8;    // tallest component (excluding the mic)
mic_dia       = 11.0;   // microphone diameter
mic_h         = 5.75;   // mic protrusion above PCB (this faces DOWN)
// Mic position. NOTE axis mapping: user measured 20mm across the WIDTH and 4.8mm
// along the LENGTH; here X=length, Y=width, so they are swapped vs the raw notes.
mic_off_x     = 4.8;    // along length (X), near one short end
mic_off_y     = 20.0;   // across width (Y), ~centred on the 42.6mm

// ---- General fit / shell ---------------------------------------------------
clear         = 3.0;    // clearance around boards (each side)
gap_between    = 6.0;   // gap between the two boards along X
wall          = 2.6;    // side wall thickness
floor_t       = 2.4;    // base floor thickness
roof_t        = 2.4;    // lid roof thickness
corner_r      = 4.0;    // outer corner radius
// Height boards sit above the floor. The SEN0232 mounts MIC-DOWN, so this must
// exceed its tall components; the mic itself passes down through the acoustic port.
board_standoff = 8.0;

// ---- Acoustic port (underside, downward) -----------------------------------
port_dia      = mic_dia + 2.5;     // through-hole for the mic to see outside
foam_dia      = mic_dia + 6.0;     // recess to seat a foam windscreen disc
foam_recess_h = 4.0;               // depth of foam recess
drain_dia     = 2.5;               // small drain/vent holes around the port
drain_count   = 4;
drain_ring_r  = port_dia/2 + 6;

// ---- Lid / rain hood -------------------------------------------------------
overhang      = 7.0;    // how far the lid roof oversails the base walls (drip)
skirt_h       = 8.0;    // lid skirt that wraps down over the base wall (rain lip)
skirt_gap     = 0.4;    // clearance between skirt and base outer wall
drip_groove   = 1.2;    // drip-edge groove under the overhang

// ---- Fasteners (lid -> base) -----------------------------------------------
screw_d       = 3.2;    // M3 clearance in lid
boss_d        = 7.0;    // screw boss outer diameter in base
boss_pilot_d  = 2.7;    // self-tapping pilot in base boss

// ---- Pole mount ------------------------------------------------------------
pole_dia      = 50.0;   // [VERIFY] target pole/downpipe diameter
groove_depth  = 6.0;    // depth of the concave seat (cut into the back spine, NOT the wall)
rib_protrude  = groove_depth + 3;  // how far the back spine sticks out (keeps groove off the cavity)
ear_w         = 12.0;   // side ears beyond the box that carry the strap slots
zip_slot_w    = 9.0;    // zip-tie / strap slot width
zip_slot_h    = 3.5;    // zip-tie slot height

// ---- Cable exit ------------------------------------------------------------
cable_dia     = 4.5;    // [VERIFY] USB power cable outer diameter

// ===========================================================================
// Derived dimensions
// ===========================================================================
inner_l = clear + sen_len + gap_between + d1_len + clear;
inner_w = clear + max(sen_wid, d1_wid) + clear;
inner_h = board_standoff + max(sen_thick + sen_comp_h, d1_thick + d1_comp_h) + 3.0;

out_l = inner_l + 2*wall;
out_w = inner_w + 2*wall;

// Board placement origins (lower-left corner of each board, in inner coords)
sen_x = clear;
sen_y = clear + (max(sen_wid,d1_wid) - sen_wid)/2;
d1_x  = clear + sen_len + gap_between;
d1_y  = clear + (max(sen_wid,d1_wid) - d1_wid)/2;

// Acoustic port centre = under the sensor's mic
port_cx = wall + sen_x + mic_off_x;
port_cy = wall + sen_y + mic_off_y;

// ===========================================================================
// Helpers
// ===========================================================================
module rrect(l, w, r) {
    hull() for (sx=[r, l-r], sy=[r, w-r]) translate([sx, sy]) circle(r=r);
}

module rbox(l, w, h, r) {
    linear_extrude(h) rrect(l, w, r);
}

// Board support: 4 corner standoff posts the PCB rests on, plus short L-guides
// just outside each corner to stop it sliding. The lid holds it down from above.
module board_cradle(l, w, thick, h, post=3.0, guide=1.6) {
    gh = h + thick + 1.5;            // guides rise past the board edge
    for (cx=[0, l], cy=[0, w]) {
        translate([cx, cy, 0]) cylinder(h=h, d=post*2);   // standoff under the corner
        // L-guide hugging the outside of this corner
        let (ox = (cx == 0) ? -post-guide : post,
             oy = (cy == 0) ? -post-guide : post)
        translate([cx+ox, cy+oy, 0]) {
            cube([post+guide, guide, gh]);
            cube([guide, post+guide, gh]);
        }
    }
}

// Screw boss (solid; pilot subtracted later)
module boss(h) cylinder(h=h, d=boss_d);

// ===========================================================================
// BASE
// ===========================================================================
module base() {
    boss_positions = [
        [wall+corner_r, wall+corner_r],
        [out_l-wall-corner_r, wall+corner_r],
        [wall+corner_r, out_w-wall-corner_r],
        [out_l-wall-corner_r, out_w-wall-corner_r],
    ];
    difference() {
        union() {
            // outer shell: floor + perimeter walls
            difference() {
                rbox(out_l, out_w, floor_t + inner_h, corner_r);
                // hollow out the cavity above the floor
                translate([wall, wall, floor_t])
                    rbox(inner_l, inner_w, inner_h + eps, max(corner_r-wall,0.5));
            }
            // board cradles
            translate([wall+sen_x, wall+sen_y, floor_t])
                board_cradle(sen_len, sen_wid, sen_thick, board_standoff);
            translate([wall+d1_x, wall+d1_y, floor_t])
                board_cradle(d1_len, d1_wid, d1_thick, board_standoff);
            // mic chamber wall (rings the mic, guiding it to the port)
            translate([port_cx, port_cy, floor_t])
                difference() {
                    cylinder(h=board_standoff, r=foam_dia/2 + 1.6);
                    translate([0,0,-eps]) cylinder(h=board_standoff+2*eps, r=foam_dia/2);
                }
            // screw bosses
            for (p=boss_positions) translate([p[0], p[1], floor_t]) boss(inner_h);
            // pole-mount back spine + side ears (carry the strap slots)
            pole_mount_add();
        }
        // ---- subtractions ----
        // acoustic port through the floor + foam recess
        translate([port_cx, port_cy, -eps]) {
            cylinder(h=floor_t + 2*eps, d=port_dia);                 // through-hole
            translate([0,0,floor_t]) cylinder(h=foam_recess_h, d=foam_dia); // foam seat (from inside)
        }
        // drain / vent holes ringing the port
        for (i=[0:drain_count-1])
            rotate([0,0,i*360/drain_count])
                translate([drain_ring_r, 0, 0] + [port_cx,port_cy,0] - [0,0,eps])
                    cylinder(h=floor_t+2*eps, d=drain_dia);
        // screw pilots in bosses
        for (p=boss_positions) translate([p[0], p[1], floor_t])
            cylinder(h=inner_h+eps, d=boss_pilot_d);
        // cable exit: hole through the front wall (y=out_w) low down for downward run
        translate([d1_x+wall+d1_len/2, out_w - wall/2, floor_t + cable_dia/2 + 1])
            rotate([90,0,0]) cylinder(h=wall*2, d=cable_dia, center=true);
        // pole-mount subtractions: concave groove + strap slots
        pole_mount_sub();
    }
}

// Back spine across the box width (protruding behind y=0) + side ears for slots.
// The ears sit outboard of the box so their strap slots never breach the cavity.
module pole_mount_add() {
    h = floor_t + inner_h;
    translate([0, -rib_protrude, 0])            cube([out_l, rib_protrude+eps, h]);
    translate([-ear_w, -rib_protrude, 0])       cube([ear_w+eps, rib_protrude+eps, h]);
    translate([out_l-eps, -rib_protrude, 0])    cube([ear_w+eps, rib_protrude+eps, h]);
}

module pole_mount_sub() {
    h = floor_t + inner_h;
    R = pole_dia/2;
    // concave vertical groove cut into the spine's outer face; stays within the rib
    // (deepest point reaches y = -rib_protrude+groove_depth, i.e. short of y=0).
    translate([out_l/2, -rib_protrude + groove_depth - R, -eps])
        cylinder(h=h + 2*eps, r=R);
    // strap slots through each ear (Y-through), at two heights
    for (ex = [-ear_w/2, out_l + ear_w/2])
        for (ez = [h*0.25, h*0.75])
            translate([ex - zip_slot_w/2, -rib_protrude-eps, ez - zip_slot_h/2])
                cube([zip_slot_w, rib_protrude + 2*eps, zip_slot_h]);
}

// ===========================================================================
// LID (rain hood)
// ===========================================================================
module lid() {
    ll = out_l + 2*overhang;
    lw = out_w + 2*overhang;
    skirt_wall  = 2.0;
    sk_in_l = out_l + 2*skirt_gap;          // clears the base outer wall
    sk_in_w = out_w + 2*skirt_gap;
    sk_out_l = sk_in_l + 2*skirt_wall;       // skirt wraps OUTSIDE the base wall
    sk_out_w = sk_in_w + 2*skirt_wall;
    boss_positions = [
        [wall+corner_r, wall+corner_r],
        [out_l-wall-corner_r, wall+corner_r],
        [wall+corner_r, out_w-wall-corner_r],
        [out_l-wall-corner_r, out_w-wall-corner_r],
    ];
    difference() {
        union() {
            // roof plate (oversailing on all sides => drip overhang)
            translate([-overhang, -overhang, 0]) rbox(ll, lw, roof_t, corner_r+overhang);
            // downward skirt ring wrapping the base wall (rain lip / labyrinth)
            translate([-(sk_out_l-out_l)/2, -(sk_out_w-out_w)/2, -skirt_h])
                difference() {
                    rbox(sk_out_l, sk_out_w, skirt_h+eps, corner_r+skirt_wall);
                    translate([skirt_wall, skirt_wall, -eps])
                        rbox(sk_in_l, sk_in_w, skirt_h+3*eps, corner_r);
                }
        }
        // screw holes through the roof into the base bosses
        for (p=boss_positions) translate([p[0], p[1], -skirt_h-eps])
            cylinder(h=roof_t+skirt_h+2*eps, d=screw_d);
        // drip groove: a thin ring cut up into the underside near the overhang edge
        translate([-overhang+3, -overhang+3, -eps])
            difference() {
                rbox(ll-6, lw-6, drip_groove+eps, corner_r);
                translate([1.5, 1.5, -eps]) rbox(ll-6-3, lw-6-3, drip_groove+3*eps, corner_r);
            }
    }
}

// ===========================================================================
// RAIN CAP (clips under the acoustic port; sound in from the sides, rain blocked)
// ===========================================================================
module raincap() {
    cap_outer = foam_dia + 7;
    cap_h = 7;
    slot_h = 3;
    difference() {
        union() {
            cylinder(h=2, d=cap_outer);                       // bottom disc
            translate([0,0,2]) cylinder(h=cap_h-2, d=cap_outer); // side wall
            // snap pegs to grip the port boss (printed thin, flex to clip)
        }
        // hollow
        translate([0,0,2]) cylinder(h=cap_h, d=cap_outer-2.4);
        // side intake slots (sound in, rain out)
        for (i=[0:5]) rotate([0,0,i*60])
            translate([cap_outer/2, 0, 2 + (cap_h-2)/2])
                cube([wall*2, cap_outer*0.5, slot_h], center=true);
    }
}

// ===========================================================================
// Render selector
// ===========================================================================
if (part == "base")    base();
else if (part == "lid")     lid();
else if (part == "raincap") raincap();
else {
    base();
    translate([0, out_w + 25, 0]) lid();
    translate([out_l + 25, 0, 0]) raincap();
}
