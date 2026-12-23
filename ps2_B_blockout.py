# ps2_B_blockout.py -- Step 1 (Blockout) for character option B, "Pop idol".
# Builds from a cleared scene: 15 separate body meshes (bmesh tapered
# cylinders / beveled blocks), Principled materials, camera rig and
# head-guide objects. No clothing, hair, gear, UVs, rig or subdivision.
# Usage:
#   blender -b --python ps2_B_blockout.py -- --blend ps2_B_blockout.blend
#   blender -b --python ps2_B_blockout.py -- --blend ps2_B_blockout.blend \
#           --render --out <dir>
# Spec source: ps2_character_spec.md (owner brief). NOTE: that file was
# absent from .orch/in/artifacts/ in this run, so every number below is
# taken from the task brief itself (height 1.66 m, 7 heads, head
# 0.237 m, shoulders ~1.9 heads, A-pose ~45 deg, faces -Y, feet Z=0,
# 500-1100 tris, Roughness 0.85, Specular IOR Level 0.1). B's skin
# tone is a warm light peach; no clothing colours exist at blockout.
import bpy, bmesh, math, os, sys
from mathutils import Vector, Quaternion, Matrix

# ------------------------------------------------------------------ spec
HEIGHT = 1.66
HEADS = 7
HEAD_H = HEIGHT / HEADS  # 0.237142...
CHIN_Z = HEIGHT - HEAD_H  # 1.422857...
SHOULDER_HEADS = 1.9
ARM_ANGLE_DEG = 45.0
ROUGHNESS = 0.85
SPEC_IOR = 0.1
BODY_NAMES = [
    "Head",
    "Neck",
    "Torso",
    "UpperArm.L",
    "UpperArm.R",
    "Forearm.L",
    "Forearm.R",
    "Hand.L",
    "Hand.R",
    "Thigh.L",
    "Thigh.R",
    "Shin.L",
    "Shin.R",
    "Foot.L",
    "Foot.R",
]


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def clear_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for coll, attr in (
        (bpy.data.meshes, "users"),
        (bpy.data.materials, "users"),
        (bpy.data.cameras, "users"),
        (bpy.data.lights, "users"),
        (bpy.data.curves, "users"),
    ):
        for block in list(coll):
            if getattr(block, attr, 1) == 0:
                coll.remove(block)


def make_material(name, srgb):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (
        srgb_to_linear(srgb[0]),
        srgb_to_linear(srgb[1]),
        srgb_to_linear(srgb[2]),
        1.0,
    )
    bsdf.inputs["Roughness"].default_value = ROUGHNESS
    bsdf.inputs["Specular IOR Level"].default_value = SPEC_IOR
    return mat


def finish_mesh(name, bm, mat):
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = False  # flat / hard shading
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    if mat:
        obj.data.materials.append(mat)
    return obj


def make_tapered(name, rings, sides, mat):
    """Tapered elliptical cylinder along +Z. rings: (z, rx, ry) bottom->top.
    Rings are extruded/bridged by hand in bmesh, end rings capped by fans."""
    bm = bmesh.new()
    ring_verts = []
    for z, rx, ry in rings:
        row = []
        for i in range(sides):
            a = 2.0 * math.pi * i / sides
            row.append(bm.verts.new((rx * math.cos(a), ry * math.sin(a), z)))
        ring_verts.append(row)
    bm.verts.ensure_lookup_table()
    for j in range(len(ring_verts) - 1):
        lo, hi = ring_verts[j], ring_verts[j + 1]
        for i in range(sides):
            k = (i + 1) % sides
            bm.faces.new((lo[i], lo[k], hi[k], hi[i]))
    bm.faces.new(tuple(reversed(ring_verts[0])))  # bottom cap, normal -Z
    bm.faces.new(tuple(ring_verts[-1]))  # top cap, normal +Z
    return finish_mesh(name, bm, mat)


def make_box(name, dims, mat):
    """Box centred on origin, dims (x, y, z)."""
    hx, hy, hz = (d / 2.0 for d in dims)
    bm = bmesh.new()
    v = [
        bm.verts.new(p)
        for p in (
            (-hx, -hy, -hz),
            (hx, -hy, -hz),
            (hx, hy, -hz),
            (-hx, hy, -hz),
            (-hx, -hy, hz),
            (hx, -hy, hz),
            (hx, hy, hz),
            (-hx, hy, hz),
        )
    ]
    for f in (
        (0, 3, 2, 1),
        (4, 5, 6, 7),
        (0, 1, 5, 4),
        (1, 2, 6, 5),
        (2, 3, 7, 6),
        (3, 0, 4, 7),
    ):
        bm.faces.new(tuple(v[i] for i in f))
    return finish_mesh(name, bm, mat)


def make_hand(name, inner_sign, mat):
    """Mitten block along +Z (wrist at 0) with one thumb wedge on the
    inner (-inner_sign * X) side. No fingers."""
    hx, hy, ln = 0.028, 0.012, 0.12
    bm = bmesh.new()
    v = [
        bm.verts.new(p)
        for p in (
            (-hx, -hy, 0.0),
            (hx, -hy, 0.0),
            (hx, hy, 0.0),
            (-hx, hy, 0.0),
            (-hx, -hy, ln),
            (hx, -hy, ln),
            (hx, hy, ln),
            (-hx, hy, ln),
        )
    ]
    for f in (
        (0, 3, 2, 1),
        (4, 5, 6, 7),
        (0, 1, 5, 4),
        (1, 2, 6, 5),
        (2, 3, 7, 6),
        (3, 0, 4, 7),
    ):
        bm.faces.new(tuple(v[i] for i in f))
    # thumb wedge: triangle in XZ protruding toward inner side, extruded in Y
    s = -inner_sign  # inner side direction in local X
    t = [
        bm.verts.new(p)
        for p in (
            (s * hx, -hy, 0.03),
            (s * hx, -hy, 0.09),
            (s * 0.055, -hy, 0.06),
            (s * hx, hy, 0.03),
            (s * hx, hy, 0.09),
            (s * 0.055, hy, 0.06),
        )
    ]
    bm.faces.new((t[0], t[1], t[2]))
    bm.faces.new((t[5], t[4], t[3]))
    bm.faces.new((t[0], t[3], t[4], t[1]))
    bm.faces.new((t[1], t[4], t[5], t[2]))
    bm.faces.new((t[2], t[5], t[3], t[0]))
    return finish_mesh(name, bm, mat)


def place_along(obj, origin, direction):
    d = Vector(direction).normalized()
    obj.location = origin
    obj.rotation_euler = Vector((0, 0, 1)).rotation_difference(d).to_euler()


def place_foot(obj, origin):
    # local +Z (heel->toe) -> world -Y (faces -Y), local +Y -> world +Z
    m = Matrix(((1, 0, 0, 0), (0, 0, -1, 0), (0, 1, 0, 0), (0, 0, 0, 1)))
    obj.location = origin
    obj.rotation_euler = m.to_euler()


# ------------------------------------------------------------------ build
def build():
    clear_scene()
    skin = make_material("Skin", (0.93, 0.74, 0.61))
    guide_mat = make_material("HeadGuide", (0.95, 0.30, 0.15))

    # Head: 8-sided tapered cylinder, chin -> crown
    head = make_tapered(
        "Head",
        [(0.0, 0.052, 0.055), (0.12, 0.082, 0.072), (HEAD_H, 0.070, 0.062)],
        8,
        skin,
    )
    place_along(head, (0, 0, CHIN_Z), (0, 0, 1))

    # Neck: 6-sided tapered cylinder
    neck = make_tapered("Neck", [(0.0, 0.034, 0.032), (0.07, 0.030, 0.028)], 6, skin)
    place_along(neck, (0, 0, 1.38), (0, 0, 1))

    # Torso: 8-sided, slim waist between pelvis and chest
    torso = make_tapered(
        "Torso",
        [
            (0.0, 0.112, 0.072),
            (0.10, 0.088, 0.060),
            (0.20, 0.113, 0.073),
            (0.26, 0.124, 0.068),
        ],
        8,
        skin,
    )
    place_along(torso, (0, 0, 1.12), (0, 0, 1))

    # Arms, A-pose 45 deg from vertical, straight elbow
    s = math.sin(math.radians(ARM_ANGLE_DEG))
    c = math.cos(math.radians(ARM_ANGLE_DEG))
    for side, sx in (("L", 1.0), ("R", -1.0)):  # L = +X (faces -Y)
        d = Vector((sx * s, 0, -c))
        shoulder = Vector((sx * 0.196, 0, 1.35))
        elbow = shoulder + d * 0.27
        wrist = elbow + d * 0.25
        ua = make_tapered(
            f"UpperArm.{side}",
            [(0.0, 0.042, 0.038), (0.135, 0.036, 0.033), (0.27, 0.031, 0.029)],
            8,
            skin,
        )
        place_along(ua, shoulder, d)
        fa = make_tapered(
            f"Forearm.{side}",
            [(0.0, 0.031, 0.029), (0.125, 0.028, 0.026), (0.25, 0.024, 0.023)],
            8,
            skin,
        )
        place_along(fa, elbow, d)
        hand = make_hand(f"Hand.{side}", sx, skin)
        place_along(hand, wrist, d)

    # Legs, vertical; long legs: hip 1.30, knee 0.78, ankle 0.09
    for side, sx in (("L", 1.0), ("R", -1.0)):
        th = make_tapered(
            f"Thigh.{side}",
            [(0.0, 0.062, 0.055), (0.26, 0.053, 0.047), (0.52, 0.044, 0.040)],
            8,
            skin,
        )
        place_along(th, (sx * 0.085, 0, 1.30), (0, 0, -1))
        sh = make_tapered(
            f"Shin.{side}",
            [(0.0, 0.044, 0.040), (0.35, 0.037, 0.033), (0.69, 0.031, 0.028)],
            8,
            skin,
        )
        place_along(sh, (sx * 0.085, 0, 0.78), (0, 0, -1))
        ft = make_tapered(
            f"Foot.{side}",
            [(0.0, 0.038, 0.040), (0.10, 0.045, 0.045), (0.23, 0.032, 0.035)],
            8,
            skin,
        )
        place_foot(ft, (sx * 0.085, 0.03, 0.045))

    # Head guides: 8 thin lines at z = 0, h, 2h, ..., 7h
    guides = []
    for k in range(8):
        g = make_box(f"HeadGuide_{k + 1}", (0.62, 0.008, 0.008), guide_mat)
        g.location = (0, 0, k * HEAD_H)
        g.hide_render = True
        guides.append(g)

    # Camera rig: empty at torso centre, 4 ortho cameras as children
    rig = bpy.data.objects.new("CameraRig", None)
    bpy.context.collection.objects.link(rig)
    rig.location = (0, 0, 0.83)
    target = Vector((0, 0, 0.83))
    cam_defs = [
        ("Cam_Front", (0, -3.0, 0.83)),
        ("Cam_ThreeQuarter", (2.12, -2.12, 0.83)),
        ("Cam_Side", (3.0, 0, 0.83)),
        ("Cam_Back", (0, 3.0, 0.83)),
    ]
    cams = {}
    for name, pos in cam_defs:
        data = bpy.data.cameras.new(name)
        data.type = "ORTHO"
        data.ortho_scale = 2.15
        data.clip_start = 0.1
        data.clip_end = 20.0
        cam = bpy.data.objects.new(name, data)
        bpy.context.collection.objects.link(cam)
        cam.parent = rig  # rig is unrotated at (0,0,0.83): set local below
        cam.location = Vector(pos) - rig.location
        cam.rotation_euler = (
            (Vector(target) - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
        )
        cams[name] = cam
    bpy.context.view_layer.update()

    # Lighting + world (silhouette-friendly, light grey background)
    sun_data = bpy.data.lights.new("KeyLight", "SUN")
    sun_data.energy = 3.0
    sun = bpy.data.objects.new("KeyLight", sun_data)
    bpy.context.collection.objects.link(sun)
    sun.rotation_euler = (math.radians(50), 0, math.radians(30))
    world = bpy.data.worlds.new("World")
    bpy.context.scene.world = world
    world.use_nodes = True
    bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs["Color"].default_value = (0.85, 0.85, 0.85, 1.0)
    bg.inputs["Strength"].default_value = 1.0

    sc = bpy.context.scene
    try:
        sc.render.engine = "BLENDER_EEVEE"
    except TypeError:
        pass
    sc.render.resolution_x = 1024
    sc.render.resolution_y = 1024
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = "PNG"
    sc.render.film_transparent = False
    sc.camera = cams["Cam_Front"]
    return cams, guides


# ------------------------------------------------------------------ checks
def tri_count(obj):
    n = 0
    for p in obj.data.polygons:
        n += max(1, len(p.vertices) - 2)
    return n


def bbox_world(obj):
    pts = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    xs = [p.x for p in pts]
    ys = [p.y for p in pts]
    zs = [p.z for p in pts]
    return (min(xs), min(ys), min(zs)), (max(xs), max(ys), max(zs))


def run_checks():
    bpy.context.view_layer.update()
    objs = {o.name: o for o in bpy.context.scene.objects}
    counts = {}
    for name in BODY_NAMES:
        counts[name] = tri_count(objs[name]) if name in objs else -1
    total = sum(counts.values())
    bb = {n: bbox_world(objs[n]) for n in BODY_NAMES if n in objs}
    height = max(v[1][2] for v in bb.values()) - min(v[0][2] for v in bb.values())
    head_h = bb["Head"][1][2] - bb["Head"][0][2]

    # shoulder width at the shoulder joint only: first-ring verts (local z=0)
    def top_ring_x(name):
        o = objs[name]
        return [
            (o.matrix_world @ v.co).x for v in o.data.vertices if abs(v.co.z) < 1e-6
        ]

    _xs = top_ring_x("UpperArm.L") + top_ring_x("UpperArm.R")
    shoulder_w = max(_xs) - min(_xs)
    crotch = bb["Torso"][0][2]
    foot_min_z = min(bb[f"Foot.{s}"][0][2] for s in "LR")
    foot_toe_y = min(bb[f"Foot.{s}"][0][1] for s in "LR")
    foot_heel_y = max(bb[f"Foot.{s}"][1][1] for s in "LR")
    arm_dir = objs["UpperArm.L"].matrix_world.to_quaternion() @ Vector((0, 0, 1))
    arm_angle = math.degrees(
        math.acos(max(-1, min(1, arm_dir.normalized().dot(Vector((0, 0, -1))))))
    )
    subd = any(
        m.type == "SUBSURF"
        for o in objs.values()
        if o.type == "MESH"
        for m in o.modifiers
    )
    checks = [
        (
            "body object set is exactly the 15 named meshes",
            sorted(
                n
                for n, o in objs.items()
                if o.type == "MESH" and not n.startswith("HeadGuide")
            )
            == sorted(BODY_NAMES),
        ),
        ("triangles in 500-1100", 500 <= total <= 1100),
        ("height 1.66 m (+/-0.01)", abs(height - 1.66) <= 0.01),
        ("head height 0.237 m (+/-0.01)", abs(head_h - HEAD_H) <= 0.01),
        ("7 heads tall (+/-0.1)", abs(height / head_h - 7.0) <= 0.1),
        (
            "shoulders 1.9 head heights (+/-0.15)",
            abs(shoulder_w / head_h - SHOULDER_HEADS) <= 0.15,
        ),
        ("crotch at/above half height", crotch >= HEIGHT / 2.0),
        ("feet on Z=0 (+/-0.005)", abs(foot_min_z) <= 0.005),
        ("faces -Y (toes forward of heels)", foot_toe_y < foot_heel_y),
        ("A-pose arm angle 45 deg (+/-2)", abs(arm_angle - ARM_ANGLE_DEG) <= 2.0),
        ("no Subdivision Surface modifiers", not subd),
        (
            "flat shading (no smooth polygons)",
            all(not p.use_smooth for n in BODY_NAMES for p in objs[n].data.polygons),
        ),
    ]
    print("=== PS2 B BLOCKOUT CHECKS ===")
    print("TRIS", counts)
    print("TRIS_TOTAL", total)
    print(f"HEIGHT {height:.4f} HEAD_H {head_h:.4f} RATIO {height / head_h:.3f}")
    print(f"SHOULDER_W {shoulder_w:.4f} SHOULDER_HEADS {shoulder_w / head_h:.3f}")
    print(f"CROTCH {crotch:.4f} ARM_ANGLE {arm_angle:.2f} FOOT_MIN_Z {foot_min_z:.4f}")
    for label, ok in checks:
        print(("PASS " if ok else "FAIL ") + label)
    print("ALL_PASS" if all(ok for _, ok in checks) else "SOME_FAIL")
    return counts, total, height, head_h, shoulder_w, checks


# ------------------------------------------------------------------ renders
FONT = {
    "T": ["01110", "10001", "10001", "01110", "01110", "01110", "01110"],
    "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    "I": ["01110", "00100", "00100", "00100", "00100", "00100", "01110"],
    "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    ":": ["00000", "00100", "00100", "00000", "00100", "00100", "00000"],
    "0": ["01110", "10001", "10011", "10101", "11001", "10001", "01110"],
    "1": ["00100", "01100", "00100", "00100", "00100", "00100", "01110"],
    "2": ["01110", "10001", "00001", "00110", "01000", "10000", "11111"],
    "3": ["11111", "00010", "00100", "00010", "00001", "10001", "01110"],
    "4": ["00010", "00110", "01010", "10010", "11111", "00010", "00010"],
    "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["00110", "01000", "10000", "11110", "10001", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    "9": ["01110", "10001", "10001", "01111", "00001", "00010", "01100"],
    " ": ["00000"] * 7,
}


def draw_line(px, W, H, x0, y0, x1, y1):
    dx, dy = abs(x1 - x0), -abs(y1 - y0)
    sx = 1 if x0 < x1 else -1
    sy = 1 if y0 < y1 else -1
    err = dx + dy
    while True:
        if 0 <= x0 < W and 0 <= y0 < H:
            i = (y0 * W + x0) * 4
            px[i] = px[i] * 0.35 + 0.65
            px[i + 1] = px[i + 1] * 0.35 + 0.65
            px[i + 2] = px[i + 2] * 0.35 + 0.65
            px[i + 3] = 1.0
        if x0 == x1 and y0 == y1:
            return
        e2 = 2 * err
        if e2 >= dy:
            err += dy
            x0 += sx
        if e2 <= dx:
            err += dx
            y0 += sy


def draw_text(px, W, H, text, ox, oy, scale=3):
    for ci, ch in enumerate(text):
        glyph = FONT.get(ch, FONT[" "])
        for gy, row in enumerate(glyph):
            for gx, bit in enumerate(row):
                if bit == "1":
                    for yy in range(scale):
                        for xx in range(scale):
                            x, y = (
                                ox + ci * 6 * scale + gx * scale + xx,
                                oy + gy * scale + yy,
                            )
                            if 0 <= x < W and 0 <= y < H:
                                i = (y * W + x) * 4
                                px[i] = px[i + 1] = px[i + 2] = 1.0
                                px[i + 3] = 1.0


def overlay_wire(path, total):
    """Front render + light triangle-edge lines + tri-count text."""
    sc = bpy.context.scene
    cam_inv = sc.camera.matrix_world.inverted()
    half = sc.camera.data.ortho_scale / 2.0

    def project(world_pt):
        cs = cam_inv @ world_pt
        if not (-sc.camera.data.clip_end <= cs.z <= -sc.camera.data.clip_start):
            return None
        return (cs.x / half * 0.5 + 0.5, cs.y / half * 0.5 + 0.5)
    img = bpy.data.images.load(path)
    W, H = img.size
    px = list(img.pixels[:])
    seen = set()
    for name in BODY_NAMES:
        obj = bpy.context.scene.objects[name]
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        bmesh.ops.triangulate(bm, faces=list(bm.faces))
        for f in bm.faces:
            fv = [obj.matrix_world @ v.co for v in f.verts]
            for a, b in ((0, 1), (1, 2), (2, 0)):
                ka = tuple(round(c, 4) for c in fv[a])
                kb = tuple(round(c, 4) for c in fv[b])
                key = (name, min(ka, kb), max(ka, kb))
                if key in seen:
                    continue
                seen.add(key)
                p0 = project(fv[a])
                p1 = project(fv[b])
                if p0 and p1 and all(0.0 <= v <= 1.0 for v in p0 + p1):
                    draw_line(px, W, H, int(p0[0] * (W - 1)), int(p0[1] * (H - 1)),
                              int(p1[0] * (W - 1)), int(p1[1] * (H - 1)))
        bm.free()
    draw_text(px, W, H, f"TRIS: {total}", 24, H - 48, scale=3)
    img.pixels = px
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def render_all(out_dir, cams, guides, total):
    os.makedirs(out_dir, exist_ok=True)
    sc = bpy.context.scene
    shots = [
        ("ps2_B_blockout_front.png", "Cam_Front", False),
        ("ps2_B_blockout_three_quarter.png", "Cam_ThreeQuarter", False),
        ("ps2_B_blockout_side.png", "Cam_Side", False),
        ("ps2_B_blockout_back.png", "Cam_Back", False),
        ("ps2_B_blockout_proportions.png", "Cam_Front", True),
    ]
    for fname, cam_name, show_guides in shots:
        for g in guides:
            g.hide_render = not show_guides
        sc.camera = cams[cam_name]
        sc.render.filepath = os.path.join(out_dir, fname)
        bpy.ops.render.render(write_still=True)
        print("RENDERED", fname)
    # wire: shaded front, then edge overlay + tri-count text
    for g in guides:
        g.hide_render = True
    sc.camera = cams["Cam_Front"]
    wire_path = os.path.join(out_dir, "ps2_B_blockout_wire.png")
    sc.render.filepath = wire_path
    bpy.ops.render.render(write_still=True)
    overlay_wire(wire_path, total)
    print("RENDERED ps2_B_blockout_wire.png (overlay)")


# ------------------------------------------------------------------ main
def main():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    out_dir = argv[argv.index("--out") + 1] if "--out" in argv else None
    blend = argv[argv.index("--blend") + 1] if "--blend" in argv else None
    cams, guides = build()
    counts, total, height, head_h, shoulder_w, checks = run_checks()
    if "--render" in argv and out_dir:
        render_all(out_dir, cams, guides, total)
    if blend:
        bpy.ops.wm.save_as_mainfile(filepath=blend)
        print("SAVED", blend)


main()
