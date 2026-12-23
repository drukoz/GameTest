# PS2 Blockout - Character C, Club dancer (step 1 only)
# Clears the scene and builds the body blockout, camera rig and materials
# from nothing. Proportions: H = 1.85 m, 7 heads tall, faces -Y, feet Z=0.
# Run in Blender 5.3 (headless or GUI). Renders 6 Workbench previews and
# saves ps2_C_blockout.blend. Step 2 extends this script (clothing/gear).
import bpy
import bmesh
import math
from mathutils import Vector, Matrix

H = 1.85
HEAD = H / 7.0  # 0.2642857 m, top of head to chin

STORAGE_DIR = "/Volumes/Storage/paperclip-3d/blender/"
# Output setting (step 2 edits this block only): renders and the .blend
# go to STORAGE_DIR, plus LOCAL_OUT_DIR when set to a different folder.
# Set LOCAL_OUT_DIR = "" to render only to STORAGE_DIR.
LOCAL_OUT_DIR = "/opt/orchestrator-runner/data/scratch/92418af7-ea6a-46c5-8889-98789e1a5880/T-20/.orch/out/"


def output_dirs():
    dirs = [STORAGE_DIR]
    if LOCAL_OUT_DIR and LOCAL_OUT_DIR != STORAGE_DIR:
        dirs.append(LOCAL_OUT_DIR)
    return dirs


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


def hex_to_linear_rgb(hex_str):
    h = hex_str.lstrip("#")
    return tuple(srgb_to_linear(int(h[i : i + 2], 16) / 255.0) for i in (0, 2, 4))


def clear_scene():
    if bpy.context.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for datablocks in (
        bpy.data.meshes,
        bpy.data.curves,
        bpy.data.cameras,
        bpy.data.lights,
        bpy.data.materials,
    ):
        for block in list(datablocks):
            if block.users == 0:
                datablocks.remove(block)


def make_material(name, hex_str):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    mat.diffuse_color = hex_to_linear_rgb(hex_str) + (1.0,)
    bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = hex_to_linear_rgb(hex_str) + (1.0,)
    bsdf.inputs["Roughness"].default_value = 0.85
    bsdf.inputs["Specular IOR Level"].default_value = 0.1
    bsdf.inputs["Metallic"].default_value = 0.0
    return mat


def make_flat_material(name, rgb):
    """Plain Principled material from linear rgb (guides / wire)."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    mat.diffuse_color = rgb + (1.0,)
    bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = rgb + (1.0,)
    bsdf.inputs["Roughness"].default_value = 0.85
    bsdf.inputs["Specular IOR Level"].default_value = 0.1
    bsdf.inputs["Metallic"].default_value = 0.0
    bsdf.inputs["Emission Color"].default_value = rgb + (1.0,)
    bsdf.inputs["Emission Strength"].default_value = 1.0
    return mat


def basis_for_direction(direction):
    z = Vector(direction).normalized()
    if abs(z.z) > 0.9:
        x = Vector((1.0, 0.0, 0.0))
        y = Vector((0.0, 1.0, 0.0))
    elif abs(z.y) > 0.9:
        x = Vector((1.0, 0.0, 0.0))
        y = z.cross(x)
    else:
        x = z.cross(Vector((0.0, 1.0, 0.0))).normalized()
        y = z.cross(x)
    return x, y, z


def ellipse_ring(rx, ry, sides, offset, cx, cy, z):
    pts = []
    for i in range(sides):
        a = offset + 2.0 * math.pi * i / sides
        pts.append((cx + rx * math.cos(a), cy + ry * math.sin(a), z))
    return pts


def rect_ring(rx, ry, cx, cy, z):
    return [
        (cx + rx, cy + ry, z),
        (cx - rx, cy + ry, z),
        (cx - rx, cy - ry, z),
        (cx + rx, cy - ry, z),
    ]


def extrude_rings(bm, rings):
    """First ring becomes a face; each next ring is extruded from the
    previous top face and its new verts are moved/scaled to the ring."""
    verts = [bm.verts.new(p) for p in rings[0]]
    bm.verts.ensure_lookup_table()
    top_face = bm.faces.new(verts)
    for idx, ring in enumerate(rings[1:]):
        # New verts duplicate the previous ring's verts (same XY), so map
        # each new vert back to its previous-ring index, then take the
        # corresponding point of the new ring.
        prev_lookup = {}
        for j, p in enumerate(rings[idx]):
            prev_lookup[(round(p[0], 6), round(p[1], 6))] = j
        prev_top = top_face
        ret = bmesh.ops.extrude_face_region(bm, geom=[top_face])
        new_verts = [g for g in ret["geom"] if isinstance(g, bmesh.types.BMVert)]
        new_ids = set(id(v) for v in new_verts)
        for v in new_verts:
            v.co = ring[prev_lookup[(round(v.co.x, 6), round(v.co.y, 6))]]
        for g in ret["geom"]:
            if isinstance(g, bmesh.types.BMFace) and all(
                id(v) in new_ids for v in g.verts
            ):
                top_face = g
                break
        # extrude_face_region leaves the input face behind; from the second
        # ring on that face is an internal cap between segments, not the
        # bottom cap, so delete it (keep the first face as the bottom cap).
        if idx > 0:
            bm.faces.remove(prev_top)
    return top_face


def finish_mesh(name, bm, material, start, direction):
    start = Vector(start)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:  # flat shading on every part
        poly.use_smooth = False
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    x, y, z = basis_for_direction(direction)
    obj.matrix_world = Matrix(
        (
            (x.x, y.x, z.x, start.x),
            (x.y, y.y, z.y, start.y),
            (x.z, y.z, z.z, start.z),
            (0.0, 0.0, 0.0, 1.0),
        )
    )
    if material is not None:
        obj.data.materials.append(material)
    return obj


def make_loft(name, specs, sides, offset, material, start, direction):
    """specs: (t, rx, ry, cx, cy) along local +Z from start."""
    rings = [
        ellipse_ring(rx, ry, sides, offset, cx, cy, t) for (t, rx, ry, cx, cy) in specs
    ]
    bm = bmesh.new()
    extrude_rings(bm, rings)
    return finish_mesh(name, bm, material, start, direction)


def make_hand(name, material, start, direction):
    # Mitten block: tapered rectangular loft + one thumb wedge (inner side).
    rings = [
        rect_ring(0.045, 0.035, 0.0, 0.0, 0.0),
        rect_ring(0.048, 0.036, 0.0, 0.0, 0.095),
        rect_ring(0.038, 0.030, 0.0, 0.0, 0.19),
    ]
    bm = bmesh.new()
    extrude_rings(bm, rings)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))

    # Thumb wedge: triangular prism on the inner (-local X) / front side.
    def wedge_verts(z):
        return [
            bm.verts.new((-0.045, 0.005, z)),
            bm.verts.new((-0.078, 0.022, z)),
            bm.verts.new((-0.045, 0.038, z)),
        ]

    lo = wedge_verts(0.03)
    hi = wedge_verts(0.10)
    bm.faces.new((lo[0], lo[1], lo[2]))  # bottom cap
    bm.faces.new((hi[0], hi[2], hi[1]))  # top cap
    bm.faces.new((lo[0], lo[1], hi[1], hi[0]))  # outer side
    bm.faces.new((lo[1], lo[2], hi[2], hi[1]))  # front side
    bm.faces.new((lo[2], lo[0], hi[0], hi[2]))  # inner side
    return finish_mesh_no_recalc(name, bm, material, start, direction)


def finish_mesh_no_recalc(name, bm, material, start, direction):
    start = Vector(start)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:
        poly.use_smooth = False
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    x, y, z = basis_for_direction(direction)
    obj.matrix_world = Matrix(
        (
            (x.x, y.x, z.x, start.x),
            (x.y, y.y, z.y, start.y),
            (x.z, y.z, z.z, start.z),
            (0.0, 0.0, 0.0, 1.0),
        )
    )
    if material is not None:
        obj.data.materials.append(material)
    return obj


def make_box(name, size, location, material):
    sx, sy, sz = size
    corners = [
        (x * sx / 2.0, y * sy / 2.0, z * sz / 2.0)
        for z in (-1, 1)
        for y in (-1, 1)
        for x in (-1, 1)
    ]
    # index: bit0=x, bit1=y, bit2=z
    faces = [
        (0, 1, 3, 2),
        (4, 6, 7, 5),
        (0, 4, 5, 1),
        (2, 3, 7, 6),
        (0, 2, 6, 4),
        (1, 5, 7, 3),
    ]
    mesh = bpy.data.meshes.new(name)
    bm = bmesh.new()
    verts = [bm.verts.new(c) for c in corners]
    for f in faces:
        bm.faces.new([verts[i] for i in f])
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    for poly in mesh.polygons:
        poly.use_smooth = False
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = location
    if material is not None:
        obj.data.materials.append(material)
    return obj


def build_character(m_skin, m_body, m_feet):
    chin = H - HEAD
    # Head: 8-sided loft, chin ring narrower and pushed forward (-Y).
    make_loft(
        "Head",
        [
            (0.0, 0.078, 0.072, 0.0, -0.020),
            (0.066, 0.092, 0.088, 0.0, -0.010),
            (0.145, 0.102, 0.097, 0.0, 0.0),
            (0.224, 0.098, 0.092, 0.0, 0.0),
            (HEAD, 0.082, 0.078, 0.0, 0.0),
        ],
        8,
        math.pi / 8.0,
        m_skin,
        (0.0, 0.0, chin),
        (0.0, 0.0, 1.0),
    )
    # Neck: 6-sided, from Z 1.48 up into the head (chin 1.5857). The
    # torso top (1.53) leaves ~5.6 cm of neck visible below the chin.
    make_loft(
        "Neck",
        [
            (0.0, 0.056, 0.050, 0.0, 0.0),
            (0.08, 0.052, 0.048, 0.0, 0.0),
            (0.16, 0.050, 0.046, 0.0, 0.0),
        ],
        6,
        math.pi / 6.0,
        m_skin,
        (0.0, 0.0, 1.48),
        (0.0, 0.0, 1.0),
    )
    # Torso: 8-sided V-taper loft, pelvis Z 0.92 (crotch, half height)
    # -> waist Z 1.10-1.15 -> chest Z 1.32 (guide line 2) -> shoulder
    # ring Z 1.47 -> top Z 1.53. Pelvis 0.356 m wide = 1.35 head
    # heights, well narrower than the 0.50 m shoulder ring.
    make_loft(
        "Torso",
        [
            (0.0, 0.178, 0.115, 0.0, 0.0),  # pelvis Z 0.92
            (0.18, 0.135, 0.100, 0.0, 0.0),  # waist Z 1.10
            (0.23, 0.140, 0.102, 0.0, 0.0),  # waist Z 1.15
            (0.40, 0.190, 0.115, 0.0, 0.0),  # chest Z 1.32
            (0.55, 0.250, 0.115, 0.0, 0.0),  # shoulder Z 1.47
            (0.61, 0.210, 0.100, 0.0, 0.0),  # top Z 1.53
        ],
        8,
        0.0,  # axis-aligned rings: max X = rx, so shoulder bboxes overlap
        m_body,
        (0.0, 0.0, 0.92),
        (0.0, 0.0, 1.0),
    )
    arm_dir = {}
    for side, sign in (("L", 1.0), ("R", -1.0)):
        d = Vector((sign * 0.707, -0.07, -0.707)).normalized()
        arm_dir[side] = d
        # Shoulder joint Z 1.48. Segment lengths upper 0.32 + forearm
        # 0.28 + hand 0.19 = 0.79 m shoulder-to-fingertip, so a
        # straight-hanging arm reaches Z 0.69, mid-thigh.
        shoulder = Vector((sign * 0.29, 0.0, 1.48))
        make_loft(
            "UpperArm." + side,
            [
                (0.0, 0.072, 0.062, 0.0, 0.0),
                (0.16, 0.060, 0.054, 0.0, 0.0),
                (0.32, 0.050, 0.047, 0.0, 0.0),
            ],
            8,
            math.pi / 8.0,
            m_body,
            tuple(shoulder),
            tuple(d),
        )
        elbow = shoulder + d * 0.30
        make_loft(
            "Forearm." + side,
            [
                (0.0, 0.058, 0.054, 0.0, 0.0),
                (0.14, 0.062, 0.058, 0.0, 0.0),  # chunky, ready for gauntlets
                (0.28, 0.050, 0.047, 0.0, 0.0),
            ],
            8,
            math.pi / 8.0,
            m_body,
            tuple(elbow),
            tuple(d),
        )
        wrist = elbow + d * 0.26
        make_hand("Hand." + side, m_skin, tuple(wrist), tuple(d))
    for side, sign in (("L", 1.0), ("R", -1.0)):
        # Hip Z 0.98, inside the pelvis (torso bottom Z 0.92, pelvis
        # rx 0.178); thigh top outer X 0.171 < 0.178, so no boxy
        # overhang. Knee axis Z ~0.48, ankle axis Z ~0.08.
        hip = Vector((sign * 0.09, 0.0, 0.98))
        thigh_dir = Vector((sign * 0.04, 0.0, -1.0)).normalized()
        make_loft(
            "Thigh." + side,
            [
                (0.0, 0.088, 0.080, 0.0, 0.0),
                (0.25, 0.082, 0.075, 0.0, 0.0),
                (0.50, 0.068, 0.062, 0.0, 0.0),
            ],
            8,
            math.pi / 8.0,
            m_body,
            tuple(hip),
            tuple(thigh_dir),
        )
        knee = hip + thigh_dir * 0.44  # overlap thigh end (0.50)
        shin_dir = Vector((sign * 0.02, 0.0, -1.0)).normalized()
        # Shin top ring (0.075 x 0.070) is larger than the thigh end
        # ring (0.068 x 0.062), so the knee shows no sawtooth.
        make_loft(
            "Shin." + side,
            [
                (0.0, 0.075, 0.070, 0.0, 0.0),
                (0.22, 0.072, 0.066, 0.0, 0.0),  # calf bulge
                (0.46, 0.048, 0.045, 0.0, 0.0),
            ],
            6,
            math.pi / 6.0,
            m_body,
            tuple(knee),
            tuple(shin_dir),
        )
        ankle = knee + shin_dir * 0.44
        # Foot: 8-sided loft along -Y from heel to toe, flat on Z=0.
        make_loft(
            "Foot." + side,
            [
                (0.0, 0.045, 0.055, 0.0, 0.0),
                (0.10, 0.055, 0.060, 0.0, 0.0),
                (0.20, 0.055, 0.055, 0.0, 0.0),
                (0.31, 0.040, 0.050, 0.0, -0.010),
            ],
            8,
            math.pi / 8.0,
            m_feet,
            (ankle.x, 0.09, 0.06),
            (0.0, -1.0, 0.0),
        )


def setup_camera_rig():
    pivot = bpy.data.objects.new("CamPivot", None)
    bpy.context.scene.collection.objects.link(pivot)
    pivot.location = (0.0, 0.0, 0.0)
    cam_data = bpy.data.cameras.new("Cam")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = H * 1.15
    cam = bpy.data.objects.new("Cam", cam_data)
    bpy.context.scene.collection.objects.link(cam)
    cam.parent = pivot
    cam.location = (0.0, -8.0, H / 2.0)
    cam.rotation_euler = (math.radians(90.0), 0.0, 0.0)
    bpy.context.scene.camera = cam
    return pivot, cam


def setup_render():
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.length_unit = "METERS"
    scene.unit_settings.scale_length = 1.0
    try:
        scene.render.engine = "BLENDER_WORKBENCH"
    except TypeError:
        pass
    sh = scene.display.shading
    sh.light = "STUDIO"
    sh.color_type = "MATERIAL"
    sh.background_type = "WORLD"  # flat grey from the world Background node
    sh.use_scene_world_render = True
    sh.show_cavity = False
    sh.show_shadows = False
    sh.show_object_outline = True
    sh.object_outline_color = (0.0, 0.0, 0.0)
    world = scene.world
    world.use_nodes = True
    bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs["Color"].default_value = (0.5, 0.5, 0.5, 1.0)
    bg.inputs["Strength"].default_value = 1.0
    scene.render.resolution_x = 1024
    scene.render.resolution_y = 1024
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = False
    scene.render.image_settings.file_format = "PNG"


def tri_count(obj):
    return sum(len(poly.vertices) - 2 for poly in obj.data.polygons)


def world_bbox(obj):
    pts = [obj.matrix_world @ Vector(corner) for corner in obj.bound_box]
    return (
        Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts))),
        Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts))),
    )


def make_guides(material):
    guides = []
    for k in range(8):
        guides.append(
            make_box(
                "Guide_%d" % k, (1.4, 0.005, 0.005), (0.0, 0.5, k * HEAD), material
            )
        )
    return guides


def make_wire_duplicates(wire_material):
    dups = []
    for name in BODY_NAMES:
        src = bpy.data.objects[name]
        dup = src.copy()
        dup.data = src.data.copy()
        dup.name = name + "_Wire"
        bpy.context.scene.collection.objects.link(dup)
        dup.data.materials.clear()
        dup.data.materials.append(wire_material)
        tri = dup.modifiers.new("Triangulate", "TRIANGULATE")
        tri.quad_method = "FIXED"
        wire = dup.modifiers.new("Wireframe", "WIREFRAME")
        wire.use_replace = True
        wire.thickness = 0.003
        wire.use_even_offset = False
        wire.use_relative_offset = False
        wire.offset = 0.0
        dup.hide_render = True
        dups.append(dup)
    return dups


def make_tri_text(cam, text):
    bpy.ops.object.text_add(enter_editmode=False)
    txt = bpy.context.active_object
    txt.name = "TriCount"
    txt.data.body = text
    txt.data.size = 0.14
    txt.data.align_x = "LEFT"
    txt.data.align_y = "TOP"
    txt.parent = cam
    txt.location = (-1.02, 0.98, -0.6)
    txt.rotation_euler = (0.0, 0.0, 0.0)
    txt.hide_render = True
    return txt


def render_one(
    out_dir,
    filename,
    pivot,
    angle_deg,
    guides,
    wire_dups,
    tri_text,
    show_guides=False,
    show_wire=False,
):
    pivot.rotation_euler = (0.0, 0.0, math.radians(angle_deg))
    for g in guides:
        g.hide_render = not show_guides
    for d in wire_dups:
        d.hide_render = not show_wire
    if tri_text is not None:
        tri_text.hide_render = not show_wire
    bpy.context.scene.render.filepath = out_dir + filename
    bpy.ops.render.render(write_still=True)


def run_checks(total_tris):
    print("=== CHECKS C blockout ===")
    for name in BODY_NAMES:
        print("TRIS %s %d" % (name, tri_count(bpy.data.objects[name])))
    print("TRIS TOTAL %d (budget 500-1100)" % total_tris)
    lo = Vector((1e9, 1e9, 1e9))
    hi = Vector((-1e9, -1e9, -1e9))
    for name in BODY_NAMES:
        a, b = world_bbox(bpy.data.objects[name])
        lo = Vector((min(lo.x, a.x), min(lo.y, a.y), min(lo.z, a.z)))
        hi = Vector((max(hi.x, b.x), max(hi.y, b.y), max(hi.z, b.z)))
    print("HEIGHT maxZ %.4f (target %.4f) minZ %.4f" % (hi.z, H, lo.z))
    ha, hb = world_bbox(bpy.data.objects["Head"])
    print(
        "HEAD_HEIGHT %.4f (target %.4f) width %.4f depth %.4f"
        % (hb.z - ha.z, HEAD, hb.x - ha.x, hb.y - ha.y)
    )
    # Shoulder width at shoulder height: outermost X of the top rings of
    # the upper arms (verts within 0.06 m of each arm's top Z).
    widths = {}
    for side in ("L", "R"):
        obj = bpy.data.objects["UpperArm." + side]
        a, b = world_bbox(obj)
        xs = []
        for v in obj.data.vertices:
            w = obj.matrix_world @ v.co
            if w.z >= b.z - 0.06:
                xs.append(w.x)
        widths[side] = (min(xs), max(xs))
        print("SHOULDER %s topX %.4f..%.4f topZ %.4f" % (side, min(xs), max(xs), b.z))
    shoulder_w = widths["L"][1] - widths["R"][0]
    print(
        "SHOULDER_WIDTH %.4f m = %.3f head heights (target 2.6)"
        % (shoulder_w, shoulder_w / HEAD)
    )
    pairs = [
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
    for a_name, b_name in pairs:
        a0, a1 = world_bbox(bpy.data.objects[a_name])
        b0, b1 = world_bbox(bpy.data.objects[b_name])
        overlap = not (
            a1.x < b0.x
            or b1.x < a0.x
            or a1.y < b0.y
            or b1.y < a0.y
            or a1.z < b0.z
            or b1.z < a0.z
        )
        print("JOINT %s-%s bbox_overlap=%s" % (a_name, b_name, overlap))
    for side in ("L", "R"):
        a, b = world_bbox(bpy.data.objects["Foot." + side])
        print(
            "FOOT %s minY %.4f centreY %.4f (toe forward: minY<centreY=%s)"
            % (side, a.y, (a.y + b.y) / 2.0, a.y < (a.y + b.y) / 2.0)
        )
    # Torso-to-leg split: crotch Z = bottom of the torso.
    torso_lo, torso_hi = world_bbox(bpy.data.objects["Torso"])
    print(
        "CROTCH_Z %.4f (need 0.88-0.97) PASS=%s"
        % (torso_lo.z, 0.88 <= torso_lo.z <= 0.97)
    )
    # Visible neck: chin Z (Head bbox bottom) minus torso top Z.
    head_lo, _head_hi = world_bbox(bpy.data.objects["Head"])
    visible_neck = head_lo.z - torso_hi.z
    print(
        "VISIBLE_NECK %.4f (need >= 0.04) chinZ %.4f torsoTopZ %.4f PASS=%s"
        % (visible_neck, head_lo.z, torso_hi.z, visible_neck >= 0.04)
    )

    # Arm length: shoulder Z minus the sum of the segment lengths
    # (measured from each part's local Z extent) vs mid-thigh Z.
    def axis_len(obj):
        zs = [v.co.z for v in obj.data.vertices]
        return max(zs) - min(zs)

    for side in ("L", "R"):
        shoulder_z = bpy.data.objects["UpperArm." + side].matrix_world.translation.z
        arm_len = (
            axis_len(bpy.data.objects["UpperArm." + side])
            + axis_len(bpy.data.objects["Forearm." + side])
            + axis_len(bpy.data.objects["Hand." + side])
        )
        ta, tb = world_bbox(bpy.data.objects["Thigh." + side])
        mid_thigh_z = (ta.z + tb.z) / 2.0
        reach_z = shoulder_z - arm_len
        print(
            "ARM_LENGTH %s shoulderZ %.3f total %.3f reachZ %.3f midThighZ %.3f diff %.4f (need <= 0.05) PASS=%s"
            % (
                side,
                shoulder_z,
                arm_len,
                reach_z,
                mid_thigh_z,
                abs(reach_z - mid_thigh_z),
                abs(reach_z - mid_thigh_z) <= 0.05,
            )
        )
    for mat_name in ("M_Skin", "M_Body", "M_Feet"):
        mat = bpy.data.materials[mat_name]
        bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        print(
            "MATERIAL %s Roughness %s SpecularIORLevel %s Metallic %s BaseColor %s"
            % (
                mat_name,
                bsdf.inputs["Roughness"].default_value,
                bsdf.inputs["Specular IOR Level"].default_value,
                bsdf.inputs["Metallic"].default_value,
                tuple(round(c, 4) for c in bsdf.inputs["Base Color"].default_value),
            )
        )
    mods_bad = [
        o.name
        for o in bpy.context.scene.objects
        if o.type == "MESH"
        and any(m.type in ("SUBSURF", "MULTIRES") for m in o.modifiers)
    ]
    print("OBJECTS_WITH_SUBSURF_OR_MULTIRES %s" % mods_bad)
    print("OBJECT_LIST %s" % sorted(o.name for o in bpy.context.scene.objects))


def main():
    clear_scene()
    m_skin = make_material("M_Skin", "#A97E62")
    m_body = make_material("M_Body", "#6F6390")
    m_feet = make_material("M_Feet", "#6B6B6B")
    guide_mat = make_flat_material("M_Guide", (1.0, 0.0, 0.0))
    wire_mat = make_flat_material("M_Wire", (1.0, 1.0, 0.2))
    build_character(m_skin, m_body, m_feet)
    pivot, cam = setup_camera_rig()
    setup_render()
    guides = make_guides(guide_mat)
    total_tris = sum(tri_count(bpy.data.objects[n]) for n in BODY_NAMES)
    wire_dups = make_wire_duplicates(wire_mat)
    tri_text = make_tri_text(cam, "%d tris" % total_tris)
    views = [
        ("ps2_C_blockout_front.png", 0.0, False, False),
        ("ps2_C_blockout_three_quarter.png", 45.0, False, False),
        ("ps2_C_blockout_side.png", 90.0, False, False),
        ("ps2_C_blockout_back.png", 180.0, False, False),
        ("ps2_C_blockout_proportions.png", 0.0, True, False),
        ("ps2_C_blockout_wire.png", 0.0, False, True),
    ]
    for out_dir in output_dirs():
        for filename, angle, show_g, show_w in views:
            try:
                render_one(
                    out_dir,
                    filename,
                    pivot,
                    angle,
                    guides,
                    wire_dups,
                    tri_text,
                    show_g,
                    show_w,
                )
                print("RENDERED %s%s" % (out_dir, filename))
            except Exception as exc:
                print("RENDER FAILED %s%s : %s" % (out_dir, filename, exc))
    # Clean front-view state for the saved file.
    pivot.rotation_euler = (0.0, 0.0, 0.0)
    for g in guides:
        g.hide_render = True
    for d in wire_dups:
        d.hide_render = True
    tri_text.hide_render = True
    for out_dir in output_dirs():
        try:
            bpy.ops.wm.save_as_mainfile(filepath=out_dir + "ps2_C_blockout.blend")
            print("SAVED %sps2_C_blockout.blend" % out_dir)
        except Exception as exc:
            print("SAVE FAILED %s : %s" % (out_dir, exc))
    run_checks(total_tris)


main()
