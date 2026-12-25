# Builds the sniper rifle and knife in Blender and exports them for the game.
#
#   blender -b --python tools/blender/make_weapons.py
#
# Writes:
#   assets/blender/weapons.blend      the models, to open and edit in Blender
#   assets/models/*.glb               what the game loads
#
# If you edit the .blend by hand, export each collection yourself with File > Export > glTF 2.0 (.glb):
# "Selected Objects", "+Y Up", "Apply Modifiers", "Normals", "UVs", "Vertex Colors" (the game uses the
# "Shade" color attribute for lighting). Keep the object/collection names; the game finds files by name.
#
# Look: simple shapes, but smooth. Boxes get rounded edges and cylinders get enough sides to look round;
# smooth shading blends the rounded parts while sharper corners stay crisp.
#
# Measurements are written in the game's first-person coordinates, the same numbers the old drawing code
# used: x right, y up, -z forward (the barrel points down -z). G() turns them into Blender's axes
# (Blender is Z-up), and the glTF exporter turns them back, so the game gets exactly these numbers.

import bpy, bmesh, math, os
from mathutils import Matrix, Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT_MODELS = os.path.join(ROOT, "assets", "models")
OUT_BLEND = os.path.join(ROOT, "assets", "blender")


def G(x, y, z):
    """Game coordinates -> Blender coordinates."""
    return Vector((x, -z, y))


# --- Materials ---
def srgb_to_linear(c):
    c = c / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

MATS = {}
def mat(name, rgb, metal=0.0, rough=0.6):
    if name in MATS:
        return MATS[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (*[srgb_to_linear(v) for v in rgb], 1.0)
    bsdf.inputs["Metallic"].default_value = metal
    bsdf.inputs["Roughness"].default_value = rough
    MATS[name] = m
    return m

# "Paint" parts get the skin texture in the game, so they're white here (the skin decides the colour).
PAINT = lambda: mat("Paint", (235, 235, 235))
DARK = lambda: mat("Dark", (24, 25, 28), 0.6, 0.5)
METAL = lambda: mat("Metal", (46, 48, 53), 0.8, 0.4)
SILVER = lambda: mat("Silver", (172, 178, 186), 1.0, 0.3)
RUBBER = lambda: mat("Rubber", (30, 30, 33), 0.0, 0.9)
LENS = lambda: mat("Lens", (20, 28, 48), 0.0, 0.1)
GLINT = lambda: mat("Glint", (150, 170, 210), 0.0, 0.1)
TUBE = lambda: mat("ScopeTube", (235, 235, 235), 0.5, 0.5)  # tinted by the skin in the game
STEEL = lambda: mat("Steel", (214, 218, 226), 1.0, 0.25)
CORD_A = lambda: mat("CordOrange", (204, 120, 52), 0.0, 0.9)
CORD_B = lambda: mat("CordDark", (40, 40, 44), 0.0, 0.9)
GUARD = lambda: mat("Guard", (64, 66, 72), 0.9, 0.4)
GRIP = lambda: mat("Grip", (58, 60, 66), 0.0, 0.8)  # knife handle: dark, but light enough to show its shape


# --- Building blocks (bmesh) ---
def new_object(name, bm, material, collection, bevel=0.0, segments=3):
    if bevel > 0:
        round_edges(bm, bevel, segments)
    # Corners sharper than 40 degrees stay crisp: split the mesh there so smooth shading can't blend
    # across them. (Blender's "auto smooth" does the same, but saving a file with it crashes 4.0 here.)
    hard = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(40)]
    if hard:
        bmesh.ops.split_edges(bm, edges=hard)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    collection.objects.link(ob)
    me.materials.append(material)
    for p in me.polygons:
        p.use_smooth = True
    return ob


def round_edges(bm, width, segments=3):
    """Rounds the hard edges (sharper than 40 degrees) of a mesh with a bevel. Done on the mesh data
    directly: applying Bevel modifiers from a script crashes Blender 4.0 now and then."""
    edges = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(40)]
    if edges:
        bmesh.ops.bevel(bm, geom=edges, offset=width, offset_type="OFFSET", segments=segments,
                        profile=0.5, affect="EDGES", clamp_overlap=True)


def box(name, coll, c, size, material, bevel=None, taper=None):
    """A box at game position c with game size (w, h, l). taper=(sx, sy) shrinks the front (-z) end.
    bevel is how much the edges are rounded; by default a fifth of the smallest side."""
    bm = bmesh.new()
    w, h, l = size
    verts = []
    for zz in (-1, 1):
        for yy in (-1, 1):
            for xx in (-1, 1):
                sx, sy = (taper if (taper and zz < 0) else (1, 1))
                verts.append(bm.verts.new(G(c[0] + xx * w / 2 * sx, c[1] + yy * h / 2 * sy, c[2] + zz * l / 2)))
    idx = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    for f in idx:
        bm.faces.new([verts[i] for i in f])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if bevel is None:
        bevel = min(0.012, min(size) * 0.2)
    return new_object(name, bm, material, coll, bevel)


def tube(name, coll, x, y, z0, z1, r0, r1, material, segs=32, caps=True, rot=0.0, bevel=None):
    """A cylinder/cone along the game z axis, from z0 (radius r0) to z1 (radius r1)."""
    bm = bmesh.new()
    rings = []
    for z, r in ((z0, r0), (z1, r1)):
        ring = []
        for i in range(segs):
            a = rot + 2 * math.pi * i / segs
            ring.append(bm.verts.new(G(x + math.cos(a) * r, y + math.sin(a) * r, z)))
        rings.append(ring)
    for i in range(segs):
        j = (i + 1) % segs
        bm.faces.new([rings[0][i], rings[0][j], rings[1][j], rings[1][i]])
    if caps:
        bm.faces.new(rings[0])
        bm.faces.new(list(reversed(rings[1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if bevel is None:  # soften the rims, but never more than the part is long
        bevel = min(0.004, abs(z1 - z0) * 0.3, min(r0, r1) * 0.3)
    return new_object(name, bm, material, coll, bevel if caps else 0)


def side_tube(name, coll, c, axis, length, r, material, segs=28):
    """A short cylinder at game position c along a game axis ('x' or 'y'): scope turrets, knob."""
    bm = bmesh.new()
    rings = []
    for t in (0, length):
        ring = []
        for i in range(segs):
            a = 2 * math.pi * i / segs
            if axis == "x":
                p = (c[0] + t, c[1] + math.cos(a) * r, c[2] + math.sin(a) * r)
            else:
                p = (c[0] + math.cos(a) * r, c[1] + t, c[2] + math.sin(a) * r)
            ring.append(bm.verts.new(G(*p)))
        rings.append(ring)
    for i in range(segs):
        j = (i + 1) % segs
        bm.faces.new([rings[0][i], rings[0][j], rings[1][j], rings[1][i]])
    bm.faces.new(rings[0])
    bm.faces.new(list(reversed(rings[1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return new_object(name, bm, material, coll, min(0.004, length * 0.3, r * 0.3))


def profile(name, coll, pts_yz, thickness, material, edge_thin=1.0, bevel=0.0):
    """A flat shape in the game's y/z plane, given as (y, z) points, made thickness wide along x.
    edge_thin < 1 makes the bottom (lowest y) thinner, like a ground blade edge."""
    bm = bmesh.new()
    ymin = min(p[0] for p in pts_yz)
    ymax = max(p[0] for p in pts_yz)
    sides = []
    for sx in (-1, 1):
        ring = []
        for (y, z) in pts_yz:
            k = 1.0 - (1.0 - edge_thin) * (1.0 - (y - ymin) / max(ymax - ymin, 1e-6))
            ring.append(bm.verts.new(G(sx * thickness / 2 * k, y, z)))
        sides.append(ring)
    n = len(pts_yz)
    bm.faces.new(sides[0])
    bm.faces.new(list(reversed(sides[1])))
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new([sides[0][i], sides[1][i], sides[1][j], sides[0][j]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return new_object(name, bm, material, coll, bevel)


def sphere(name, coll, c, r, material):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=24, v_segments=14, radius=r)
    bmesh.ops.translate(bm, verts=bm.verts, vec=G(*c))
    return new_object(name, bm, material, coll)


def lathe(name, coll, x, y, prof, material, segs=36, bevel=0.0):
    """A round part along the game z axis, made by spinning a side profile: prof is a list of (z, radius)
    from one end to the other. A radius of 0 closes that end in a point; otherwise the ends are capped flat."""
    bm = bmesh.new()
    rings = []
    for z, r in prof:
        if r <= 1e-6:
            rings.append([bm.verts.new(G(x, y, z))])
        else:
            rings.append([bm.verts.new(G(x + math.cos(2 * math.pi * i / segs) * r,
                                         y + math.sin(2 * math.pi * i / segs) * r, z)) for i in range(segs)])
    for a, b in zip(rings, rings[1:]):
        if len(a) == 1 and len(b) == 1:
            continue
        if len(a) == 1 or len(b) == 1:
            pole, ring = (a[0], b) if len(a) == 1 else (b[0], a)
            for i in range(segs):
                bm.faces.new([pole, ring[i], ring[(i + 1) % segs]])
        else:
            for i in range(segs):
                j = (i + 1) % segs
                bm.faces.new([a[i], a[j], b[j], b[i]])
    if len(rings[0]) > 1:
        bm.faces.new(rings[0])
    if len(rings[-1]) > 1:
        bm.faces.new(list(reversed(rings[-1])))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return new_object(name, bm, material, coll, bevel)


def bezier_spline(cu, pts, cyclic):
    """Adds a Bezier spline: each point is (a, b, kind); kind "S" makes a smooth curve through the point,
    "C" a corner."""
    sp = cu.splines.new("BEZIER")
    sp.bezier_points.add(len(pts) - 1)
    sp.use_cyclic_u = cyclic
    for bp, (a, b, kind) in zip(sp.bezier_points, pts):
        bp.co = (a, b, 0.0)
        t = "AUTO" if kind == "S" else "VECTOR"
        bp.handle_left_type = t
        bp.handle_right_type = t
    return sp


def smooth_line(pts, steps=8):
    """Points along a smooth curve through pts ((a, b) pairs), all as corners. Two parts that share an outline
    (the blade and its edge) both use this, so their outlines match exactly and neither covers the other."""
    out = []
    ext = [pts[0]] + list(pts) + [pts[-1]]
    for i in range(1, len(ext) - 2):
        p0, p1, p2, p3 = ext[i - 1], ext[i], ext[i + 1], ext[i + 2]
        for k in range(steps):
            t = k / steps
            out.append(tuple(0.5 * (2 * p1[j] + (-p0[j] + p2[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t * t
                                    + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t * t * t) for j in range(2)) + ("C",))
    out.append((pts[-1][0], pts[-1][1], "C"))
    return out


def curve_to_bmesh(ob):
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    cu = ob.data
    bpy.data.objects.remove(ob)
    bpy.data.curves.remove(cu)
    return me


def shape(name, coll, outline, material, thickness, bevel, holes=(), x=0.0):
    """A smooth flat-sided part, like the stock or the knife blade: an outline drawn from the side (points are
    (game z, game y, kind), see bezier_spline), filled in, given thickness along game x and rounded edges.
    holes are outlines cut out of it (the stock's thumbhole)."""
    cu = bpy.data.curves.new(name + "Curve", "CURVE")
    cu.dimensions = "2D"
    cu.fill_mode = "BOTH"
    cu.resolution_u = 10
    cu.extrude = max(thickness / 2 - bevel, 0.0002)
    cu.bevel_depth = bevel
    cu.bevel_resolution = 3
    cu.offset = -bevel  # the rounding grows outward from the outline; pull it back so the outline is the real edge
    for loop in (outline, *holes):
        bezier_spline(cu, loop, True)
    ob = bpy.data.objects.new(name + "Tmp", cu)
    coll.objects.link(ob)
    me = curve_to_bmesh(ob)
    # curve space (a = game z, b = game y, c = thickness) -> Blender (x = -c + x, y = -z, z = y)
    me.transform(Matrix(((0, 0, -1, x), (-1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1))))
    bm = bmesh.new()
    bm.from_mesh(me)
    bpy.data.meshes.remove(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    return new_object(name, bm, material, coll)


def wire(name, coll, pts, radius, material):
    """A round bar bent along a smooth path of game points (x, y, z): the trigger guard."""
    cu = bpy.data.curves.new(name + "Curve", "CURVE")
    cu.dimensions = "3D"
    cu.resolution_u = 12
    cu.bevel_depth = radius
    cu.bevel_resolution = 4
    cu.use_fill_caps = True
    sp = cu.splines.new("BEZIER")
    sp.bezier_points.add(len(pts) - 1)
    for bp, p in zip(sp.bezier_points, pts):
        bp.co = G(*p)
        bp.handle_left_type = bp.handle_right_type = "AUTO"
    ob = bpy.data.objects.new(name + "Tmp", cu)
    coll.objects.link(ob)
    me = curve_to_bmesh(ob)
    bm = bmesh.new()
    bm.from_mesh(me)
    bpy.data.meshes.remove(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    return new_object(name, bm, material, coll)



# --- Shading and UVs, done after modifiers are applied ---
def apply_modifiers(ob):
    bpy.context.view_layer.objects.active = ob
    for m in list(ob.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)


def bake_shade(ob):
    """Stores the same light the old drawing code used (top brightest, bottom darkest) in a "Shade"
    colour attribute, so the models look right with the game's simple unlit drawing. It follows the
    smoothed normals, so rounded edges and cylinders get a soft gradient instead of bands."""
    me = ob.data
    if "Shade" in me.color_attributes:
        me.color_attributes.remove(me.color_attributes["Shade"])
    attr = me.color_attributes.new("Shade", "FLOAT_COLOR", "CORNER")
    # Hard corners are split apart (see new_object), so plain vertex normals already give the
    # smooth-where-rounded, crisp-where-sharp result.
    for loop in me.loops:
        n = me.vertices[loop.vertex_index].normal  # Blender axes: x, y = -game z, z = game y
        gx, gy, gz = n.x, n.z, -n.y
        s = (gx * gx * (0.93 if gx > 0 else 0.80) +
             gy * gy * (1.00 if gy > 0 else 0.60) +
             gz * gz * (0.86 if gz > 0 else 0.74))
        attr.data[loop.index].color = (s, s, s, 1.0)
    me.color_attributes.active_color = attr


def paint_uvs(ob, u_of, v_of):
    """UVs for painted parts: u along the weapon, v from its top (0) to its bottom (1). Stored as 1 - v
    because Blender's v points up: that way the top of a skin image (tools/blender/make_skins.py) lands
    on the top of the weapon."""
    me = ob.data
    uv = me.uv_layers.new(name="UVMap") if not me.uv_layers else me.uv_layers[0]
    for poly in me.polygons:
        for li in poly.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            gx, gy, gz = co.x, co.z, -co.y
            uv.data[li].uv = (u_of(gx, gy, gz), 1.0 - v_of(gx, gy, gz))


def finish(coll, paint=None):
    for ob in coll.objects:
        apply_modifiers(ob)
        bake_shade(ob)
        if paint and ob.data.materials[0].name in ("Paint",):
            paint_uvs(ob, *paint)


def clamp01(v):
    return max(0.0, min(1.0, v))


# --- Scene ---
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
COLLS = {}
def collection(name):
    c = bpy.data.collections.new(name)
    scene.collection.children.link(c)
    COLLS[name] = c
    return c


# ===================== Sniper rifle =====================
# A bolt-action rifle with a one-piece thumbhole stock, a round receiver, a long thin barrel with a muzzle
# brake and a big scope. The stock is the painted part (it shows the skin). The game relies on a few
# positions: right hand on the grip (z = -0.5), left hand under the forend (z = -1.02), the bolt handle at
# (0.05, 0.025, -0.78), the magazine at (0, -0.085, -0.86), the scope along y = 0.1, the muzzle at z = -1.74.

# u runs from the front of the forend (0) to the butt (1); v from the top of the stock (0) to the bottom.
# The skins in tools/blender/make_skins.py are painted onto this same layout.
rifle_u = lambda x, y, z: clamp01((z + 1.13) / 0.86)
rifle_v = lambda x, y, z: clamp01((0.065 - y) / 0.26)

S, C = "S", "C"
stock_outline = [
    (-0.272, 0.05, C),    # top of the butt
    (-0.33, 0.064, S),    # cheek rest
    (-0.40, 0.058, S),
    (-0.45, 0.028, S),
    (-0.475, -0.012, C),  # meets the back of the receiver
    (-0.775, -0.012, S),  # flat saddle the receiver sits in
    (-0.86, -0.014, S),   # forend top, just under the barrel (it floats over the forend)
    (-1.09, -0.014, C),
    (-1.135, -0.042, S),  # rounded nose
    (-1.10, -0.076, C),
    (-0.80, -0.078, C),   # forend bottom (the magazine sticks out below here)
    (-0.66, -0.072, C),
    (-0.595, -0.078, S),  # down into the pistol grip, which rakes back toward the butt
    (-0.562, -0.095, S),
    (-0.535, -0.16, S),
    (-0.512, -0.193, C),  # bottom of the grip
    (-0.465, -0.19, C),
    (-0.455, -0.16, S),
    (-0.447, -0.11, S),   # back of the grip, into the lower stock
    (-0.40, -0.112, S),
    (-0.33, -0.13, S),
    (-0.272, -0.142, C),  # bottom of the butt
]
thumbhole = [
    (-0.457, -0.022, S), (-0.432, 0.010, S), (-0.392, 0.013, S), (-0.372, -0.022, S),
    (-0.386, -0.066, S), (-0.420, -0.078, S), (-0.450, -0.058, S),
]

body = collection("sniper_body")
shape("Stock", body, stock_outline, PAINT(), 0.052, 0.016, holes=[thumbhole])

frame = collection("sniper_frame")
# The pad sits behind the butt (the butt end is z = -0.272, the gun runs toward -z), starting 2 mm inside
# the stock and a hair slimmer than it, so the joint is a clean seam.
shape("ButtPad", frame, [(-0.274, 0.047, C), (-0.258, 0.047, S), (-0.258, -0.139, S), (-0.274, -0.139, C)],
      RUBBER(), 0.048, 0.014)
lathe("Receiver", frame, 0, 0.016, [(-0.468, 0.0), (-0.470, 0.016), (-0.476, 0.026), (-0.486, 0.030),
                                    (-0.80, 0.030), (-0.81, 0.026), (-0.814, 0.0)], METAL())
# The barrel runs straight out of the middle of the receiver (same axis, y = 0.016).
BY = 0.016
lathe("BarrelNut", frame, 0, BY, [(-0.802, 0.0), (-0.802, 0.0315), (-0.838, 0.0315), (-0.844, 0.027),
                                  (-0.844, 0.0)], METAL())   # collar where the barrel screws into the receiver
lathe("Barrel", frame, 0, BY, [(-0.83, 0.0), (-0.83, 0.021), (-0.92, 0.021),   # heavy chamber section
                               (-0.965, 0.0175), (-1.30, 0.016), (-1.60, 0.0145), (-1.60, 0.0)], DARK())
lathe("BarrelBand", frame, 0, BY, [(-1.084, 0.0), (-1.084, 0.0185), (-1.076, 0.0185), (-1.076, 0.0)], METAL())
# Muzzle brake, with a crowned end and the bore going into it.
lathe("Brake", frame, 0, BY, [(-1.594, 0.0), (-1.594, 0.016), (-1.60, 0.0215), (-1.69, 0.0215), (-1.698, 0.019),
                              (-1.698, 0.012), (-1.694, 0.0085), (-1.694, 0.0055), (-1.675, 0.0055), (-1.675, 0.0)],
      DARK())
for k, zz in enumerate((-1.62, -1.645, -1.67)):  # raised bands on the brake
    lathe(f"BrakeBand{k}", frame, 0, BY, [(zz - 0.003, 0.0), (zz - 0.003, 0.0235), (zz + 0.003, 0.0235),
                                          (zz + 0.003, 0.0)], METAL())
wire("TriggerGuard", frame, [(0, -0.058, -0.65), (0, -0.098, -0.635), (0, -0.112, -0.598), (0, -0.104, -0.562),
                             (0, -0.088, -0.552)], 0.006, DARK())
shape("Trigger", frame, [(-0.588, -0.055, C), (-0.582, -0.072, S), (-0.590, -0.092, S), (-0.596, -0.090, S),
                         (-0.592, -0.072, S), (-0.596, -0.055, C)], SILVER(), 0.007, 0.002)
box("Rail", frame, (0, 0.05, -0.86), (0.028, 0.012, 0.3), DARK(), bevel=0.003)  # sits on the receiver
for k, zz in enumerate((-0.95, -0.76)):  # scope mounts (rail to ring) and rings
    box(f"Mount{k}", frame, (0, 0.0625, zz), (0.024, 0.018, 0.024), DARK(), bevel=0.005)
    lathe(f"Ring{k}", frame, 0, 0.1, [(zz - 0.013, 0.0), (zz - 0.013, 0.033), (zz - 0.009, 0.037),
                                     (zz + 0.009, 0.037), (zz + 0.013, 0.033), (zz + 0.013, 0.0)], DARK())
# Lenses sit a little inside the ends of the scope (the scope body is closed further in), never on its surface.
lathe("ObjectiveLens", frame, 0, 0.1, [(-1.181, 0.0), (-1.181, 0.0465), (-1.185, 0.0465), (-1.185, 0.0)], LENS())
lathe("EyeLens", frame, 0, 0.1, [(-0.600, 0.0), (-0.600, 0.0362), (-0.603, 0.0362), (-0.603, 0.0)], LENS())
lathe("LensGlint", frame, -0.013, 0.113, [(-0.5985, 0.0), (-0.5985, 0.0045), (-0.599, 0.0045), (-0.599, 0.0)],
      GLINT(), segs=16)
side_tube("TurretTop", frame, (0, 0.128, -0.87), "y", 0.026, 0.017, DARK())
side_tube("TurretTopCap", frame, (0, 0.142, -0.87), "y", 0.006, 0.019, SILVER())
side_tube("TurretSide", frame, (0.028, 0.1, -0.87), "x", 0.026, 0.017, DARK())
side_tube("TurretSideCap", frame, (0.042, 0.1, -0.87), "x", 0.006, 0.019, SILVER())

scope = collection("sniper_scope")  # tinted in the game (dark by default)
lathe("ScopeBody", scope, 0, 0.1, [
    (-0.607, 0.036), (-0.596, 0.040), (-0.596, 0.043), (-0.602, 0.047), (-0.64, 0.048),  # eyepiece (open lip)
    (-0.655, 0.044), (-0.685, 0.034), (-0.705, 0.031), (-1.02, 0.031),                   # tube
    (-1.045, 0.034), (-1.11, 0.054), (-1.18, 0.057), (-1.192, 0.055), (-1.192, 0.051),  # objective bell
    (-1.178, 0.048),                                                                     # lip around the lens
], TUBE(), segs=40)
lathe("PowerRing", scope, 0, 0.1, [(-0.70, 0.0), (-0.70, 0.033), (-0.703, 0.035), (-0.727, 0.035),
                                   (-0.73, 0.033), (-0.73, 0.0)], TUBE(), segs=40)

bolt = collection("sniper_bolt")  # the handle that moves when you work the bolt; centred where the game moves it
side_tube("BoltArm", bolt, (-0.04, 0, 0), "x", 0.072, 0.0065, METAL())  # runs from inside the receiver into the knob
sphere("BoltKnob", bolt, (0.04, 0, 0), 0.016, DARK())

mag = collection("sniper_mag")  # drops out during a reload; centred on the game's magazine position
box("Mag", mag, (0, 0, 0), (0.042, 0.1, 0.08), PAINT(), bevel=0.01)  # slimmer than the stock, so it slides in cleanly
box("MagBase", mag, (0, -0.052, 0), (0.048, 0.014, 0.088), DARK(), bevel=0.006)

finish(body, (rifle_u, rifle_v))
finish(frame)
finish(scope)
finish(bolt)
finish(mag, (lambda x, y, z: clamp01(0.5 + z * 2), lambda x, y, z: clamp01(0.2 - y * 2)))

# ===================== Knife =====================
# A bayonet-style knife: clip-point blade with a saw-back spine along -z, a straight crossguard, and a
# rounded rubber handle with finger grooves. The blade is the painted part. Blade edge down, spine up.
# u runs from the guard (0) to the tip (1).
# The line where the blade meets its steel edge, from the guard end to the tip; both parts use it exactly.
grind = smooth_line([(-0.106, -0.0165), (-0.20, -0.018), (-0.29, -0.0155), (-0.336, -0.006), (-0.366, 0.003)])
blade = [(-0.08, 0.021, C)]
for k in range(10):  # saw teeth along the spine
    zz = -0.112 - k * 0.0105
    blade += [(zz, 0.021, C), (zz - 0.006, 0.0275, C)]
blade += [
    (-0.222, 0.021, C),
    (-0.255, 0.021, C),   # start of the clip
    (-0.29, 0.016, S),
    (-0.33, 0.009, S),
] + list(reversed(grind)) + [  # tip, then back along the grind line
    (-0.08, -0.0165, C),  # into the guard
]
knife_blade = collection("knife_blade")
shape("Blade", knife_blade, blade, PAINT(), 0.0075, 0.0028)

knife_parts = collection("knife_parts")
edge = grind + [(-0.338, -0.011, S), (-0.29, -0.021, S), (-0.20, -0.0235, S), (-0.106, -0.022, C)]
shape("Edge", knife_parts, edge, STEEL(), 0.0075, 0.0012)
box("Crossguard", knife_parts, (0, 0.0, -0.08), (0.02, 0.105, 0.011), GUARD(), bevel=0.0045)
handle = [(-0.075, 0.019, C), (-0.02, 0.0215, S), (0.04, 0.0205, S), (0.08, 0.0185, S), (0.1, 0.017, C),
          (0.1, -0.017, C), (0.08, -0.0195, S),  # the end is buried in the pommel (0.064, -0.0215, S), (0.047, -0.0165, S), (0.03, -0.0225, S), (0.013, -0.0175, S),
          (-0.004, -0.0235, S), (-0.022, -0.0185, S), (-0.045, -0.022, S), (-0.075, -0.019, C)]
shape("Handle", knife_parts, handle, GRIP(), 0.03, 0.012)
lathe("Pommel", knife_parts, 0, 0, [(0.085, 0.0), (0.085, 0.021), (0.092, 0.023), (0.11, 0.022),
                                     (0.118, 0.016), (0.121, 0.0)], GUARD(), segs=32)
box("Ferrule", knife_parts, (0, 0, -0.0715), (0.032, 0.043, 0.008), GUARD(), bevel=0.003)

# u from the guard (0) to the tip (1), v from the spine (0) to the edge (1): the skin fills the whole texture.
finish(knife_blade, (lambda x, y, z: clamp01((-0.08 - z) / 0.286), lambda x, y, z: clamp01((0.03 - y) / 0.06)))
finish(knife_parts)

# --- Save and export ---
os.makedirs(OUT_MODELS, exist_ok=True)
os.makedirs(OUT_BLEND, exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT_BLEND, "weapons.blend"))

for name, coll in COLLS.items():
    bpy.ops.object.select_all(action="DESELECT")
    for ob in coll.objects:
        ob.select_set(True)
    bpy.ops.export_scene.gltf(
        filepath=os.path.join(OUT_MODELS, name + ".glb"),
        export_format="GLB",
        use_selection=True,
        export_yup=True,
        export_apply=True,
        export_normals=True,
        export_texcoords=True,
        export_colors=True,
        export_materials="EXPORT",
    )
    print("exported", name)
