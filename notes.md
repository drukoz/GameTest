# DDR-style game — three look options (A / B / C)

Mockups for the two main screens: **gameplay** (4 lanes, arrows scroll *up*
toward receptors at the top, judgements, combo, life, score, dancer) and
**chart editor** (waveform timeline, beat/measure grid, snap, BPM/offset,
play/pause/scrub, tap + hold placement, record mode, test play, audio import).
The dancer is a grey low-poly placeholder silhouette in every option — the
real UE5 model is out of scope.

## Files

| File | What |
|---|---|
| `A_gameplay_1080.png`, `B_gameplay_1080.png`, `C_gameplay_1080.png` | Gameplay, 1920×1080 |
| `A_gameplay_720.png`, `B_gameplay_720.png`, `C_gameplay_720.png` | Gameplay re-rendered at 1280×720 (same layout, scaled — not a downscale) |
| `A_editor_1080.png`, `B_editor_1080.png`, `C_editor_1080.png` | Chart editor, 1920×1080 |
| `A_arrows.png`, `B_arrows.png`, `C_arrows.png` | Arrow / receptor art, 512×256 sheet: 4 filled arrows (top row) + 4 receptors (bottom row), **each sprite in its own 128×128 px cell**, labelled Left / Down / Up / Right |
| `options_ABC.png` | The three 1080p gameplay screens side by side, labelled A / B / C (3840×800) |
| `notes.md` | This file |

Controls shown on every screen: lanes **Left / Down / Up / Right** =
arrow keys **← ↓ ↑ →** or **WASD** (A = Left, S = Down, W = Up, D = Right).
Editor audio import accepts **MP3, OGG, WAV, FLAC**; snap options
**1/4, 1/8, 1/12, 1/16** (1/8 selected in the mockups).

## Intent — one line each

- **A — Arcade 2003:** loud PS2-era arcade chrome and neon, gradient arrows
  and a starburst judgement, built to shout from across the room.
- **B — Clean modern:** flat, minimal, dark UI with thin lines and one accent,
  so the low-poly dancer becomes the visual contrast instead of the chrome.
- **C — Y2K memory card:** PS2 system-menu nostalgia — translucent blue
  panels, chunky pixel type, blocky arrows and a CRT scanline overlay.

## Palettes

### A — Arcade 2003

| Role | Hex |
|---|---|
| Background deep purple / black | `#2B0A4A`, `#12082E`, `#05020F` |
| Chrome bar | `#F5F7FA`, `#9AA3B2`, `#E8ECF2`, `#5A6472` |
| Neon pink / cyan / yellow | `#FF4081`, `#00E5FF`, `#FFEA00` |
| Lane arrows L / D / U / R | `#00E676`, `#FF4081`, `#FFEA00`, `#40C4FF` |
| Text on dark | `#FFFFFF`, `#E9D5FF`, `#D1D5DB` |

### B — Clean modern

| Role | Hex |
|---|---|
| Background / panel | `#12141A`, `#1B1F27`, `#171B22` |
| Hairlines / muted text | `#2A2F3A`, `#9CA3AF` |
| Accent (single) | `#2DD4BF` |
| Lane arrows L / D / U / R | `#34D399`, `#F472B6`, `#FBBF24`, `#38BDF8` |
| Text | `#F4F4F5`, `#E5E7EB`, `#D1D5DB` |

### C — Y2K memory card

| Role | Hex |
|---|---|
| Background blue gradient | `#0A2463`, `#123B8F`, `#071A4A` |
| Translucent panels / borders | `#0F377F` (panel fill, shown semi-transparent), `#8CB2FF` / `#7FB2FF` (borders), `#A8D4FF` (secondary text) |
| Highlight yellow | `#FFE97A` / `#FDE047` |
| Lane arrows L / D / U / R | `#4ADE80`, `#F472B6`, `#FDE047`, `#60A5FA` |
| Text | `#FFFFFF` |

Dancer placeholder (all options): greys `#C9CED3`, `#B8BEC4`, `#9AA0A6`,
`#8A9097`, `#7D838A`, `#6B7178`, `#4A4F55`, outline `#33383E`.

## Fonts (free / open licensed only)

Rendering used only locally available free fonts, all open-licensed:

- **DejaVu Sans / DejaVu Sans Mono** (Bitstream Vera-derived, OFL / BSD) —
  A and B headings, body and numeric text.
- **C pixel type** is DejaVu Sans rendered at quarter size and upscaled
  with nearest-neighbour, giving a chunky pixel-font look without
  bundling a separate font file; arrows are likewise block-pixelated.

Recommended free equivalents for the UE5 build (all OFL, Google Fonts):

- A: **Orbitron** (display) + **Inter** (UI).
- B: **Inter** throughout (weight contrast instead of decoration).
- C: **Press Start 2P** (pixel display) + **VT323** or **Space Mono** (pixel / mono UI).

## How they were made

Vector-drawn with Python + Pillow (no game code, no external assets);
each option is a separate layout/styling pass, not a recolour — A uses
gradients, glow, chrome and starbursts, B uses flat fills and hairlines,
C uses translucent panels, pixel type and scanlines. The 720p gameplay
files are generated from the same layout code at 1280×720.
