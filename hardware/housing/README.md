# Outdoor enclosure (3D-printed)

Parametric OpenSCAD housing for the sound-monitoring node — pole-mounted, fully
rain-exposed, with the SEN0232 microphone facing **down** through a protected
acoustic port. See [../../docs/adr/0010-enclosure.md](../../docs/adr/0010-enclosure.md).

Three printed parts (set `part=` in [enclosure.scad](enclosure.scad)):
- **base** — board cradles, acoustic port, pole-mount spine + strap ears, cable exit
- **lid** — overhanging rain hood with a wrap-around skirt and drip groove
- **raincap** — clip-on baffle under the port (side intake slots, blocks vertical rain)

## ⚠️ Measure before you print

The model is built from estimates flagged `[VERIFY]` in the `.scad`. Confirm these
with calipers and update the variables at the top of [enclosure.scad](enclosure.scad):

| Variable | What to measure | Est. |
|----------|-----------------|------|
| `sen_len` / `sen_wid` | SEN0232 board length × width | 42 × 32 |
| `sen_thick` | SEN0232 PCB thickness | 1.6 |
| `sen_comp_h` | tallest SEN0232 component (excl. mic) | 6 |
| `mic_dia` | microphone (incl. foam) diameter | 10 |
| `mic_h` | mic height above the PCB (this faces down) | 12 |
| `mic_off_x` / `mic_off_y` | mic centre position on the board | 21 / 16 |
| `d1_comp_h` | tallest D1 mini component | 4 |
| `pole_dia` | the pole/post you'll mount on | 50 |
| `cable_dia` | USB power cable outer diameter | 4.5 |

(D1 mini board size 34.2 × 25.6 is standard and should be fine.)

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

1. Seat the **SEN0232 mic-down** in its cradle; the mic passes through the port,
   tip sitting inside the rain cap. Drop a foam windscreen disc into the recess.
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
