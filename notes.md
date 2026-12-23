# Gameplay + Chart Editor Look Options — A, B, C

Three visual directions for a Dance Dance Revolution-style rhythm game
(4 lanes: Left / Down / Up / Right, arrows scrolling up to receptors at the
top). The grey figure behind/beside the lanes is a placeholder silhouette
standing in for the PS2-era low-poly dancer, which is out of scope here.

Deliverables: for each option a 1920x1080 gameplay screen, a 1280x720
gameplay screen, a 1920x1080 chart-editor screen, and a 512x320 arrow /
receptor sheet (top row: arrows, bottom row: receptors, one 128x128 cell
per sprite, labels in a band below the cells). `options_ABC.png` shows the
three 1080 gameplay screens side by side, labelled A, B, C.

## Intent (one line each)

- **A — Arcade 2003:** loud chrome/neon PS2-era arcade — vertical-gradient
  arrows with a white chrome outline, starburst judgement text, bevelled
  arcade buttons. Lanes sit right of centre with the dancer on the left.
- **B — Clean modern:** flat minimal UI on a dark background with thin
  lines and flat lane-coloured arrows; the low-poly dancer is the contrast.
  Lanes are centred and the dancer stands beside them on the right.
- **C — Y2K memory card:** PS2 system-menu inspired — translucent blue
  panels, real pixel fonts (Press Start 2P / VT323), CRT scanlines.
  Lanes sit on the left, the dancer is centre, and the editor uses a
  memory-card menu strip with block cards.

## Layout differences (not just colour)

- **Gameplay:** A lanes x≈1150–1650, dancer left, judgement starburst
  top-left; B lanes centred x≈660–1160, dancer right, flat judgement
  panel left; C lanes x≈380–880, dancer centre, translucent panels right,
  pixel-font header strip.
- **Editors:** A keeps horizontal lane rows with bevelled arcade buttons
  and a waveform card above the rows; B is a vertical scrolling 4-lane
  timeline (matching gameplay) with the waveform running down the left
  side and tool cards on the right; C is memory-card style — a left menu
  strip (CHART / AUDIO / TOOLS / HELP) with block cards for transport,
  waveform, lanes, import, tools and help. All three editors show a
  beat/measure grid (thin 1/8 beat lines, heavier measure lines labelled
  1, 2, 3, 4), a scrub track with a handle at 1:23, and a playhead line
  at 1:23 across the lanes.

## Palettes

### A — Arcade 2003

| Role | Hex |
|---|---|
| Background gradient | `#28084A` → `#080812` |
| Neon cyan | `#00E5FF` |
| Neon pink | `#FF4081` / `#FF00C8` |
| Starburst yellow | `#FFD600` |
| Lane Left / Down / Up / Right | `#00E676` / `#FF4081` / `#FFEA00` / `#40C4FF` |
| Panel | `#0C101C` on `#00E5FF` outline |

### B — Clean modern

| Role | Hex |
|---|---|
| Background | `#12141A` |
| Panel | `#1A1D24`, outline `#2A2F3A` |
| Accent teal | `#2DD4BF` |
| Lane Left / Down / Up / Right | `#34D399` / `#F472B6` / `#FBBF24` / `#38BDF8` |
| Text grey | `#A0AAB9` |

### C — Y2K memory card

| Role | Hex |
|---|---|
| Background gradient | `#0A1F4D` → `#06102E` |
| Translucent panel | `#1E3C8C` at alpha 165/255 (65%), composited over the gradient and soft glow shapes, outline `#7FB2FF` |
| Accent | `#60A5FA` |
| Lane Left / Down / Up / Right | `#4ADE80` / `#F472B6` / `#FDE047` / `#60A5FA` |
| Highlight | `#FFEA00` |

Lane colours are the same order in every option: Left, Down, Up, Right.

## Fonts (free / open licensed only)

- **DejaVu Sans / DejaVu Sans Bold** — SIL Open Font License (OFL).
  Headings, body and numbers in A and B.
- **DejaVu Sans Mono Bold** — OFL. Time readouts (`1:23.45 / 3:42.00`).
- **Press Start 2P** — OFL. Pixel display font for C (headers, buttons,
  lane names, judgement). Used at 10–16 px so text fits its panels.
- **VT323** — OFL. Pixel body/number font for C (values, times, counts).

No proprietary fonts are used. Press Start 2P and VT323 are the real OFL
typefaces (not a simulated pixel font).

## Shared content in every mockup

- Gameplay: all six judgements (Marvelous / Perfect / Great / Good / Boo /
  Miss), combo, life gauge (82%), score, song info (`NEON DRIVE — KIRA
  VOLT`, HARD ★8, 128 BPM), tap notes plus one hold note per lane set
  (single head on the hold body, body about 60% of the arrow's width and
  centred under the head), arrow/WASD key hints, "scroll up to
  receptors".
- Editors: waveform, beat/measure grid, snap selector `1/4 1/8 1/12 1/16`
  (1/8 selected), BPM (128) and offset (+0.120s) fields, play / pause /
  scrub, tap and hold notes per lane, record mode (lane keys while the
  song plays), Test Play, and import of `MP3 OGG WAV FLAC`.

## Verification

Every render goes through a text-bbox check: each text's
`ImageDraw.textbbox` must sit inside its panel and must not overlap any
other text box, or the render fails. A glyph check also fails the render
when a non-ASCII character (e.g. the arrow keys) renders as the font's
missing-glyph placeholder — so C's key hints use DejaVu Bold, which has
real arrow glyphs, instead of the pixel fonts. All 12 screens passed both
checks (1080 and 720 gameplay, editors, arrow sheets), and all PNG
dimensions were verified programmatically. C's gameplay and editor screens
carry a CRT scanline overlay over the whole frame, panels included.
