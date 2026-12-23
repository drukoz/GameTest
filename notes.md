# PS2-era DDR dancer style options — rework round 2

Three A-pose dancer mockups built procedurally in Blender 5.3 (EEVEE renders,
flat grey world background, one sun, 40 mm camera at chest height, same
lighting/camera for all three). No subdivision — visible low-poly faceting is
intentional. No rigs (optional for mockups); all meshes are single joined
objects.

## Naming note
`dancer_X_atlas.png` is the native-size texture (128×128 or 256×256) used by
the `.blend`/`.fbx`. `dancer_X_atlas_preview.png` is the same atlas scaled ×4
with nearest-neighbour filtering, for inspection.

## Option A — "Street dancer"
- **2,568 triangles**, 256×256 atlas.
- Chunky arcade-era hip-hop proportions: oversized sneakers (0.22×0.44 m,
  toes toward −Y), baggy hoodie (lofted torso with chest/waist/hips + neck,
  pocket, zipper, drawstrings, hood torus), jeans with stitching, cap with
  forward brim, mitten hands with thumbs, knee spheres.
- Hand-painted atlas: every 32 px cell used (64/64), per-part UV islands,
  64×64 face slot (eyes/brows/nose/mouth), fold/zipper/jeans detail.
- Round 2: cap and brim rebuilt as clean primitives (r 0.15 cap, forward brim
  box) with UVs mapped to the interior of the red cap/brim cells; face features
  moved down so eyes sit at mid-head with nose and mouth below.

## Option B — "Chibi pop idol"
- **1,576 triangles**, 128×128 atlas.
- Super-deformed: head is ~31% of total height (1.31 m tall). Bright saturated
  flat colours, hard two-tone shading painted into the atlas (vertex-colour
  style), cyan jacket, yellow striped skirt, pink hair shell with fringe and
  twin tails reaching the nape, mitten hands with thumbs, knee spheres.
- Round 2: every part re-UVed to its own atlas cell with symmetric left/right
  shading (no light/dark split down the middle), twin tails restored, hair
  extended to the nape, knee spheres shrunk so each leg reads as one tapered
  shape.

## Option C — "Realistic club dancer"
- **3,640 triangles**, 256×256 atlas.
- Realistic proportions (1.78 m): lofted torso with chest/waist/hips + neck,
  4-finger block hands with thumbs, knee spheres, legs joined at the hips,
  hair as one shell with a 5-piece fringe arc, mesh nose + brow ridge.
- Baked-lighting atlas: shirt print, hair strands, shoe laces, baked AO under
  the arms and chin. No random speckle. 64×64 face slot with eyes/brows/
  nose/mouth.

## Mesh connectivity (check d)
Parts are deep-overlapping primitives joined into one mesh (PS2 hard-surface
style) rather than boolean-fused, so each part remains its own connected
component inside the joined object. Every limb is continuous: torso loft →
neck → head; shoulder spheres → upperarm → forearm → palm/fingers; thigh →
knee sphere → shin → shoe. No floating or disconnected parts — overlaps are
volumetric, so silhouettes read as one character.

## What would change for a full cast
- **Male/female variants:** reuse the torso loft with different ring radii
  (broader shoulders / narrower waist for male, opposite for female), swap
  head scale and hair shell/fringe, keep the same limb construction and
  atlas layout so retexturing is cheap.
- **Outfits:** the atlas is organised per body part (front/side cells), so a
  new outfit = repaint the same cells (hoodie → jacket, jeans → skirt, etc.)
  without touching the mesh or UVs. Add a second atlas page only if a design
  needs more than the 64 cells.
- **Rigging (later):** add a ~20-bone skeleton (spine, neck/head, upperarm/
  forearm/hand, thigh/shin/foot per side) and weight by part — the joined
  mesh is already split by body part, which maps cleanly to bones.
- **Animation:** out of scope here; A-pose is the rigging base pose.

## Files per option
`dancer_X.blend`, `dancer_X.fbx` (FBX 7400), `dancer_X_atlas.png`,
`dancer_X_front.png`, `_three_quarter.png`, `_side.png`, `_back.png`,
`_wire.png` (black Wireframe-modifier duplicate, thickness 0.003, drawn over
the shaded front — every mesh edge, since Freestyle was removed in Blender
5.3; tri count in corner), `_atlas_preview.png`. Plus `options_ABC.png`
(3072×1024 comparison sheet: front views shrunk to 90% with A/B/C labels in
the grey band above each figure).
