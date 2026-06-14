# ADR 0010 — Outdoor enclosure (3D-printed housing)

- Status: Accepted (first pass — needs measurement + a test print)
- Date: 2026-06-14

## Context
The node must be deployed outdoors to monitor roadside motorcycle noise:
pole-mounted, fully rain-exposed, while still letting the SEN0232 microphone
hear the street. It houses the Wemos D1 mini and the SEN0232 board.

## Decision
A **parametric OpenSCAD** model (`hardware/housing/enclosure.scad`) producing
three printed parts: **base**, **lid** (rain hood), and a small **rain cap**.

- **Parametric** so every part dimension is a top-level variable — important
  because several part sizes are *estimates* flagged `[VERIFY]` until measured.
  Text-based CAD also version-controls cleanly alongside the firmware.
- **Boards side-by-side** on standoff cradles; the **SEN0232 mounts mic-down**
  over a **downward acoustic port** so rain can't fall onto the mic.
- **Weather strategy** (fully exposed): overhanging lid with a drip groove; a
  skirt that wraps the base seam (rain labyrinth, no gasket needed); the acoustic
  port faces down with a foam-windscreen recess, drain/vent holes, and a clip-on
  **rain cap** whose intake slots face sideways (sound in, vertical rain out).
- **Pole mount**: a concave vertical groove cut into a protruding **back spine**
  (kept clear of the interior) plus **side ears with strap slots** for zip-ties /
  a hose-clamp around the pole.
- **Cable**: a downward exit on the front for the USB power lead.
- **Fasteners**: lid screws into self-tapping bosses in the base.

## Material / print
PETG or ASA recommended (UV + water resistance; PLA degrades outdoors). Print the
base port-side up, the lid roof-down, the cap as-is. No supports needed by design.

## Consequences
- The geometry could not be rendered in the build sandbox (OpenSCAD's macOS build
  needs a GUI/WindowServer session). It is rendered/verified on the user's machine;
  iterate from a test print.
- All `[VERIFY]` dimensions (esp. SEN0232 board size, mic diameter/height/position,
  pole diameter, cable diameter) must be measured before printing — see
  `hardware/housing/README.md`.
- Not a sealed IP-rated box: it's rain-shedding, not waterproof. A Gore-Tex vent
  patch or conformal-coating the boards can be added if needed.

## Alternatives considered
- **Off-the-shelf IP65 box + drilled port**: faster, more waterproof, but bulky,
  ugly to mount on a pole, and the acoustic port still needs designing — a custom
  print fits the boards and the downward-mic concept better.
- **Fully sealed + Gore-Tex membrane mic port**: best weatherproofing but membranes
  attenuate/colour the signal and complicate calibration; revisit if water ingress
  proves a problem.
