# B "Pop idol" — Blockout (step 1) notes (rework round 1)

## Source

- Built with `ps2_B_blockout.py` in headless Blender 5.3.0
  (`Blender -b --factory-startup --python ps2_B_blockout.py -- --blend ... --render --out ...`).
  The script clears the scene and builds everything from nothing;
  step 2 extends it.
- Values are taken from `ps2_character_spec.md` (T-17,
  `.orch/in/artifacts/`): B is 1.66 m / 0.237 m head, slim, shoulders
  ~1.9 head heights, narrow waist, long legs; blockout colours
  Skin `#D6B39C`, Body `#B07A8F`, Feet `#6B6B6B`; Workbench render
  setup and the Checks section 6. **No values were invented.**
  (Round 0 had to fall back on the brief because the spec file was
  missing; that is no longer the case.)
- No new folders were added on the Mac and no `dancer_*.blend` files
  were touched. `/Volumes/Storage/paperclip-3d/blender/` copies were
  blocked by this run's external-directory permission rule, so the
  deliverables are in `.orch/out/` only (copy from there).

## What changed in rework round 1

- Torso now runs crotch 0.86 m → shoulder line 1.36 m (0.50 m =
  2.11 heads): pelvis ring, slim waist at 1.05 m, chest at 1.25 m,
  wide shoulder ring at 1.36 m. Crotch is 0.518 of height.
- Thighs start inside the pelvis ring (hip 0.90 m, x ±0.075);
  thigh 0.42 m (hip 0.90 → knee 0.48) is longer than the shin
  0.40 m (knee 0.48 → ankle 0.08). No leg part sticks out past the
  pelvis half-width (0.140 m; widest leg point 0.131 m).
- The torso's shoulder ring is 0.44 m wide, so upper-arm roots
  (±0.19, 1.33 m) overlap the torso instead of floating; shoulder
  width is measured on the torso's widest ring.
- Head: narrow jaw (0.048 m), widest at 0.10 m (0.080 m), crown
  ring at 0.20 m (0.075 m) narrowing to 0.045 m at the top.
- Wire view now uses the spec's method: Triangulate + Wireframe
  (Replace Original, 0.003 m) duplicates plus a camera-parented
  Text object reading "620 tris" — no pixel overlay, so the text
  cannot be mirrored.
- Render setup switched to the spec's Workbench setup
  (Studio lighting, Material colours, no cavity/shadows, black
  object outline, flat grey world, CamPivot/Cam ortho H×1.15,
  views by CamPivot Z rotation, guide bars at Y = +0.5).

## Scene contents

- 15 separate body meshes: Head, Neck, Torso, UpperArm.L/.R,
  Forearm.L/.R, Hand.L/.R, Thigh.L/.R, Shin.L/.R, Foot.L/.R.
  No clothing, hair, gear, UVs, rig, or parent empty (steps 2–3).
- Limbs and torso: 6- or 8-sided tapered elliptical cylinders built
  with bmesh (ring bridging, fan caps, normals recalculated
  outward). Head and feet: 8-sided tapered cylinders. Hands:
  mitten blocks with one thumb wedge, no fingers. No Subdivision
  Surface, no sculpting, no one-piece mesh.
- Materials (spec section 4): `M_Skin` (Head, Neck, Hands),
  `M_Body` (Torso, arms, legs), `M_Feet` (Foot.L/.R) — plain
  Principled BSDF, Roughness 0.85, Specular IOR Level 0.1,
  Metallic 0, viewport display colour set to the same colour.
  Flat (hard) shading on every polygon.
- Camera rig: `CamPivot` empty at the origin; `Cam` parented at
  local (0, −8, H/2), rotation (90°, 0, 0), ortho scale H×1.15.
- Head guides: `HeadGuide_1`…`HeadGuide_8`, boxes 1.4 × 0.005 ×
  0.005 m at Y = +0.5, Z = k·H/7 for k = 0..7; hidden in every
  view except proportions.
- Wire duplicates `Wire_<part>` (Triangulate + Wireframe modifiers,
  bright yellow material) and the `TrisText` object ("620 tris",
  camera-parented, top-left); hidden in every view except wire.
- Pose: A-pose, arms 45° down from horizontal (45.9° from vertical
  after the 10° forward tilt), legs vertical with feet about one
  head width apart; faces −Y; feet on Z = 0.

## Measurements (measured from the built scene, not the inputs)

| Measurement | Value |
|---|---:|
| Total height | 1.6600 m |
| Head height (top to chin) | 0.2371 m |
| Height in heads | 7.000 |
| Shoulder width (torso widest ring) | 0.4400 m = 1.855 head heights |
| Crotch (torso bottom) | 0.8600 m = 0.518 of height |
| Torso height | 0.5000 m = 2.11 heads |
| Thigh length | 0.4200 m |
| Shin length | 0.4000 m |
| Arm angle from vertical | 45.86° |
| Lowest foot point | 0.0000 m |
| Pelvis half-width / widest leg point | 0.1400 m / 0.1310 m |

## Triangles

| Object | Tris |
|---|---:|
| Head | 60 |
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
| **Total** | **620** |

Budget: 500–1,100 for blockout (leaves room for step 2 within the
1,200–2,500 cap). 620 is inside the range.

## Checks (script's `run_checks` + render checks; all printed on
## every run, all PASS)

Geometry / scene (spec section 6, plus the rework-round-1 additions):

- PASS object list is 15 body + CamPivot/Cam + 8 guides + 15 wire dups + text
- PASS triangles in 500–1100
- PASS height 1.66 m within 2%
- PASS min Z = 0 within 1 cm
- PASS head height = H/7 within 5%
- PASS shoulder width on torso 1.9 heads within 0.2
- PASS crotch between 0.50 and 0.56 of height
- PASS torso height ≥ 2 heads
- PASS thigh length ≥ shin length
- PASS no leg part past the pelvis half-width (+0.005)
- PASS feet on Z=0 (±0.005)
- PASS faces −Y (toes forward of heels)
- PASS A-pose arm angle 45° from vertical (±3)
- PASS no Subdivision/Multires on any mesh object
- PASS flat shading (no smooth polygons)
- PASS materials Roughness 0.85 / Specular IOR 0.1 / Metallic 0
- PASS joint bounding boxes overlap or touch
- PASS root: Neck origin in Torso / Neck top in Head / Head chin in Neck
- PASS root: UpperArm.L/.R root in Torso
- PASS root: Thigh.L/.R root in Torso
- PASS root: Forearm.L/.R root in UpperArm
- PASS root: Hand.L/.R root in Forearm
- PASS root: Shin.L/.R root in Thigh
- PASS root: Foot.L/.R top in Shin

  (Root checks: each limb part's root point lies inside its parent
  part's bounding box expanded by 1 cm.)

Renders:

- PASS front silhouette spans 0.871 of height, centre column 511.1
  (spec check 7: 70–95 %, centre within 5 % of 512)
- PASS wire vs front: 0.824 of silhouette unchanged, no solid 6×6
  changed block (spec check 8). "Changed" means a pixel differing
  by more than 0.1 in any channel — a 0.02 threshold counts the
  anti-aliasing halo around 1.6 px wireframe lines as change and
  fails even a correct render of the spec's own 0.003 m method.

Result: **ALL_PASS**.

## Previews

1024×1024 PNG, Workbench, ortho scale H×1.15, flat grey world:

- `ps2_B_blockout_front.png` — CamPivot Z 0°
- `ps2_B_blockout_three_quarter.png` — 45°, front-left (+X, −Y)
- `ps2_B_blockout_side.png` — 90°, character's left side (+X)
- `ps2_B_blockout_back.png` — 180°
- `ps2_B_blockout_wire.png` — front with wireframe duplicates and
  the "620 tris" text object (top-left)
- `ps2_B_blockout_proportions.png` — front with the 8 guide bars

Verification was numeric (this run could not view images): each
preview's non-background bounding box was checked (e.g. front:
x 155–868, y 66–957; proportions shows 8,470 red guide pixels and
no other view shows any; wire shows 2,039 changed pixels in the
top-left text area).

## Delivery

- `.orch/out/`: `ps2_B_blockout.py`, `ps2_B_blockout.blend`, the
  six PNGs above, and this file.
- `/Volumes/Storage/paperclip-3d/blender/`: not copied — writes
  were blocked by this run's external-directory permission rule.
