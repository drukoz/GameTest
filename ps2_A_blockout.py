# ps2_A_blockout.py -- Step 1 (Blockout) for character A, "Street dancer".
# Clears the scene and builds, from nothing: 15 separate body meshes
# (bmesh 6/8-sided tapered lofts, beveled-style head/foot lofts, mitten
# hands with one thumb wedge), 3 Principled BSDF materials, the
# CamPivot/Cam orthographic rig, 8 head-guide bars, wireframe duplicates
# and a tri-count text label, then renders the 6 silhouette previews.
# No Subdivision Surface, no sculpting, no joining parts.
# Units: metres. Feet on Z=0, faces -Y, left side +X (.L = +X).
# Run in Blender 5.3 (e.g. via the Blender MCP server, or
# blender --background --python ps2_A_blockout.py).
# Renders and the .blend go to /Volumes/Storage/paperclip-3d/blender/ by
# default. A second folder is optional: set SECOND_OUT_DIR below, or set
# the scene custom property "ps2_second_out_dir" before running (e.g.
# blender --background --python-expr
#   "bpy.context.scene['ps2_second_out_dir'] = '/path/to/out'"
#   --python ps2_A_blockout.py). The MCP safe mode forbids os/sys
#   imports, so env vars / argv cannot be read when driven via the
#   MCP server; the custom property is the bpy-only equivalent.

import bpy
import bmesh
import math
from mathutils import Vector

# ---------------------------------------------------------------- constants
H = 1.78  # character height (m)
HEAD_H = H / 7.0  # 0.2542857... m, top of head to chin
SHOULDER_TARGET = 2.4  # shoulder width in head heights (A)
SHOULDER_Z = 1.46  # shoulder joint height = torso top (shoulder line)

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

PRIMARY_OUT_DIR = "/Volumes/Storage/paperclip-3d/blender/"
SECOND_OUT_DIR = ""  # optional second folder; "" = Mac folder only


def get_out_dirs():
    dirs = [PRIMARY_OUT_DIR]
    second = SECOND_OUT_DIR
    try:
        prop = bpy.context.scene.get("ps2_second_out_dir")
        if prop:
            second = prop
    except Exception:
        pass
    if second:
        if not second.endswith("/"):
            second = second + "/"
        if second != PRIMARY_OUT_DIR:
            dirs.append(second)
    return dirs


# ---------------------------------------------------------------- helpers
def srgb_to_linear(c):
    if c <= 0.04045:
        return c / 12.92
    return ((c + 0.055) / 1.055) ** 2.4


def hex_to_linear(hex_str):
    r = srgb_to_linear(int(hex_str[1:3], 16) / 255.0)
    g = srgb_to_linear(int(hex_str[3:5], 16) / 255.0)
    b = srgb_to_linear(int(hex_str[5:7], 16) / 255.0)
    return (r, g, b)


def clear_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for mesh in list(bpy.data.meshes):
        if mesh.users == 0:
            bpy.data.meshes.remove(mesh)
    for mat in list(bpy.data.materials):
        if mat.users == 0:
            bpy.data.materials.remove(mat)
    for curve in list(bpy.data.curves):
        if curve.users == 0:
            bpy.data.curves.remove(curve)
    for cam in list(bpy.data.cameras):
        if cam.users == 0:
            bpy.data.cameras.remove(cam)


def make_material(name, hex_str, emission=False):
    lin = hex_to_linear(hex_str)
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = None
    for node in mat.node_tree.nodes:
        if node.type == "BSDF_PRINCIPLED":
            bsdf = node
    bsdf.inputs["Base Color"].default_value = (lin[0], lin[1], lin[2], 1.0)
    bsdf.inputs["Roughness"].default_value = 0.85
    bsdf.inputs["Specular IOR Level"].default_value = 0.1
    bsdf.inputs["Metallic"].default_value = 0.0
    if emission:
        bsdf.inputs["Emission Color"].default_value = (lin[0], lin[1], lin[2], 1.0)
        bsdf.inputs["Emission Strength"].default_value = 1.0
    mat.diffuse_color = (lin[0], lin[1], lin[2], 1.0)
    return mat


def shade_flat(obj):
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    bpy.ops.object.shade_flat()
    obj.select_set(False)
    for poly in obj.data.polygons:
        poly.use_smooth = False


def basis_for_axis(axis):
    if abs(axis.z) > 0.999:
        return Vector((1.0, 0.0, 0.0)), Vector((0.0, 1.0, 0.0))
    e1 = axis.cross(Vector((0.0, 0.0, 1.0))).normalized()
    e2 = axis.cross(e1).normalized()
    return e1, e2


def ring_point(centre, e1, e2, rx, ry, sides, idx):
    theta = 2.0 * math.pi * idx / sides
    return centre + e1 * (rx * math.cos(theta)) + e2 * (ry * math.sin(theta))


def build_loft(name, start, axis, rings, sides, material):
    """Tapered 6/8-sided loft built with bmesh: first ring face, then
    bmesh.ops.extrude_face_region per segment, rescaling the new ring
    verts to (dist, rx, ry, offset). Caps both ends, normals outward."""
    axis = axis.normalized()
    e1, e2 = basis_for_axis(axis)
    bm = bmesh.new()

    def centre_of(ring):
        return start + axis * ring[0] + ring[3]

    first = rings[0]
    verts = [
        bm.verts.new(ring_point(centre_of(first), e1, e2, first[1], first[2], sides, i))
        for i in range(sides)
    ]
    cur_face = bm.faces.new(verts)
    prev_verts = verts
    extruded_faces = []
    for ring in rings[1:]:
        result = bmesh.ops.extrude_face_region(bm, geom=[cur_face])
        new_verts = []
        new_face = None
        for g in result["geom"]:
            if isinstance(g, bmesh.types.BMVert):
                new_verts.append(g)
            elif isinstance(g, bmesh.types.BMFace):
                new_face = g
        # Extruded verts sit exactly on their source verts; match by position.
        ordered = []
        for old_v in prev_verts:
            for nv in new_verts:
                if nv.co == old_v.co:
                    ordered.append(nv)
                    break
        for i, nv in enumerate(ordered):
            nv.co = ring_point(centre_of(ring), e1, e2, ring[1], ring[2], sides, i)
        extruded_faces.append(new_face)
        cur_face = new_face
        prev_verts = ordered
    # extrude_face_region leaves every source ring face in place; delete
    # the intermediate ring faces so only the bottom and top caps remain.
    for f in extruded_faces[:-1]:
        if f.is_valid:
            bm.faces.remove(f)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    if material is not None:
        mesh.materials.append(material)
    shade_flat(obj)
    return obj


def add_thumb_to_hand(hand_obj, start, axis, sign):
    """One thumb wedge: a triangular prism on the inner side of the hand,
    merged into the same mesh (so the Hand stays a single object)."""
    axis = axis.normalized()
    e1, e2 = basis_for_axis(axis)
    bm = bmesh.new()
    bm.from_mesh(hand_obj.data)
    inward = Vector((-sign, 0.0, 0.0))  # toward the body centre
    c0 = start + axis * 0.04
    tri0 = [
        c0 + e2 * 0.015,
        c0 + inward * 0.045 + e2 * 0.020,
        c0 + inward * 0.020 + e1 * 0.028,
    ]
    tri1 = [p + axis * 0.06 for p in tri0]
    v0 = [bm.verts.new(p) for p in tri0]
    v1 = [bm.verts.new(p) for p in tri1]
    bm.faces.new([v0[0], v0[1], v0[2]])
    bm.faces.new([v1[2], v1[1], v1[0]])
    for a, b in ((0, 1), (1, 2), (2, 0)):
        bm.faces.new([v0[a], v0[b], v1[b], v1[a]])
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(hand_obj.data)
    bm.free()
    shade_flat(hand_obj)


# ---------------------------------------------------------------- build
def build_character(m_skin, m_body, m_feet):
    # --- Head: 8-sided loft, narrower chin ring set forward (-Y) --------
    chin_z = H - HEAD_H
    build_loft(
        "Head",
        Vector((0.0, 0.0, chin_z)),
        Vector((0.0, 0.0, 1.0)),
        [
            (0.0, 0.078, 0.100, Vector((0.0, -0.030, 0.0))),
            (0.09, 0.101, 0.112, Vector((0.0, 0.0, 0.0))),
            (0.18, 0.102, 0.114, Vector((0.0, 0.0, 0.0))),
            (HEAD_H, 0.088, 0.100, Vector((0.0, -0.005, 0.0))),
        ],
        8,
        m_skin,
    )
    # --- Neck: visible between the torso top (1.46) and the chin (1.526) --
    build_loft(
        "Neck",
        Vector((0.0, 0.0, 1.42)),
        Vector((0.0, 0.0, 1.0)),
        [
            (0.0, 0.056, 0.052, Vector((0.0, 0.0, 0.0))),
            (0.06, 0.058, 0.054, Vector((0.0, 0.0, 0.0))),
            (0.12, 0.052, 0.048, Vector((0.0, 0.0, 0.0))),
        ],
        6,
        m_skin,
    )
    # --- Torso: hips -> waist -> chest -> shoulders ----------------------
    # Top (shoulder) ring is the widest, wider than the hips: a trapezoid.
    # Bottom at Z=1.00 so the thigh tops (Z=1.04) sit inside the torso.
    build_loft(
        "Torso",
        Vector((0.0, 0.0, 1.00)),
        Vector((0.0, 0.0, 1.0)),
        [
            (0.0, 0.205, 0.125, Vector((0.0, 0.0, 0.0))),
            (0.16, 0.175, 0.110, Vector((0.0, 0.0, 0.0))),
            (0.32, 0.215, 0.130, Vector((0.0, 0.0, 0.0))),
            (0.46, 0.225, 0.120, Vector((0.0, 0.0, 0.0))),
        ],
        8,
        m_body,
    )
    # --- Arms: A-pose, 45 deg down from horizontal, slightly forward ----
    for side, sign in (("L", 1.0), ("R", -1.0)):
        shoulder = Vector((sign * 0.25, 0.0, SHOULDER_Z))
        upper_axis = Vector((sign * 0.98, -0.20, -1.0)).normalized()
        elbow = shoulder + upper_axis * 0.32
        build_loft(
            "UpperArm." + side,
            shoulder,
            upper_axis,
            [
                (0.0, 0.095, 0.078, Vector((0.0, 0.0, 0.0))),
                (0.16, 0.070, 0.058, Vector((0.0, 0.0, 0.0))),
                (0.32, 0.060, 0.052, Vector((0.0, 0.0, 0.0))),
            ],
            6,
            m_body,
        )
        fore_axis = Vector((sign * 0.85, -0.18, -1.05)).normalized()
        fore_start = elbow - fore_axis * 0.04  # overlap into elbow
        fore_end = fore_start + fore_axis * 0.34
        build_loft(
            "Forearm." + side,
            fore_start,
            fore_axis,
            [
                (0.0, 0.062, 0.054, Vector((0.0, 0.0, 0.0))),
                (0.17, 0.054, 0.047, Vector((0.0, 0.0, 0.0))),
                (0.34, 0.045, 0.038, Vector((0.0, 0.0, 0.0))),
            ],
            6,
            m_body,
        )
        hand_start = fore_end - fore_axis * 0.04  # overlap into wrist
        hand_obj = build_loft(
            "Hand." + side,
            hand_start,
            fore_axis,
            [
                (0.0, 0.042, 0.031, Vector((0.0, 0.0, 0.0))),
                (0.09, 0.044, 0.033, Vector((0.0, 0.0, 0.0))),
                (0.18, 0.033, 0.024, Vector((0.0, 0.0, 0.0))),
            ],
            6,
            m_skin,
        )
        add_thumb_to_hand(hand_obj, hand_start, fore_axis, sign)
    # --- Legs ------------------------------------------------------------
    for side, sign in (("L", 1.0), ("R", -1.0)):
        x = sign * 0.115
        build_loft(
            "Thigh." + side,
            Vector((x, 0.0, 0.50)),
            Vector((0.0, 0.0, 1.0)),
            [
                (0.0, 0.062, 0.058, Vector((0.0, 0.0, 0.0))),
                (0.18, 0.072, 0.068, Vector((0.0, 0.0, 0.0))),
                (0.36, 0.082, 0.074, Vector((0.0, 0.0, 0.0))),
                (0.54, 0.086, 0.076, Vector((0.0, 0.0, 0.0))),
            ],
            8,
            m_body,
        )
        build_loft(
            "Shin." + side,
            Vector((x, 0.0, 0.05)),
            Vector((0.0, 0.0, 1.0)),
            [
                (0.0, 0.046, 0.042, Vector((0.0, 0.0, 0.0))),
                (0.22, 0.052, 0.048, Vector((0.0, 0.0, 0.0))),
                (0.49, 0.060, 0.055, Vector((0.0, 0.0, 0.0))),
            ],
            6,
            m_body,
        )
        # Foot: horizontal 8-sided loft, heel (+Y, under the shin) to
        # toe (-Y). Length 0.27 m; heel/mid rings sit on Z=0.
        build_loft(
            "Foot." + side,
            Vector((x, 0.04, 0.038)),
            Vector((0.0, -1.0, 0.0)),
            [
                (0.0, 0.048, 0.038, Vector((0.0, 0.0, 0.0))),
                (0.13, 0.052, 0.038, Vector((0.0, 0.0, 0.0))),
                (0.27, 0.042, 0.034, Vector((0.0, 0.0, 0.0))),
            ],
            8,
            m_feet,
        )


def world_bbox(obj):
    corners = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    mins = Vector(
        (
            min(c.x for c in corners),
            min(c.y for c in corners),
            min(c.z for c in corners),
        )
    )
    maxs = Vector(
        (
            max(c.x for c in corners),
            max(c.y for c in corners),
            max(c.z for c in corners),
        )
    )
    return mins, maxs


def tri_count(obj):
    total = 0
    for poly in obj.data.polygons:
        total += len(poly.vertices) - 2
    return total


def print_checks():
    print("=== CHECKS A blockout ===")
    print("OBJECTS:", [o.name for o in bpy.context.scene.objects])
    counts = {}
    total = 0
    for name in BODY_NAMES:
        obj = bpy.data.objects[name]
        counts[name] = tri_count(obj)
        total += counts[name]
        mods = [m.type for m in obj.modifiers]
        print("TRIS", name, counts[name], "MODIFIERS", mods)
    print("TRIS TOTAL", total)
    all_mins = None
    all_maxs = None
    for name in BODY_NAMES:
        mins, maxs = world_bbox(bpy.data.objects[name])
        if all_mins is None:
            all_mins, all_maxs = mins, maxs
        else:
            all_mins = Vector(
                (
                    min(all_mins.x, mins.x),
                    min(all_mins.y, mins.y),
                    min(all_mins.z, mins.z),
                )
            )
            all_maxs = Vector(
                (
                    max(all_maxs.x, maxs.x),
                    max(all_maxs.y, maxs.y),
                    max(all_maxs.z, maxs.z),
                )
            )
    height = all_maxs.z - all_mins.z
    print("MEASURE height", height, "target", H, "ratio", height / H)
    print("MEASURE min_z", all_mins.z, "max_z", all_maxs.z)
    hmins, hmaxs = world_bbox(bpy.data.objects["Head"])
    print(
        "MEASURE head_height",
        hmaxs.z - hmins.z,
        "target",
        HEAD_H,
        "ratio",
        (hmaxs.z - hmins.z) / HEAD_H,
    )

    # Shoulder width at shoulder height: outer X of the top ring only.
    def outer_x(name, want_max):
        obj = bpy.data.objects[name]
        xs = []
        for v in obj.data.vertices:
            w = obj.matrix_world @ v.co
            if w.z >= SHOULDER_Z - 0.03:
                xs.append(w.x)
        return max(xs) if want_max else min(xs)

    width = outer_x("UpperArm.L", True) - outer_x("UpperArm.R", False)
    print(
        "MEASURE shoulder_width_m",
        width,
        "in_head_heights",
        width / HEAD_H,
        "target",
        SHOULDER_TARGET,
    )
    # Neck visibility: torso top vs chin; foot length; hip vs thigh width.
    tmins, tmaxs = world_bbox(bpy.data.objects["Torso"])
    nmins, nmaxs = world_bbox(bpy.data.objects["Neck"])
    print(
        "MEASURE torso_top_z",
        tmaxs.z,
        "torso_bottom_z",
        tmins.z,
        "chin_z",
        hmins.z,
        "neck_z",
        nmins.z,
        nmaxs.z,
        "visible_neck",
        hmins.z - tmaxs.z,
    )
    fmins, fmaxs = world_bbox(bpy.data.objects["Foot.L"])
    print(
        "MEASURE foot_length_m",
        fmaxs.y - fmins.y,
        "heel_y",
        fmaxs.y,
        "toe_y",
        fmins.y,
        "foot_width_m",
        fmaxs.x - fmins.x,
    )
    thmins, thmaxs = world_bbox(bpy.data.objects["Thigh.L"])
    print(
        "MEASURE hip_max_x",
        tmaxs.x,
        "thigh_outer_x",
        thmaxs.x,
        "thigh_top_z",
        thmaxs.z,
    )
    # Joint bbox overlap / touch (AABB, 1 mm tolerance).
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
    for a, b in pairs:
        amin, amax = world_bbox(bpy.data.objects[a])
        bmin, bmax = world_bbox(bpy.data.objects[b])
        overlap = (
            amin.x <= bmax.x + 0.001
            and bmin.x <= amax.x + 0.001
            and amin.y <= bmax.y + 0.001
            and bmin.y <= amax.y + 0.001
            and amin.z <= bmax.z + 0.001
            and bmin.z <= amax.z + 0.001
        )
        print("JOINT", a, b, "OVERLAP", overlap)
    # Facing: toes and chin forward (-Y) of their centres.
    for name in ("Foot.L", "Foot.R"):
        mins, maxs = world_bbox(bpy.data.objects[name])
        print("FACING", name, "toe_y", mins.y, "centre_y", (mins.y + maxs.y) / 2.0)
    chin_ys = []
    for v in bpy.data.objects["Head"].data.vertices:
        w = bpy.data.objects["Head"].matrix_world @ v.co
        if w.z < chin_z_check() + 0.02:
            chin_ys.append(w.y)
    print(
        "FACING Head chin_min_y",
        min(chin_ys),
        "head_centre_y",
        (hmins.y + hmaxs.y) / 2.0,
    )
    # Normals outward: mean dot(poly normal, vertex-centre) should be > 0.
    for name in BODY_NAMES:
        obj = bpy.data.objects[name]
        centre = Vector((0.0, 0.0, 0.0))
        for v in obj.data.vertices:
            centre += obj.matrix_world @ v.co
        centre /= len(obj.data.vertices)
        s = 0.0
        for poly in obj.data.polygons:
            s += poly.normal.dot((obj.matrix_world @ poly.center) - centre)
        print("NORMALS", name, "outward_dot_sum", s)
    # Materials.
    for mat_name in ("M_Skin", "M_Body", "M_Feet", "M_Guide", "M_Wire"):
        mat = bpy.data.materials[mat_name]
        bsdf = None
        for node in mat.node_tree.nodes:
            if node.type == "BSDF_PRINCIPLED":
                bsdf = node
        print(
            "MATERIAL",
            mat_name,
            "roughness",
            bsdf.inputs["Roughness"].default_value,
            "specular_ior",
            bsdf.inputs["Specular IOR Level"].default_value,
            "metallic",
            bsdf.inputs["Metallic"].default_value,
            "base",
            tuple(bsdf.inputs["Base Color"].default_value),
        )
    print("=== END CHECKS ===")
    return total


def chin_z_check():
    return H - HEAD_H


# ---------------------------------------------------------------- rig / views
def build_rig(m_guide, m_wire, total_tris):
    scene = bpy.context.scene
    pivot = bpy.data.objects.new("CamPivot", None)
    scene.collection.objects.link(pivot)
    pivot.location = (0.0, 0.0, 0.0)
    cam_data = bpy.data.cameras.new("CamData")
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = H * 1.15
    cam = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam)
    cam.parent = pivot
    cam.location = (0.0, -8.0, H / 2.0)
    cam.rotation_euler = (math.radians(90.0), 0.0, 0.0)
    scene.camera = cam
    # Head-guide bars: 1.4 x 0.005 x 0.005 at Y=+0.5, Z = k*H/7.
    guides = []
    for k in range(8):
        bpy.ops.mesh.primitive_cube_add(location=(0.0, 0.5, k * HEAD_H))
        g = bpy.context.active_object
        g.name = "Guide." + str(k)
        g.dimensions = (1.4, 0.005, 0.005)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        g.data.materials.append(m_guide)
        g.hide_render = True
        guides.append(g)
    # Wireframe duplicates: Triangulate, then Wireframe (replace original).
    wires = []
    for name in BODY_NAMES:
        src = bpy.data.objects[name]
        dup = src.copy()
        dup.data = src.data.copy()
        scene.collection.objects.link(dup)
        dup.name = name + "_Wire"
        dup.data.materials.clear()
        dup.data.materials.append(m_wire)
        tri = dup.modifiers.new("Triangulate", "TRIANGULATE")
        tri.min_vertices = 3
        wire = dup.modifiers.new("Wireframe", "WIREFRAME")
        wire.use_replace = True
        # Spec thickness 0.003. The dark outline drawn around every
        # *_Wire object by Workbench is turned off for the wire pass
        # only (see render_view), which is what kept the lines faint
        # and broken at smaller thicknesses.
        wire.thickness = 0.003
        wire.offset = 0.0
        wire.use_even_offset = False
        wire.use_relative_offset = False
        dup.hide_render = True
        wires.append(dup)
    # Tri-count text, parented to the camera, top-left of the frame.
    curve = bpy.data.curves.new("TriTextData", "FONT")
    curve.body = str(total_tris) + " tris"
    curve.size = 0.12
    curve.align_x = "LEFT"
    try:
        curve.align_y = "TOP_BASELINE"
    except Exception:
        curve.align_y = "TOP"
    curve.extrude = 0.0
    text_obj = bpy.data.objects.new("TriText", curve)
    scene.collection.objects.link(text_obj)
    curve.materials.append(m_wire)
    text_obj.parent = cam
    text_obj.location = (-0.9, 0.9, -1.0)
    text_obj.hide_render = True
    return pivot, guides, wires, text_obj


def setup_render():
    scene = bpy.context.scene
    try:
        scene.render.engine = "BLENDER_WORKBENCH"
    except Exception as err:
        print("ENGINE SET FAILED", err)
    sh = scene.display.shading
    sh.light = "STUDIO"
    try:
        sh.studio_light = "Studio"
    except Exception:
        pass
    sh.color_type = "MATERIAL"
    sh.show_cavity = False
    sh.show_shadows = False
    sh.show_object_outline = True
    sh.object_outline_color = (0.0, 0.0, 0.0)
    try:
        sh.background_type = "WORLD"
    except Exception:
        pass
    world = scene.world
    if world is None:
        world = bpy.data.worlds.new("World")
        scene.world = world
    world.use_nodes = False
    world.color = (0.5, 0.5, 0.5)
    scene.render.resolution_x = 1024
    scene.render.resolution_y = 1024
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = False
    scene.render.image_settings.file_format = "PNG"
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.length_unit = "METERS"
    scene.unit_settings.scale_length = 1.0


def render_view(
    out_dir, filename, pivot, guides, wires, text_obj, pivot_deg, show_guides, show_wire
):
    pivot.rotation_euler = (0.0, 0.0, math.radians(pivot_deg))
    for g in guides:
        g.hide_render = not show_guides
    for w in wires:
        w.hide_render = not show_wire
    text_obj.hide_render = not show_wire
    sh = bpy.context.scene.display.shading
    # Wire pass only: turn the Workbench object outline off so the
    # wireframe tubes render as light yellow lines, not dark dots.
    # Restored immediately afterwards.
    outline_was = sh.show_object_outline
    if show_wire:
        sh.show_object_outline = False
    try:
        bpy.context.scene.render.filepath = out_dir + filename
        bpy.ops.render.render(write_still=True)
    finally:
        sh.show_object_outline = outline_was
    print("RENDERED", out_dir + filename)


def main():
    clear_scene()
    scene = bpy.context.scene
    m_skin = make_material("M_Skin", "#C9A487")
    m_body = make_material("M_Body", "#5E8079")
    m_feet = make_material("M_Feet", "#6B6B6B")
    m_guide = make_material("M_Guide", "#FF2020", emission=True)
    m_wire = make_material("M_Wire", "#FFD23F", emission=True)
    build_character(m_skin, m_body, m_feet)
    setup_render()
    # Tri total before wire duplicates / text are added.
    total = 0
    for name in BODY_NAMES:
        total += tri_count(bpy.data.objects[name])
    pivot, guides, wires, text_obj = build_rig(m_guide, m_wire, total)
    print_checks()
    views = [
        ("ps2_A_blockout_front.png", 0.0, False, False),
        ("ps2_A_blockout_three_quarter.png", 45.0, False, False),
        ("ps2_A_blockout_side.png", 90.0, False, False),
        ("ps2_A_blockout_back.png", 180.0, False, False),
        ("ps2_A_blockout_proportions.png", 0.0, True, False),
        ("ps2_A_blockout_wire.png", 0.0, False, True),
    ]
    for out_dir in get_out_dirs():
        try:
            for filename, deg, sg, sw in views:
                render_view(
                    out_dir, filename, pivot, guides, wires, text_obj, deg, sg, sw
                )
        except Exception as err:
            print("RENDER DIR FAILED", out_dir, err)
    # Leave the saved file in the clean default state (front view,
    # guides / wire / text hidden) and save the .blend to all folders.
    pivot.rotation_euler = (0.0, 0.0, 0.0)
    for g in guides:
        g.hide_render = True
    for w in wires:
        w.hide_render = True
    text_obj.hide_render = True
    for out_dir in get_out_dirs():
        try:
            bpy.ops.wm.save_as_mainfile(filepath=out_dir + "ps2_A_blockout.blend")
            print("SAVED", out_dir + "ps2_A_blockout.blend")
        except Exception as err:
            print("SAVE FAILED", out_dir, err)


main()
