# B "Pop idol" — Blockout (step 1) notes

## Source / provenance

- Built with `ps2_B_blockout.py` in headless Blender 5.3.0
  (`Blender -b --factory-startup --python ps2_B_blockout.py -- --blend ... --render --out ...`).
  The script clears the scene and builds everything from nothing; step 2 extends it.
- The spec file `ps2_character_spec.md` was **absent** from
  `.orch/in/artifacts/` in this run (the folder was empty), so every
  number below is taken from the task brief itself. B's skin tone is a
  warm light peach (sRGB 0.93, 0.74, 0.61); no clothing colours exist
  yet at blockout, so the body uses one Skin material plus a red
  HeadGuide material. If the spec file reappears with different
  colours, re-run after changing the two `make_material` calls.
- No new folders were added on the Mac and no `dancer_*.blend` files
  were touched. Copies were also attempted in
  `/Volumes/Storage/paperclip-3d/blender/` (see "Delivery" below).

## Scene contents

- 15 separate body meshes: Head, Neck, Torso, UpperArm.L/.R,
  Forearm.L/.R, Hand.L/.R, Thigh.L/.R, Shin.L/.R, Foot.L/.R.
  No clothing, hair, gear, UVs, rig, or parent empty (those are
  steps 2–3).
- Limbs and torso: 6- or 8-sided tapered elliptical cylinders built
  with bmesh (ring extrusion/bridging, fan caps). Head and feet:
  8-sided tapered cylinders. Hands: mitten blocks with one thumb
  wedge, no fingers. No Subdivision Surface, no sculpting, no
  one-piece mesh.
- Camera rig: `CameraRig` empty at (0, 0, 0.83) with ortho cameras
  Cam_Front, Cam_ThreeQuarter (front-left, 45°), Cam_Side
  (character's left, +X), Cam_Back. Sun `KeyLight` + light-grey world.
- Head guides: `HeadGuide_1`…`HeadGuide_8`, thin lines at
  z = 0, h, 2h, …, 7h (h = head height); hidden in renders except
  the proportions preview.
- Materials: Principled BSDF, Roughness 0.85, Specular IOR Level 0.1.
  Flat (hard) shading on every polygon.
- Pose: A-pose, arms 45° from vertical; faces −Y; feet on Z = 0.

## Measurements (measured from the built scene, not the inputs)

| Measurement | Value |
|---|---|
| Total height | 1.6600 m |
| Head height (top to chin) | 0.2371 m |
| Height in heads | 7.000 |
| Shoulder width (at shoulder joints) | 0.4514 m = 1.903 head heights |
| Crotch (torso bottom) | 1.1200 m (≥ half height, 0.83 m) |
| Arm angle from vertical | 45.00° |
| Lowest foot point | 0.0000 m |

## Triangles

| Object | Tris |
|---|---:|
| Head | 44 |
| Neck | 20 |
| Torso | 60 |
| UpperArm.L | 44 |
| UpperArm.R | 44 |
| Forearm.L | 44 |
| Forearm.R | 44 |
| Hand.L | 20 |
| Hand.R | 20 |
| Thigh.L | 44 |
| Thigh.R | 44 |
| Shin.L | 44 |
| Shin.R | 44 |
| Foot.L | 44 |
| Foot.R | 44 |
| **Total** | **604** |

Budget: 500–1,100 for blockout (leaves room for step 2 within the
1,200–2,500 cap). 604 is inside the range.

## Checks (script's `run_checks`, all printed on every run)

- PASS body object set is exactly the 15 named meshes
- PASS triangles in 500–1100
- PASS height 1.66 m (±0.01)
- PASS head height 0.237 m (±0.01)
- PASS 7 heads tall (±0.1)
- PASS shoulders 1.9 head heights (±0.15)
- PASS crotch at/above half height
- PASS feet on Z=0 (±0.005)
- PASS faces −Y (toes forward of heels)
- PASS A-pose arm angle 45° (±2)
- PASS no Subdivision Surface modifiers
- PASS flat shading (no smooth polygons)

Result: **ALL_PASS**.

## Previews

1024×1024 PNG, EEVEE, ortho scale 2.15, light-grey background:

- `ps2_B_blockout_front.png` — Cam_Front
- `ps2_B_blockout_three_quarter.png` — 45°, front-left
- `ps2_B_blockout_side.png` — character's left side (+X)
- `ps2_B_blockout_back.png` — Cam_Back
- `ps2_B_blockout_wire.png` — front, light triangle-edge lines drawn
  over the shaded figure, with "TRIS: 604" text (drawn on the
  rendered pixels, no PIL in Blender's Python)
- `ps2_B_blockout_proportions.png` — front with the 8 head-guide lines

Verification was numeric (this run could not view images): each
preview's non-background pixel count and bounding box were checked
(e.g. front: 80,516 differing pixels, x 194–829, y 117–907;
proportions shows 2,477 red guide pixels; wire differs from front
by 19,192 pixels from the edge overlay).

## Delivery

- `.orch/out/`: `ps2_B_blockout.py`, `ps2_B_blockout.blend`, the six
  PNGs above, and this file.
- `/Volumes/Storage/paperclip-3d/blender/`: **not copied** — writes
  to that volume were blocked by this run's external-directory
  permission rule (and the volume itself reported "Operation not
  permitted" when listed). The identical files are in `.orch/out/`;
  copy them there from `.orch/out/`.
