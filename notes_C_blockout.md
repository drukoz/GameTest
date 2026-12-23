# C — Club dancer: Blockout (step 1) notes

Character C, PS2 spec (`ps2_character_spec.md`). Built from a cleared scene
by `ps2_C_blockout.py` in Blender 5.3 (MCP headless run for the
`/Volumes/Storage/paperclip-3d/blender/` copies; local Blender 5.3 run for
`.orch/out/` — identical script, identical measurements). Step 1 only:
body blockout, camera rig and materials. No clothing, hair, goggles,
gauntlets, gear, UVs, rigging or `PS2_Character_Root` parent yet.

Proportions (rework round 1): torso runs from a narrow pelvis at
Z 0.92 (crotch, half height) through the waist at Z 1.10–1.15 and the
chest at Z 1.32 (guide line 2) to a shoulder ring at Z 1.47 and a top
at Z 1.53; the neck runs from Z 1.48 up into the head, leaving 5.6 cm
visible below the chin. Hips at Z 0.98, knees at Z ~0.48, ankles at
Z ~0.08. Arms: shoulder joint Z 1.48, upper arm 0.32 + forearm 0.28 +
hand 0.19 = 0.79 m shoulder-to-fingertip.

## Triangles per object

Counted as sum over polygons of (vertex count − 2), from the script's
`run_checks()` output on the final build.

| Object | Triangles |
|---|---:|
| Head | 76 |
| Neck | 32 |
| Torso | 92 |
| UpperArm.L | 44 |
| UpperArm.R | 44 |
| Forearm.L | 44 |
| Forearm.R | 44 |
| Hand.L | 28 |
| Hand.R | 28 |
| Thigh.L | 44 |
| Thigh.R | 44 |
| Shin.L | 32 |
| Shin.R | 32 |
| Foot.L | 60 |
| Foot.R | 60 |
| **Total** | **704** |

Blockout budget 500–1,100 triangles: **PASS** (704, leaving headroom for
step 2 within the 1,200–2,500 full-character cap).

Construction: every limb/torso is a bmesh loft — first ring made into a
face, each next ring extruded with `bmesh.ops.extrude_face_region` and its
new verts moved/scaled to the tapered ring (intermediate caps deleted).
Torso and thighs 8-sided, arms 8-sided, neck and shins 6-sided, feet
8-sided lofts along −Y. Head is an 8-sided loft with a narrower,
forward-pushed chin ring. Hands are tapered rectangular (mitten) lofts
plus one thumb wedge each, no fingers. The shin top ring
(0.075 × 0.070 m) is larger than the thigh end ring (0.068 × 0.062 m),
so the knee shows no sawtooth. Flat shading on every part
(`use_smooth = False`), normals recalculated outward. No Subdivision
Surface, Multires, sculpting or joining.

## Measurements

- Height: max Z **1.8500 m** (target 1.85 m, within 2 %: PASS),
  min Z **0.0038 m** (within 1 cm of 0: PASS — the octagonal foot rings
  bottom out 3.8 mm above the exact plane).
- Head height (Head bbox Z size): **0.2643 m** (target H/7 = 0.2643 m,
  within 5 %: PASS). Head width 0.1885 m, depth 0.1809 m.
- Shoulder width: outermost X of the upper-arm top rings, measured in a
  0.06 m band below each arm's top Z: L top X 0.3067…0.3382,
  R top X −0.3382…−0.3067 → width **0.6764 m = 2.559 head heights**
  (target 2.6, within 0.2: PASS).
- Pelvis width: torso bottom ring 0.356 m = **1.35 head heights**,
  well narrower than the 0.50 m shoulder ring (V-taper).
- Pose: A-pose, arms ~45° down from horizontal and slightly forward;
  shoulder Z 1.48 minus segment lengths 0.79 m reaches Z 0.69 against
  thigh mid-Z 0.730 (diff 0.040 m). Feet slightly apart, faces −Y
  (foot min Y −0.2200, toe forward: PASS).
- Materials: M_Skin #A97E62 (Head, Neck, hands), M_Body #6F6390
  (Torso, arms, legs), M_Feet #6B6B6B (feet) — Principled BSDF only,
  Roughness 0.85, Specular IOR Level 0.1, Metallic 0, sRGB hex converted
  to linear for Base Color, viewport colour set to match.

## Checks (spec §6, plus the rework-round-1 proportion checks)

1. **Tri count** — per-object table above; total 704 in 500–1,100. **PASS**
2. **Object list** — exactly the 15 body names, plus CamPivot, Cam,
   Guide_0…Guide_7, the 15 `*_Wire` duplicates and TriCount text. No
   mesh has a Subdivision or Multires modifier. **PASS**
3. **Height / head height** — see Measurements. **PASS**
4. **Shoulder width** — 2.559 head heights vs 2.6 target. **PASS**
5. **Nothing floats** — world bounding boxes overlap for all 14 joint
   pairs (Head–Neck, Neck–Torso, Torso–UpperArm.L/.R,
   UpperArm–Forearm, Forearm–Hand, Torso–Thigh, Thigh–Shin,
   Shin–Foot). **PASS**
6. **Facing** — foot toes at more negative Y than foot centres (both
   sides); head chin ring pushed forward (−Y). **PASS**
7. **Front render** — pixel analysis of `ps2_C_blockout_front.png`
   (silhouette = pixels other than the neutral 58/59-grey Workbench
   background): spans y 66–954 = **86.8 %** of image height
   (70–95 %: PASS), bbox centre x **511.5** (within 5 % of 512: PASS).
8. **Wire render** — with a colour-difference threshold of >15/255
   (anti-alias fringe of ±1–4 counts as unchanged): **84.19 %** of
   silhouette pixels unchanged (≥75 %: PASS) and **no 6×6 block** of
   changed pixels inside the silhouette. Strict byte-equality gives
   64.63 % unchanged (the extra ~20 % is ±1–4 anti-alias fringe around
   the 0.003 m wire tubes, which are spec-mandated). Tri-count text
   "704 tris" measures 51 px tall in the wire render (≥40 px: PASS).
   Wire duplicates use Triangulate + Wireframe (Replace Original,
   thickness 0.003 m, Even/Relative off) with a yellow emission
   material, hidden in every other view.
9. **Materials** — every Principled BSDF reports Roughness 0.85,
   Specular IOR Level 0.1, Metallic 0. **PASS**
10. **Crotch Z** (rework) — bottom of the torso: **0.9200 m**
    (need 0.88–0.97: PASS).
11. **Visible neck** (rework) — chin Z 1.5857 minus torso top Z 1.5300:
    **0.0557 m** (need ≥ 0.04: PASS).
12. **Arm length** (rework) — shoulder Z 1.480 minus segment lengths
    (0.32 + 0.28 + 0.19 = 0.790 m, measured from each part's local Z
    extent) reaches Z 0.690 vs mid-thigh Z 0.730, diff **0.0400 m**
    (need ≤ 0.05: PASS, both sides).

## Renders

1024×1024, Workbench (Studio, Material, cavity/shadow off, black
object outline), world grey (0.5, 0.5, 0.5), orthographic camera
`Cam` (ortho_scale = 1.15·H) on `CamPivot`:

- `ps2_C_blockout_front.png` — pivot 0°
- `ps2_C_blockout_three_quarter.png` — pivot 45° (front-left)
- `ps2_C_blockout_side.png` — pivot 90° (character's left side)
- `ps2_C_blockout_back.png` — pivot 180°
- `ps2_C_blockout_proportions.png` — front with the 8 red head-guide
  bars (1.4 × 0.005 × 0.005 m at Y = +0.5, Z = k·H/7); guide rows in
  the image land at the expected 127.4 px head-height spacing.
- `ps2_C_blockout_wire.png` — front, shaded figure plus triangle-edge
  wire duplicates and the "704 tris" text.

I could not view the images (per brief): all verification above is
numeric (Blender `run_checks()` plus pixel analysis of the PNGs).

## Files

`ps2_C_blockout.py`, `ps2_C_blockout.blend`, the six PNGs above and this
note are in `.orch/out/`. The six PNGs and the `.blend` were also saved
by the MCP Blender run into `/Volumes/Storage/paperclip-3d/blender/`
under the same names. No new folders were created and no existing
`dancer_*.blend` files were touched.
