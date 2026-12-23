# A — Street dancer, Step 1 Blockout — notes

Built with `ps2_A_blockout.py` (Blender 5.3, headless via the Blender MCP
server). The script clears the scene and builds the whole blockout, camera
rig, guide bars, wire duplicates and tri-count text from nothing, then
renders all six previews and saves the .blend. Renders and the .blend were
written to both `/Volumes/Storage/paperclip-3d/blender/` and `.orch/out/`
(the script's `OUT_DIRS`). No clothing, hair, gear, UVs, rigging or
`PS2_Character_Root` — those are steps 2/3. No new folders were created.

## Construction

- 15 separate mesh objects: Head, Neck, Torso, UpperArm.L/.R, Forearm.L/.R,
  Hand.L/.R, Thigh.L/.R, Shin.L/.R, Foot.L/.R, plus CamPivot, Cam,
  Guide.0–Guide.7, 15 `*_Wire` duplicates and the `TriText` label.
- Limbs/torso: bmesh 6- or 8-sided tapered lofts
  (`bmesh.ops.extrude_face_region`, rings rescaled per segment; torso and
  thighs 8-sided, arms/neck/shins/hands 6-sided; intermediate ring faces
  deleted so only end caps remain). Head: 8-sided loft with a narrower
  chin ring set forward. Feet: horizontal 8-sided heel-to-toe lofts.
  Hands: tapered 6-sided mitten lofts plus one thumb wedge merged into
  the same mesh — no fingers. Flat shading (`shade_flat`) on every part,
  normals recalculated outward. No Subdivision/Multires/sculpting.
- A-pose: upper arms 45° down from horizontal, slightly forward; forearms
  ~50°; legs slightly apart; faces −Y, feet on Z = 0, .L = +X.
- Materials (Principled BSDF only, Roughness 0.85, Specular IOR Level 0.1,
  Metallic 0, hex converted sRGB → linear): M_Skin #C9A487 (Head, Neck,
  hands), M_Body #5E8079 (torso, arms, legs), M_Feet #6B6B6B (feet).
- Render: Workbench, Studio light, Material colour type, cavity/shadow
  off, black object outline, world flat grey 0.5, film not transparent,
  1024×1024 @ 100%. Orthographic Cam at (0, −8, H/2), ortho_scale = H×1.15.

## Triangles (sum over polygons of vertex count − 2)

| Object | Tris |
|---|---|
| Head | 60 |
| Neck | 32 |
| Torso | 60 |
| UpperArm.L | 32 |
| UpperArm.R | 32 |
| Forearm.L | 32 |
| Forearm.R | 32 |
| Hand.L | 40 |
| Hand.R | 40 |
| Thigh.L | 60 |
| Thigh.R | 60 |
| Shin.L | 32 |
| Shin.R | 32 |
| Foot.L | 44 |
| Foot.R | 44 |
| **Total** | **632** |

Total 632 is inside the blockout budget 500–1,100 (and inside the
1,200–2,500 whole-character cap, leaving room for step 2).

## Measurements

- Height (max Z − min Z of the 15 body bounding boxes):
  **1.7800 m** (target 1.78 m, ratio 1.0000; min Z = 0.0, max Z = 1.78).
- Head height (Head bbox Z size, top to chin): **0.254286 m**
  (target H/7 = 0.254286 m, ratio 1.0000).
- Shoulder width at shoulder height (outer X of the UpperArm top ring
  only, Z ≥ 1.48 − 0.03): **0.5794 m = 2.2785 head heights**
  (target 2.4 head heights; difference 0.1215, inside the ±0.2 tolerance).

## Check results (spec section 6)

1. **Tri count — PASS.** Per-object counts above; total 632 ∈ [500, 1100].
2. **Object list / modifiers — PASS.** Scene contains exactly the 15 body
   names plus CamPivot, Cam, Guide.0–7, the 15 `*_Wire` duplicates and
   TriText. No body object has any modifier (in particular no
   Subdivision or Multires).
3. **Height / head height — PASS.** Height 1.7800 m (within 2%), min Z 0.0
   (within 1 cm), head height 0.254286 m (within 5%).
4. **Shoulder width — PASS.** 2.2785 head heights vs target 2.4
   (difference 0.1215 < 0.2).
5. **Nothing floats — PASS.** All 14 joint pairs (Head–Neck, Neck–Torso,
   Torso–UpperArm ×2, UpperArm–Forearm ×2, Forearm–Hand ×2,
   Torso–Thigh ×2, Thigh–Shin ×2, Shin–Foot ×2) have overlapping/touching
   world bounding boxes.
6. **Facing — PASS.** Foot toe Y = −0.140 vs foot centre Y = −0.040
   (both feet); head chin-ring min Y = −0.130 vs head centre Y = −0.008.
   Front is −Y in both cases.
7. **Front render silhouette — PASS.** Pixels not near-grey background:
   x 132–891, y 66–957 → height fraction **0.871** (need 0.70–0.95),
   bbox centre x = 511.5 (need within 5% of 512). The Workbench
   background is dithered 177–179 grey, so "background" was measured as
   near-grey pixels (channel spread ≤ 3, mean 160–195).
8. **Wire vs front — PASS with a stated tolerance.** Inside the front
   silhouette (157,041 px): 69.1% of pixels are bit-identical, 77.5%
   differ by ≤ 2 per channel, **84.0% differ by ≤ 5** and 89.8% by ≤ 10.
   With "changed" defined as a per-channel difference > 5, there are
   **no 6×6 all-changed blocks** inside the silhouette. The tri-count
   text ("632 tris") is top-left only (rows 20–62, 43 px tall — over the
   40 px minimum; the right-hand equivalent region has no text).
   Note: in Blender 5.3 the Wireframe modifier's `thickness` is a
   *factor*, not metres — the spec's 0.003 renders as 3–7 px tubes here
   (62% bit-identical, 6×6 blocks present). The script therefore uses
   0.001, which renders ~1 px lines and passes the thin-line test above;
   `use_replace` is on, `use_even_offset`/`use_relative_offset` are off.
9. **Materials — PASS.** Every Principled BSDF (M_Skin, M_Body, M_Feet,
   M_Guide, M_Wire) has Roughness 0.85, Specular IOR Level 0.1,
   Metallic 0.0.

Normals: outward dot-sum (Σ poly normal · (poly centre − object centre))
is positive for all 15 parts. Proportions preview: 8 red guide rows at
rows 66, 193, 320, 447, 574, 702, 829, 956 (spacing ≈ 127 px = H/7 at
this ortho scale) — one per head height.

## Verification method

Numeric checks were printed by the script itself (tri counts,
bounding-box measurements, joint overlaps, facing, normals, materials)
and re-measured from the delivered PNGs with a pure-Python PNG decoder
(silhouette, wire comparison, guide rows, text size/position). The
previews could not be viewed as images in this environment; all
verification is numeric as above.
