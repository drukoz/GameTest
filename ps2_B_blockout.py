# ps2_B_blockout.py -- Step 1 (Blockout) for character option B, "Pop idol".
# Source: ps2_character_spec.md (T-17). Builds from a cleared scene:
# 15 separate body meshes (bmesh tapered cylinders / blocks), three
# Principled materials, Workbench CamPivot/Cam rig, head-guide bars
# and wire-frame duplicates + tris Text object for the previews.
# Usage:
#   blender -b --python ps2_B_blockout.py -- --blend ps2_B_blockout.blend
#   blender -b --python ps2_B_blockout.py -- --blend ps2_B_blockout.blend \
#           --render --out <dir>
import bpy, bmesh, math, os, sys
from mathutils import Vector, Matrix

# ------------------------------------------------------------------ spec
HEIGHT = 1.66
HEADS = 7
HEAD_H = HEIGHT / HEADS  # 0.237142... (spec: 1.66 / 0.237)
CHIN_Z = HEIGHT - HEAD_H  # 1.422857...
SHOULDER_HEADS = 1.9  # B: shoulders ~1.9 head heights
ARM_ANGLE_DEG = 45.0  # A-pose, 45 deg down from horizontal
ROUGHNESS = 0.85
SPEC_IOR = 0.1
CROTCH_Z = 0.86  # 0.518 of height (spec check: 0.50-0.56)
SHOULDER_Z = 1.36  # torso shoulder line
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
# B blockout colours (spec section 2, sRGB hex)
COL_SKIN = "#D6B39C"
COL_BODY = "#B07A8F"
COL_FEET = "#6B6B6B"


def hex_to_srgb(h):
    return tuple(int(h[i : i + 2], 16) / 255.0 for i in (1, 3, 5))


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def clear_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for coll in (
        bpy.data.meshes,
        bpy.data.materials,
        bpy.data.cameras,
        bpy.data.lights,
        bpy.data.curves,
    ):
        for block in list(coll):
            if block.users == 0:
                coll.remove(block)


def make_material(name, hexcolor):
    """Plain Principled BSDF (spec section 4): Roughness 0.85,
    Specular IOR Level 0.1, Metallic 0, no other nodes. Viewport
    display colour set to the same base colour."""
    lin = tuple(srgb_to_linear(c) for c in hex_to_srgb(hexcolor))
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (lin[0], lin[1], lin[2], 1.0)
    bsdf.inputs["Roughness"].default_value = ROUGHNESS
    bsdf.inputs["Specular IOR Level"].default_value = SPEC_IOR
    bsdf.inputs["Metallic"].default_value = 0.0
    mat.diffuse_color = (lin[0], lin[1], lin[2], 1.0)
    return mat


def finish_mesh(name, bm, mat):
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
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
    Rings bridged by hand in bmesh, end rings capped by fans."""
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


def tri_count(obj):
    n = 0
    for p in obj.data.polygons:
        n += max(1, len(p.vertices) - 2)
    return n


# ------------------------------------------------------------------ build
def build():
    clear_scene()
    m_skin = make_material("M_Skin", COL_SKIN)  # Head, Neck, Hands
    m_body = make_material("M_Body", COL_BODY)  # Torso, arms, legs
    m_feet = make_material("M_Feet", COL_FEET)  # Foot.L/.R
    m_guide = make_material("M_Guide", "#FF1A1A")  # bright red guide bars
    m_wire = make_material("M_Wire", "#FFFF66")  # bright yellow wire/text

    # Head: 8-sided, narrow jaw -> widest at 0.10 m -> crown narrows to top
    head = make_tapered(
        "Head",
        [
            (0.0, 0.048, 0.052),
            (0.10, 0.080, 0.070),
            (0.20, 0.075, 0.064),
            (HEAD_H, 0.045, 0.045),
        ],
        8,
        m_skin,
    )
    place_along(head, (0, 0, CHIN_Z), (0, 0, 1))

    # Neck: 6-sided tapered cylinder, shoulder line -> chin
    neck = make_tapered("Neck", [(0.0, 0.034, 0.032), (0.07, 0.030, 0.028)], 6, m_skin)
    place_along(neck, (0, 0, SHOULDER_Z), (0, 0, 1))

    # Torso: 8-sided loft, crotch 0.86 -> pelvis, slim waist at 1.05,
    # chest at 1.25, wide shoulder ring at 1.36 (width 0.44 m)
    torso = make_tapered(
        "Torso",
        [
            (0.0, 0.140, 0.085),
            (0.19, 0.095, 0.062),
            (0.39, 0.160, 0.080),
            (0.50, 0.220, 0.075),
        ],
        8,
        m_body,
    )
    place_along(torso, (0, 0, CROTCH_Z), (0, 0, 1))

    # Arms, A-pose 45 deg down from horizontal (45 deg from vertical),
    # tilted 10 deg forward of the torso plane; roots inside the
    # torso's shoulder ring
    s45 = math.sin(math.radians(ARM_ANGLE_DEG))
    c45 = math.cos(math.radians(ARM_ANGLE_DEG))
    fy = -math.sin(math.radians(10.0)) * c45  # slight forward (-Y)
    fz = -math.cos(math.radians(10.0)) * c45
    for side, sx in (("L", 1.0), ("R", -1.0)):  # L = +X (faces -Y)
        d = Vector((sx * s45, fy, fz))
        shoulder = Vector((sx * 0.19, 0, 1.33))
        elbow = shoulder + d.normalized() * 0.27
        wrist = elbow + d.normalized() * 0.25
        ua = make_tapered(
            f"UpperArm.{side}",
            [(0.0, 0.042, 0.038), (0.135, 0.036, 0.033), (0.27, 0.031, 0.029)],
            8,
            m_body,
        )
        place_along(ua, shoulder, d)
        fa = make_tapered(
            f"Forearm.{side}",
            [(0.0, 0.031, 0.029), (0.125, 0.028, 0.026), (0.25, 0.024, 0.023)],
            8,
            m_body,
        )
        place_along(fa, elbow, d)
        hand = make_hand(f"Hand.{side}", sx, m_skin)
        place_along(hand, wrist, d)

    # Legs, vertical, long: hip 0.90 -> knee 0.48 (thigh 0.42) ->
    # ankle 0.08 (shin 0.40). Thigh tops sit inside the pelvis ring.
    for side, sx in (("L", 1.0), ("R", -1.0)):
        th = make_tapered(
            f"Thigh.{side}",
            [(0.0, 0.062, 0.056), (0.21, 0.052, 0.046), (0.42, 0.042, 0.038)],
            8,
            m_body,
        )
        place_along(th, (sx * 0.075, 0, 0.90), (0, 0, -1))
        sh = make_tapered(
            f"Shin.{side}",
            [(0.0, 0.042, 0.038), (0.20, 0.036, 0.033), (0.40, 0.030, 0.027)],
            8,
            m_body,
        )
        place_along(sh, (sx * 0.075, 0, 0.48), (0, 0, -1))
        ft = make_tapered(
            f"Foot.{side}",
            [(0.0, 0.038, 0.040), (0.10, 0.045, 0.045), (0.23, 0.032, 0.035)],
            8,
            m_feet,
        )
        place_foot(ft, (sx * 0.082, 0.03, 0.045))

    # Head guides: 8 bars 1.4 m wide at Y = +0.5 (behind the character),
    # Z = k * H/7, k = 0..7. Hidden in every view except proportions.
    guides = []
    for k in range(8):
        g = make_box(f"HeadGuide_{k + 1}", (1.4, 0.005, 0.005), m_guide)
        g.location = (0, 0.5, k * HEAD_H)
        g.hide_render = True
        guides.append(g)

    # Camera rig (spec section 5): CamPivot at origin, Cam parented at
    # local (0, -8, H/2), rotation (90, 0, 0), ortho H x 1.15.
    pivot = bpy.data.objects.new("CamPivot", None)
    bpy.context.collection.objects.link(pivot)
    pivot.location = (0, 0, 0)
    cam_data = bpy.data.cameras.new("Cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = HEIGHT * 1.15
    cam_data.clip_start = 0.1
    cam_data.clip_end = 20.0
    cam = bpy.data.objects.new("Cam", cam_data)
    bpy.context.collection.objects.link(cam)
    cam.parent = pivot
    cam.location = (0, -8, HEIGHT / 2.0)
    cam.rotation_euler = (math.radians(90), 0, 0)
    bpy.context.view_layer.update()

    # Render setup (spec section 5): Workbench, Studio lighting,
    # Material colours, no cavity / shadows, black object outline,
    # flat grey world, film not transparent, 1024 x 1024 at 100 %.
    world = bpy.data.worlds.new("World")
    bpy.context.scene.world = world
    world.use_nodes = False
    world.color = (0.5, 0.5, 0.5)
    sc = bpy.context.scene
    try:
        sc.render.engine = "BLENDER_WORKBENCH"
    except TypeError:
        pass
    sc.render.resolution_x = 1024
    sc.render.resolution_y = 1024
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = "PNG"
    sc.render.film_transparent = False
    sh = sc.display.shading
    sh.light = "STUDIO"
    sh.color_type = "MATERIAL"
    sh.show_cavity = False
    sh.show_shadows = False
    sh.show_object_outline = True
    sh.object_outline_color = (0.0, 0.0, 0.0)
    sh.background_type = "WORLD"
    sc.camera = cam

    # Wire duplicates (spec section 5): one per body part, same mesh
    # data copied, Triangulate then Wireframe (Replace Original ON,
    # 0.003 m absolute). Hidden in every view except the wire view.
    total = sum(tri_count(bpy.context.scene.objects[n]) for n in BODY_NAMES)
    wire_dups = []
    for name in BODY_NAMES:
        src = bpy.context.scene.objects[name]
        dup_data = src.data.copy()
        dup_data.materials.clear()
        dup_data.materials.append(m_wire)
        dup = bpy.data.objects.new(f"Wire_{name}", dup_data)
        bpy.context.collection.objects.link(dup)
        dup.matrix_world = src.matrix_world.copy()
        dup.modifiers.new("Triangulate", "TRIANGULATE")
        wf = dup.modifiers.new("Wireframe", "WIREFRAME")
        wf.use_replace = True
        wf.thickness = 0.003
        wf.use_even_offset = False
        wf.use_relative_offset = False
        dup.hide_render = True
        wire_dups.append(dup)

    # Tris text (spec section 5): parented to the camera, top-left,
    # >= 40 px tall in the image. Hidden except the wire view.
    text_data = bpy.data.curves.new("TrisText", "FONT")
    text_data.body = f"{total} tris"
    text_data.size = 0.09
    text_data.align_x = "LEFT"
    text_data.align_y = "TOP"
    text_data.materials.append(m_wire)
    text_obj = bpy.data.objects.new("TrisText", text_data)
    bpy.context.collection.objects.link(text_obj)
    text_obj.parent = cam
    text_obj.location = (-0.88, 0.82, -0.5)
    text_obj.hide_render = True
    bpy.context.view_layer.update()
    return pivot, guides, wire_dups, text_obj, total


# ------------------------------------------------------------------ checks
def bbox_world(obj):
    pts = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    xs = [p.x for p in pts]
    ys = [p.y for p in pts]
    zs = [p.z for p in pts]
    return (min(xs), min(ys), min(zs)), (max(xs), max(ys), max(zs))


def _aabbs_overlap(a, b, tol=0.001):
    return (
        a[0][0] <= b[1][0] + tol
        and b[0][0] <= a[1][0] + tol
        and a[0][1] <= b[1][1] + tol
        and b[0][1] <= a[1][1] + tol
        and a[0][2] <= b[1][2] + tol
        and b[0][2] <= a[1][2] + tol
    )


def _point_in_expanded_bbox(pt, bb, tol=0.01):
    return all(bb[0][i] - tol <= pt[i] <= bb[1][i] + tol for i in range(3))


def run_checks():
    bpy.context.view_layer.update()
    objs = {o.name: o for o in bpy.context.scene.objects}
    counts = {n: tri_count(objs[n]) if n in objs else -1 for n in BODY_NAMES}
    total = sum(counts.values())
    bb = {n: bbox_world(objs[n]) for n in BODY_NAMES if n in objs}
    height = max(v[1][2] for v in bb.values()) - min(v[0][2] for v in bb.values())
    head_h = bb["Head"][1][2] - bb["Head"][0][2]
    shoulder_w = bb["Torso"][1][0] - bb["Torso"][0][0]  # widest torso ring
    crotch = bb["Torso"][0][2]
    torso_h = bb["Torso"][1][2] - bb["Torso"][0][2]
    thigh_len = bb["Thigh.L"][1][2] - bb["Thigh.L"][0][2]
    shin_len = bb["Shin.L"][1][2] - bb["Shin.L"][0][2]
    foot_min_z = min(bb[f"Foot.{s}"][0][2] for s in "LR")
    arm_dir = objs["UpperArm.L"].matrix_world.to_quaternion() @ Vector((0, 0, 1))
    arm_angle = math.degrees(
        math.acos(max(-1, min(1, arm_dir.normalized().dot(Vector((0, 0, -1))))))
    )
    # pelvis half-width from the torso's first ring (local z = 0)
    pelvis_rx = max(
        abs(v.co.x) for v in objs["Torso"].data.vertices if abs(v.co.z) < 1e-6
    )
    leg_max_x = max(
        max(abs(bb[n][0][0]), abs(bb[n][1][0]))
        for n in ("Thigh.L", "Thigh.R", "Shin.L", "Shin.R", "Foot.L", "Foot.R")
    )

    # root-of-child inside parent bbox (within 1 cm) -- spec section 3:
    # every part touches or overlaps its neighbour, nothing floats.
    def root_pt(name, local):
        return objs[name].matrix_world @ Vector(local)

    root_pairs = [
        ("Neck origin in Torso", root_pt("Neck", (0, 0, 0)), bb["Torso"]),
        ("Neck top in Head", root_pt("Neck", (0, 0, 0.07)), bb["Head"]),
        ("Head chin in Neck", root_pt("Head", (0, 0, 0)), bb["Neck"]),
        ("UpperArm.L root in Torso", root_pt("UpperArm.L", (0, 0, 0)), bb["Torso"]),
        ("UpperArm.R root in Torso", root_pt("UpperArm.R", (0, 0, 0)), bb["Torso"]),
        ("Thigh.L root in Torso", root_pt("Thigh.L", (0, 0, 0)), bb["Torso"]),
        ("Thigh.R root in Torso", root_pt("Thigh.R", (0, 0, 0)), bb["Torso"]),
        (
            "Forearm.L root in UpperArm.L",
            root_pt("Forearm.L", (0, 0, 0)),
            bb["UpperArm.L"],
        ),
        (
            "Forearm.R root in UpperArm.R",
            root_pt("Forearm.R", (0, 0, 0)),
            bb["UpperArm.R"],
        ),
        ("Hand.L root in Forearm.L", root_pt("Hand.L", (0, 0, 0)), bb["Forearm.L"]),
        ("Hand.R root in Forearm.R", root_pt("Hand.R", (0, 0, 0)), bb["Forearm.R"]),
        ("Shin.L root in Thigh.L", root_pt("Shin.L", (0, 0, 0)), bb["Thigh.L"]),
        ("Shin.R root in Thigh.R", root_pt("Shin.R", (0, 0, 0)), bb["Thigh.R"]),
        ("Foot.L top in Shin.L", root_pt("Foot.L", (0, 0.04, 0.0)), bb["Shin.L"]),
        ("Foot.R top in Shin.R", root_pt("Foot.R", (0, 0.04, 0.0)), bb["Shin.R"]),
    ]
    # spec check 5: joint bounding boxes overlap or touch
    joint_pairs = [
        ("Head", "Neck"),
        ("Neck", "Torso"),
        ("Torso", "UpperArm.L"),
        ("Torso", "UpperArm.R"),
        ("UpperArm.L", "Forearm.L"),
        ("UpperArm.R", "Forearm.R"),
        ("Forearm.L", "Hand.L"),
        ("Forearm.R", "Hand.R"),
        ("Torso", "Thigh.L"),
        ("Torso", "Thigh.R"),
        ("Thigh.L", "Shin.L"),
        ("Thigh.R", "Shin.R"),
        ("Shin.L", "Foot.L"),
        ("Shin.R", "Foot.R"),
    ]
    expected = sorted(
        BODY_NAMES
        + ["CamPivot", "Cam", "TrisText"]
        + [f"HeadGuide_{k}" for k in range(1, 9)]
        + [f"Wire_{n}" for n in BODY_NAMES]
    )
    bad_mods = [
        o.name
        for o in objs.values()
        if o.type == "MESH"
        for m in o.modifiers
        if m.type in ("SUBSURF", "MULTIRES")
    ]
    mat_ok = True
    for mname in ("M_Skin", "M_Body", "M_Feet"):
        bsdf = next(
            n
            for n in objs and bpy.data.materials[mname].node_tree.nodes
            if n.type == "BSDF_PRINCIPLED"
        )
        mat_ok &= (
            abs(bsdf.inputs["Roughness"].default_value - ROUGHNESS) < 1e-6
            and abs(bsdf.inputs["Specular IOR Level"].default_value - SPEC_IOR) < 1e-6
            and abs(bsdf.inputs["Metallic"].default_value) < 1e-6
        )
    # facing: foot toe (local z max) is at more negative Y than the heel
    foot_ok = all(
        (objs[f"Foot.{s}"].matrix_world @ Vector((0, 0, 0.23))).y
        < (objs[f"Foot.{s}"].matrix_world @ Vector((0, 0, 0))).y
        for s in "LR"
    )
    checks = [
        (
            "object list is 15 body + CamPivot/Cam + 8 guides + 15 wire dups + text",
            sorted(objs) == expected,
        ),
        ("triangles in 500-1100", 500 <= total <= 1100),
        ("height 1.66 m within 2%", abs(height - HEIGHT) <= 0.02 * HEIGHT),
        ("min Z = 0 within 1 cm", abs(foot_min_z) <= 0.01),
        ("head height = H/7 within 5%", abs(head_h - HEAD_H) <= 0.05 * HEAD_H),
        (
            "shoulder width on torso 1.9 heads within 0.2",
            abs(shoulder_w / head_h - SHOULDER_HEADS) <= 0.2,
        ),
        ("crotch between 0.50 and 0.56 of height", 0.50 <= crotch / height <= 0.56),
        ("torso height >= 2 heads", torso_h >= 2.0 * head_h),
        ("thigh length >= shin length", thigh_len >= shin_len),
        (
            "no leg part past the pelvis half-width (+0.005)",
            leg_max_x <= pelvis_rx + 0.005,
        ),
        ("feet on Z=0 (+/-0.005)", abs(foot_min_z) <= 0.005),
        ("faces -Y (toes forward of heels)", foot_ok),
        (
            "A-pose arm angle 45 deg from vertical (+/-3)",
            abs(arm_angle - ARM_ANGLE_DEG) <= 3.0,
        ),
        ("no Subdivision/Multires on any mesh object", not bad_mods),
        (
            "flat shading (no smooth polygons)",
            all(not p.use_smooth for n in BODY_NAMES for p in objs[n].data.polygons),
        ),
        ("materials Roughness 0.85 / Specular IOR 0.1 / Metallic 0", mat_ok),
        (
            "joint bounding boxes overlap or touch",
            all(_aabbs_overlap(bb[a], bb[b]) for a, b in joint_pairs),
        ),
    ]
    checks += [
        (f"root: {label}", _point_in_expanded_bbox(pt, parent))
        for label, pt, parent in root_pairs
    ]
    print("=== PS2 B BLOCKOUT CHECKS ===")
    print("TRIS", counts)
    print("TRIS_TOTAL", total)
    print(f"HEIGHT {height:.4f} HEAD_H {head_h:.4f} RATIO {height / head_h:.3f}")
    print(f"SHOULDER_W {shoulder_w:.4f} SHOULDER_HEADS {shoulder_w / head_h:.3f}")
    print(
        f"CROTCH {crotch:.4f} CROTCH_RATIO {crotch / height:.4f} TORSO_H {torso_h:.4f}"
    )
    print(
        f"THIGH_LEN {thigh_len:.4f} SHIN_LEN {shin_len:.4f} ARM_ANGLE {arm_angle:.2f}"
    )
    print(
        f"FOOT_MIN_Z {foot_min_z:.4f} PELVIS_RX {pelvis_rx:.4f} LEG_MAX_X {leg_max_x:.4f}"
    )
    for label, ok in checks:
        print(("PASS " if ok else "FAIL ") + label)
    print("ALL_PASS" if all(ok for _, ok in checks) else "SOME_FAIL")
    return counts, total, height, head_h, shoulder_w, checks


# ------------------------------------------------------------------ renders
def render_all(out_dir, pivot, guides, wire_dups, text_obj):
    os.makedirs(out_dir, exist_ok=True)
    sc = bpy.context.scene
    shots = [
        ("ps2_B_blockout_front.png", 0, False, False),
        ("ps2_B_blockout_three_quarter.png", 45, False, False),
        ("ps2_B_blockout_side.png", 90, False, False),
        ("ps2_B_blockout_back.png", 180, False, False),
        ("ps2_B_blockout_proportions.png", 0, True, False),
        ("ps2_B_blockout_wire.png", 0, False, True),
    ]
    for fname, deg, show_guides, show_wire in shots:
        pivot.rotation_euler = (0, 0, math.radians(deg))
        for g in guides:
            g.hide_render = not show_guides
        for d in wire_dups:
            d.hide_render = not show_wire
        text_obj.hide_render = not show_wire
        bpy.context.view_layer.update()
        sc.render.filepath = os.path.join(out_dir, fname)
        bpy.ops.render.render(write_still=True)
        print("RENDERED", fname)
    # leave the saved file in the plain front-view state
    pivot.rotation_euler = (0, 0, 0)
    for g in guides:
        g.hide_render = True
    for d in wire_dups:
        d.hide_render = True
    text_obj.hide_render = True


def _load_pixels(path):
    img = bpy.data.images.load(path)
    px = list(img.pixels[:])
    size = img.size[:]
    bpy.data.images.remove(img)
    return px, size


def check_front_render(path):
    px, (W, H) = _load_pixels(path)
    bg = px[:3]
    xs, ys = [], []
    for y in range(H):
        for x in range(W):
            i = (y * W + x) * 4
            if (
                abs(px[i] - bg[0]) > 0.02
                or abs(px[i + 1] - bg[1]) > 0.02
                or abs(px[i + 2] - bg[2]) > 0.02
            ):
                xs.append(x)
                ys.append(y)
    span = (max(ys) - min(ys) + 1) / H if ys else 0.0
    centre = sum(xs) / len(xs) if xs else 0.0
    ok = 0.70 <= span <= 0.95 and abs(centre - W / 2.0) <= 0.05 * W
    print(
        f"{'PASS' if ok else 'FAIL'} front silhouette spans {span:.3f} of height, "
        f"centre column {centre:.1f} (spec check 7)"
    )
    return ok


def check_wire_render(front_path, wire_path):
    # "changed" = clearly different (>0.1); a 0.02 threshold counts the
    # anti-aliasing halo around 1.6 px wireframe lines as change.
    thr = 0.1
    fpx, (W, H) = _load_pixels(front_path)
    wpx, _ = _load_pixels(wire_path)
    bg = fpx[:3]
    sil = [False] * (W * H)
    changed = [False] * (W * H)
    for idx in range(W * H):
        i = idx * 4
        sil[idx] = (abs(fpx[i] - bg[0]) > thr or abs(fpx[i + 1] - bg[1]) > thr
                    or abs(fpx[i + 2] - bg[2]) > thr)
        changed[idx] = (abs(fpx[i] - wpx[i]) > thr or abs(fpx[i + 1] - wpx[i + 1]) > thr
                        or abs(fpx[i + 2] - wpx[i + 2]) > thr)
    inside = sum(1 for s in sil if s)
    changed_inside = sum(1 for s, c in zip(sil, changed) if s and c)
    unchanged_frac = 1.0 - changed_inside / max(1, inside)
    block = False
    for y in range(H - 5):
        for x in range(W - 5):
            if all(
                sil[(y + dy) * W + x + dx] and changed[(y + dy) * W + x + dx]
                for dy in range(6)
                for dx in range(6)
            ):
                block = True
                break
        if block:
            break
    ok = unchanged_frac >= 0.75 and not block
    print(
        f"{'PASS' if ok else 'FAIL'} wire vs front: {unchanged_frac:.3f} of "
        f"silhouette unchanged, solid 6x6 changed block: {block} (spec check 8)"
    )
    return ok


# ------------------------------------------------------------------ main
def main():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    out_dir = argv[argv.index("--out") + 1] if "--out" in argv else None
    blend = argv[argv.index("--blend") + 1] if "--blend" in argv else None
    pivot, guides, wire_dups, text_obj, total = build()
    counts, total, height, head_h, shoulder_w, checks = run_checks()
    if "--render" in argv and out_dir:
        render_all(out_dir, pivot, guides, wire_dups, text_obj)
        check_front_render(os.path.join(out_dir, "ps2_B_blockout_front.png"))
        check_wire_render(
            os.path.join(out_dir, "ps2_B_blockout_front.png"),
            os.path.join(out_dir, "ps2_B_blockout_wire.png"),
        )
    if blend:
        bpy.ops.wm.save_as_mainfile(filepath=blend)
        print("SAVED", blend)


main()
