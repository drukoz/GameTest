# PS2-era dancer style options — A, B, C

Three full-body dancers in A-pose, built for a Dance Dance Revolution-style
rhythm game (Unreal Engine 5 import later). All three keep the PS2 look:
flat-shaded low-poly faceting, no subdivision, one low-res texture atlas,
nearest (Closest) filtering, no normal maps / no PBR. No rigs (optional
for these mockups) and no animation — meshes only.

Common render setup: EEVEE, flat grey background (0.5 grey), one sun
from front-top-right, 40 mm camera at chest height aimed slightly down
so the whole body fits, 1024×1024 PNG. Wire previews are the front
render with the wireframe pass overlaid in black and the triangle count
in the top-left corner. `dancer_X_atlas.png` is the native-size texture
used by the `.blend`/`.fbx`; `dancer_X_atlas_preview.png` is the same
atlas scaled ×4 with nearest filtering.

## Option A — "Street dancer"

- Triangles: **2,636** (target ~2,500)
- Texture: **256×256** single atlas, hand-painted shading
- Height: 1.80 m; chunky, exaggerated arcade proportions
- Style intent: classic DDR-arcade hip-hop dancer — oversized sneakers
  with white soles, baggy jeans (flared shin cuffs), teal hoodie with
  kangaroo pocket and yellow zipper/wristbands, red cap, hood behind
  the neck. The atlas uses 32 px slots per body part with light/mid/
  dark horizontal bands and a darkened edge, so shading reads at PS2
  resolution without any dynamic lights doing the work.
- Full cast: keep the chunky template and re-skin the atlas. Male
  variant: same proportions, cap swapped for a flat cap or headband,
  hoodie colours changed. Female variant: slim the torso cylinders
  slightly, add a skirt slot in the atlas, keep the big shoes.
  Outfits are atlas swaps only (hoodie/jeans/cap palette + a couple of
  stripe slots) — no geometry changes needed for ~6–8 costumes.

## Option B — "Chibi pop idol"

- Triangles: **1,528** (target ~1,500)
- Texture: **128×128** single atlas, hard-edged shading
- Height: 1.06 m; head is ~35% of body height (super-deformed)
- Style intent: bright, saturated anime idol — pink hair with side
  puffs and twin tails, cyan jacket, pink flared skirt, yellow bow
  and oversized yellow shoes. Shading is deliberately hard-edged:
  the atlas uses only light/base/dark bands with no gradient, plus
  real vertex colours (height-banded 1.05 / 0.85 / 0.68) multiplied
  into the material, so forms read as flat colour blocks like a
  PS2 chibi.
- Full cast: the template is the cast — reskin the 128 px atlas
  (hair/jacket/skirt/shoe slots are independent). Male variant:
  swap skirt slot for shorts (same cone, narrower bottom), keep
  twin tails off, add a headband slot. Female variants: hair
  colours/styles via the hair, puff and tail slots. Because the
  budget is only ~1,500 tris, new outfits must reuse the same
  geometry; only colour/pattern changes are free.

## Option C — "Realistic club dancer"

- Triangles: **3,940** (target ~4,000)
- Texture: **256×256** single atlas, baked lighting + painted detail
- Height: 1.86 m; realistic proportions (head ~12% of height)
- Style intent: late-PS2 fighting/sports-game look — slim build,
  fitted dark top with collar and cuffs, dark pants, white trainers
  with red laces, brown hair with fringe and earrings. The atlas
  bakes a left-to-right light falloff and top/bottom shading into
  every 32 px slot, plus dense painted speckle, so the mesh looks
  lit and detailed even though the render uses one plain sun.
  Still flat-shaded — faceting is visible on the head and shoulders.
- Full cast: this is the most expensive template, so variants cost
  geometry. Male variant: widen shoulders/torso, remove fringe and
  earrings, add a chest slot. Female variants: hair length changes
  need new hair geometry (the current hair is a single shell);
  outfits need new slots (belt, cuffs, laces are already separate).
  Budget ~4,000 tris per character, so a cast of 6 is ~24k tris —
  fine for PS2-era staging, but do not exceed 4,500 per dancer.

## Limits check

| Option | Tris (1,500–4,500) | Atlas (128 or 256) | Bones | Notes |
|---|---|---|---|---|
| A | 2,636 ✓ | 256×256 ✓ | unrigged | one material, one atlas |
| B | 1,528 ✓ | 128×128 ✓ | unrigged | + vertex colours |
| C | 3,940 ✓ | 256×256 ✓ | unrigged | one material, one atlas |

All three export as FBX 7400 (single joined mesh, origin at the
ground, facing −Y). Working copies of the `.blend` files were also
saved to `/Volumes/Storage/paperclip-3d/blender/` (the
`ddr-mockups/` subfolder could not be created from the headless
Blender's safe mode, so they sit alongside in `blender/`).
