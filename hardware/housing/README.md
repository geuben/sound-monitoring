# Outdoor enclosure (3D-printed)

Parametric OpenSCAD housing for the sound-monitoring node — pole-mounted, fully
rain-exposed, with the SEN0232 microphone facing **down** through a protected
acoustic port. See [../../docs/adr/0010-enclosure.md](../../docs/adr/0010-enclosure.md).

Three printed parts (set `part=` in [enclosure.scad](enclosure.scad)):
- **base** — board cradles, acoustic port, pole-mount spine + strap ears, cable exit
- **lid** — overhanging rain hood with a wrap-around skirt and drip groove
- **raincap** — clip-on baffle under the port (side intake slots, blocks vertical rain)

## ⚠️ Measure before you print

Most dimensions are now **measured**. Still outstanding (flagged `[VERIFY]`):

| Variable | What to measure | Value |
|----------|-----------------|-------|
| `sen_len` / `sen_wid` | SEN0232 board length × width | **60.4 × 42.6** ✓ |
| `sen_thick` | SEN0232 PCB thickness | **1.7** ✓ |
| `sen_comp_h` | tallest SEN0232 component (excl. mic) | **5.8** ✓ |
| `mic_dia` / `mic_h` | mic diameter / height above PCB | **11 / 5.75** ✓ |
| `mic_off_x` / `mic_off_y` | mic centre (X=length, Y=width) | **4.8 / 20** ✓ |
| `d1_comp_h` | tallest D1 mini component (has headers) | **25** ✓ |
| `pole_dia` | the pole/post you'll mount on | **? (est 50)** |
| `cable_dia` | USB power cable outer diameter | **? (est 4.5)** |

D1 mini board size 34.2 × 25.6 is standard. The **25 mm header height drives the
box height** — trimming/omitting headers would make it ~16 mm shorter.

## Render

OpenSCAD GUI: open `enclosure.scad`, set `part`, F6 (render), File → Export → STL.

CLI (from this directory):
```bash
OSCAD=openscad   # or /Applications/OpenSCAD-2021.01.app/Contents/MacOS/OpenSCAD
for p in base lid raincap; do "$OSCAD" -o $p.stl -D "part=\"$p\"" enclosure.scad; done
# quick preview image:
"$OSCAD" -o preview.png --viewall --autocenter --imgsize=1200,900 -D 'part="all"' enclosure.scad
```
(Rendered STL/PNG files are gitignored — only the source `.scad` is committed.)

## Print settings (recommended)

- **Material**: PETG or ASA (UV + water resistance; avoid PLA outdoors)
- Walls ≥ 3 perimeters, 30–40% infill, 0.2 mm layers
- Orientation: base port-side **up**, lid roof **down**, cap as-is — no supports
- Print the rain cap and lid; do a **test print of just the mic-port area** first
  to check mic/port fit before committing to the full base

## Assembly

1. Seat the **SEN0232 mic-down** in its cradle. The mic (5.75 mm) nestles into the
   foam windscreen sitting in the port recess just above the through-hole — it does
   not protrude outside. Sound reaches it via the port + rain cap below.
2. Seat the **D1 mini** beside it, USB toward the cable exit.
3. Route the USB cable out the front exit (add a dab of sealant / a grommet).
4. Clip the **rain cap** under the port.
5. Close the **lid** and drive 4 self-tapping M3 screws into the base bosses.
6. Strap to the pole: concave spine against the pole, zip-ties / hose-clamp
   through the ear slots.

## Bill of materials (non-printed)

- 4 × M3 self-tapping screws (~8–10 mm)
- Foam windscreen disc (~`foam_dia`), or open-cell foam offcut
- 2 × UV-rated zip-ties or a small hose clamp
- Optional: silicone sealant / cable grommet, Gore-Tex vent patch
