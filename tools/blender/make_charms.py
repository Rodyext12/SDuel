# Builds the weapon charms in Blender and exports them for the game.
#
#   blender -b --python tools/blender/make_charms.py
#
# Writes:
#   assets/blender/charms.blend       every charm, one collection each, to open and edit in Blender
#   assets/charms/<file>.glb          what the game loads (the names match CHARMS in src/skins/Skins.hpp)
#
# A charm hangs from the rifle on a short chain. Each one is built around the point it hangs from: the top of
# its little ring is at the origin and the charm hangs down (-y). Sizes are real: a few centimetres.
#
# Like the weapons, parts get flat material colours plus a "Shade" colour attribute for lighting. Parts that
# glow store alpha 0.5 in "Shade": the game draws those at full brightness with a slow pulse.
#
# Coordinates are the game's: x right, y up, z toward the viewer. G() turns them into Blender's (Z-up).

import bpy, bmesh, math, os
from mathutils import Matrix, Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = os.path.join(ROOT, "assets", "charms")
OUT_BLEND = os.path.join(ROOT, "assets", "blender")


def G(x, y, z):
    return Vector((x, -z, y))


def srgb_to_linear(c):
    c = c / 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


MATS = {}
GLOW = set()   # materials that glow in the game


def mat(name, rgb, metal=0.0, rough=0.5, glow=False):
    if name in MATS:
        return MATS[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes["Principled BSDF"]
    lin = (*[srgb_to_linear(v) for v in rgb], 1.0)
    bsdf.inputs["Base Color"].default_value = lin
    bsdf.inputs["Metallic"].default_value = metal
    bsdf.inputs["Roughness"].default_value = rough
    if glow:   # also glows when rendered in Blender
        bsdf.inputs["Emission Color"].default_value = lin
        bsdf.inputs["Emission Strength"].default_value = 1.5
        GLOW.add(name)
    m.use_fake_user = True
    MATS[name] = m
    return m


SILVER = lambda: mat("Silver", (190, 196, 204), 1.0, 0.3)
STEEL_DARK = lambda: mat("SteelDark", (96, 100, 108), 0.9, 0.4)
GOLD = lambda: mat("Gold", (236, 186, 60), 1.0, 0.25)
BRASS = lambda: mat("Brass", (214, 168, 76), 1.0, 0.3)
COPPER = lambda: mat("Copper", (200, 110, 64), 1.0, 0.3)
IVORY = lambda: mat("Ivory", (236, 230, 214), 0.0, 0.5)
INK = lambda: mat("Ink", (24, 24, 28), 0.0, 0.6)


# --- Building blocks ---
def new_object(name, bm, material, coll, bevel=0.0, segments=3, smooth=True):
    if bevel > 0:
        edges = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(40)]
        if edges:
            bmesh.ops.bevel(bm, geom=edges, offset=bevel, offset_type="OFFSET", segments=segments, profile=0.5,
                            affect="EDGES", clamp_overlap=True)
    if smooth:   # sharp corners stay crisp: split there so smooth shading doesn't blend across them
        hard = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(40)]
        if hard:
            bmesh.ops.split_edges(bm, edges=hard)
    else:        # faceted (gems): every face flat
        bmesh.ops.split_edges(bm, edges=list(bm.edges))
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    coll.objects.link(ob)
    me.materials.append(material)
    for p in me.polygons:
        p.use_smooth = True
    return ob


def box(name, coll, c, size, material, bevel=None, rot_y=0.0):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=(size[0], size[2], size[1]), verts=bm.verts)
    bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=Matrix.Rotation(rot_y, 3, "Z"))
    bmesh.ops.translate(bm, verts=bm.verts, vec=G(*c))
    if bevel is None:
        bevel = min(size) * 0.2
    return new_object(name, bm, material, coll, bevel)


def ellipsoid(name, coll, c, r, material, segs=(24, 14), smooth=True):
    """A sphere at c with radii r = (rx, ry, rz) (or one number)."""
    rx, ry, rz = (r, r, r) if isinstance(r, (int, float)) else r
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segs[0], v_segments=segs[1], radius=1.0)
    bmesh.ops.scale(bm, vec=(rx, rz, ry), verts=bm.verts)
    bmesh.ops.translate(bm, verts=bm.verts, vec=G(*c))
    return new_object(name, bm, material, coll, smooth=smooth)


def lathe_y(name, coll, x, z, prof, material, segs=32, smooth=True, bevel=0.0, rot=0.0):
    """A round part around a vertical axis at (x, z): prof is a list of (y, radius) from top to bottom; radius 0
    closes that end in a point, otherwise the end is capped flat."""
    bm = bmesh.new()
    rings = []
    for y, r in prof:
        if r <= 1e-7:
            rings.append([bm.verts.new(G(x, y, z))])
        else:
            rings.append([bm.verts.new(G(x + math.cos(rot + 2 * math.pi * i / segs) * r, y,
                                         z + math.sin(rot + 2 * math.pi * i / segs) * r)) for i in range(segs)])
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
    return new_object(name, bm, material, coll, bevel, smooth=smooth)


def torus(name, coll, c, R, r, material, axis="z", spin=0.0, segs=(28, 10)):
    """A ring of radius R and thickness r centred on c. axis is the ring's axis: "z" makes it face the viewer
    (the hanging loop), "y" lies flat. spin turns it around the vertical axis."""
    bm = bmesh.new()
    rings = []
    for i in range(segs[0]):
        a = 2 * math.pi * i / segs[0]
        ring = []
        for j in range(segs[1]):
            b = 2 * math.pi * j / segs[1]
            rr = R + math.cos(b) * r
            if axis == "z":
                p = Vector((math.cos(a) * rr, math.sin(a) * rr, math.sin(b) * r))
            else:
                p = Vector((math.cos(a) * rr, math.sin(b) * r, math.sin(a) * rr))
            p = Matrix.Rotation(spin, 3, "Y") @ p
            ring.append(bm.verts.new(G(c[0] + p.x, c[1] + p.y, c[2] + p.z)))
        rings.append(ring)
    for i in range(segs[0]):
        for j in range(segs[1]):
            a, b = rings[i], rings[(i + 1) % segs[0]]
            bm.faces.new([a[j], b[j], b[(j + 1) % segs[1]], a[(j + 1) % segs[1]]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return new_object(name, bm, material, coll)


def slab(name, coll, outline, thickness, material, bevel, z=0.0, smooth=True):
    """A flat shape facing the viewer: outline is a list of (x, y) points (counter-clockwise), made thickness
    deep along z, with rounded edges."""
    bm = bmesh.new()
    front = [bm.verts.new(G(x, y, z + thickness / 2)) for x, y in outline]
    back = [bm.verts.new(G(x, y, z - thickness / 2)) for x, y in outline]
    bm.faces.new(front)
    bm.faces.new(list(reversed(back)))
    n = len(outline)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new([front[i], back[i], back[j], front[j]])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return new_object(name, bm, material, coll, bevel, smooth=smooth)


def hang_loop(coll, material=None, y=-0.0045):
    """The little ring every charm hangs from; its top is at the origin."""
    torus("Loop", coll, (0, y, 0), 0.0035, 0.0009, material or SILVER(), axis="z", spin=math.pi / 2, segs=(24, 8))


# --- Shading ---
def bake_shade(ob):
    """Light from above (the game's usual look) in a "Shade" colour attribute; alpha 0.5 marks glowing parts."""
    me = ob.data
    attr = me.color_attributes.new("Shade", "FLOAT_COLOR", "CORNER")
    glow = me.materials[0].name in GLOW
    for loop in me.loops:
        n = me.vertices[loop.vertex_index].normal
        gx, gy, gz = n.x, n.z, -n.y
        s = gx * gx * 0.86 + gy * gy * (1.0 if gy > 0 else 0.58) + gz * gz * (0.95 if gz > 0 else 0.72)
        attr.data[loop.index].color = (1.0, 1.0, 1.0, 0.5) if glow else (s, s, s, 1.0)
    me.color_attributes.active_color = attr


# --- The charms ---
def dog_tag(c):
    hang_loop(c)
    pts = []
    w, h, rr = 0.013, 0.021, 0.006   # half width, half height, corner radius
    for cx, cy, a0 in ((w - rr, -h + rr, -90), (w - rr, h - rr, 0), (-w + rr, h - rr, 90), (-w + rr, -h + rr, 180)):
        for k in range(7):
            a = math.radians(a0 + k * 15)
            pts.append((cx + math.cos(a) * rr, cy + math.sin(a) * rr - 0.031))
    slab("Tag", c, pts, 0.0028, SILVER(), 0.0009)
    for k, wid in enumerate((0.016, 0.012, 0.014)):   # stamped lines
        box(f"Stamp{k}", c, (-0.0075 + wid / 2, -0.025 - k * 0.0055, 0.0016), (wid, 0.0016, 0.0008), STEEL_DARK(), 0.0003)
    torus("Rim", c, (0, -0.0135, 0), 0.0021, 0.0007, STEEL_DARK(), axis="z", segs=(18, 6))   # the punched hole's rim


def brass_round(c):
    hang_loop(c)
    lathe_y("Case", c, 0, 0, [(-0.008, 0.0), (-0.008, 0.0058), (-0.0095, 0.0058), (-0.0098, 0.0049), (-0.0108, 0.0052),
                               (-0.038, 0.0054), (-0.0418, 0.0041), (-0.0445, 0.0041), (-0.0445, 0.0)], BRASS())
    lathe_y("Bullet", c, 0, 0, [(-0.0440, 0.0), (-0.0440, 0.0040), (-0.0500, 0.0038), (-0.0545, 0.0027),
                                 (-0.0575, 0.0012), (-0.0585, 0.0)], COPPER())
    lathe_y("Primer", c, 0, 0, [(-0.0077, 0.0), (-0.0077, 0.0021), (-0.0082, 0.0021), (-0.0082, 0.0)], SILVER(), segs=20)


def lucky_die(c):
    hang_loop(c)
    torus("Eye", c, (0, -0.0088, 0), 0.0016, 0.0007, SILVER(), axis="z", spin=math.pi / 2, segs=(16, 6))
    s, cy = 0.017, -0.0105 - 0.0085
    box("Die", c, (0, cy, 0), (s, s, s), IVORY(), bevel=0.0028)
    d, pr = s / 2 + 0.0006, 0.0018   # pips sit just into each face
    def pips(face, spots):
        for (u, v) in spots:
            off = {"z": (u, v, d), "-z": (-u, v, -d), "x": (d, v, -u), "-x": (-d, v, u), "-y": (u, -d, v)}[face]
            ellipsoid("Pip", c, (off[0], cy + off[1], off[2]), (pr, pr, pr), INK(), segs=(12, 8))
    q = 0.0045
    pips("z", [(0, 0)])
    pips("x", [(-q, q), (q, -q)])
    pips("-z", [(-q, q), (0, 0), (q, -q)])
    pips("-x", [(-q, q), (q, q), (-q, -q), (q, -q)])
    pips("-y", [(-q, q), (q, q), (0, 0), (-q, -q), (q, -q)])


def rubber_duck(c):
    hang_loop(c, GOLD())
    yellow = mat("DuckYellow", (255, 214, 40), 0.0, 0.4)
    ellipsoid("Body", c, (0, -0.026, -0.002), (0.0105, 0.0085, 0.013), yellow)
    ellipsoid("Tail", c, (0, -0.022, -0.0135), (0.004, 0.005, 0.004), yellow, segs=(14, 10))
    ellipsoid("Head", c, (0, -0.0145, 0.005), 0.0068, yellow)
    ellipsoid("Beak", c, (0, -0.0158, 0.0118), (0.0042, 0.0016, 0.0035), mat("Beak", (255, 130, 30), 0.0, 0.4), segs=(16, 10))
    for sx in (-1, 1):
        ellipsoid("Eye", c, (sx * 0.0036, -0.0128, 0.0098), 0.0013, INK(), segs=(10, 8))
        ellipsoid("Wing", c, (sx * 0.0095, -0.026, -0.002), (0.002, 0.0045, 0.007), yellow, segs=(14, 10))
    torus("Ring", c, (0, -0.0078, 0.004), 0.0016, 0.0006, GOLD(), axis="z", spin=math.pi / 2, segs=(16, 6))


def mini_grenade(c):
    hang_loop(c)
    olive = mat("Olive", (92, 108, 58), 0.0, 0.65)
    ridge = mat("OliveDark", (62, 74, 40), 0.0, 0.7)
    cy = -0.03
    ellipsoid("Shell", c, (0, cy, 0), (0.0105, 0.0135, 0.0105), olive)
    for k, y in enumerate((-0.0075, -0.0025, 0.0025, 0.0075)):   # the grooves round the shell
        rr = 0.0105 * math.sqrt(max(0.0, 1 - (y / 0.0135) ** 2))
        torus(f"Groove{k}", c, (0, cy + y, 0), rr, 0.0008, ridge, axis="y", segs=(28, 6))
    for k in range(4):
        a = k * math.pi / 4
        torus(f"Rib{k}", c, (0, cy, 0), 0.0122, 0.0007, ridge, axis="z", spin=a, segs=(32, 6))   # vertical grooves
    lathe_y("Fuse", c, 0, 0, [(-0.0080, 0.0), (-0.0080, 0.0030), (-0.0172, 0.0034), (-0.0172, 0.0)], STEEL_DARK(), segs=16)   # up to the ring
    box("Lever", c, (0.0035, -0.022, 0.0), (0.0024, 0.017, 0.0042), SILVER(), 0.0007)
    torus("Pin", c, (-0.0058, -0.0145, 0), 0.0032, 0.0006, SILVER(), axis="z", spin=math.pi / 2, segs=(20, 6))


def bone_skull(c):
    hang_loop(c)
    bone = mat("Bone", (232, 224, 204), 0.0, 0.6)
    ellipsoid("Cranium", c, (0, -0.0185, -0.001), (0.0112, 0.0105, 0.0122), bone)
    box("Jaw", c, (0, -0.0292, 0.0028), (0.0132, 0.0078, 0.0115), bone, bevel=0.0032)
    for sx in (-1, 1):
        ellipsoid("Socket", c, (sx * 0.0043, -0.0205, 0.0092), (0.0031, 0.0033, 0.0026), INK(), segs=(14, 10))
    ellipsoid("Nose", c, (0, -0.0252, 0.0099), (0.0013, 0.0019, 0.0015), INK(), segs=(10, 8))
    for k in range(5):   # teeth
        box("Tooth", c, (-0.0042 + k * 0.0021, -0.0292, 0.0088), (0.0015, 0.0032, 0.0011), mat("Teeth", (250, 248, 240), 0.0, 0.4), 0.0003)


def ruby_heart(c):
    hang_loop(c, GOLD())
    pts = []
    for k in range(64):
        t = 2 * math.pi * k / 64
        x = 16 * math.sin(t) ** 3
        y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        pts.append((x * 0.00078, y * 0.00078 - 0.0215))
    pts.reverse() if sum(pts[i][0] * pts[(i + 1) % 64][1] - pts[(i + 1) % 64][0] * pts[i][1] for i in range(64)) < 0 else None
    slab("Heart", c, pts, 0.0085, mat("Ruby", (230, 30, 64), 0.0, 0.15, glow=True), 0.0028)
    torus("Cap", c, (0, -0.0102, 0), 0.0018, 0.0007, GOLD(), axis="z", spin=math.pi / 2, segs=(16, 6))


def frost_crystal(c):
    hang_loop(c)
    ice = mat("Ice", (120, 220, 255), 0.0, 0.1, glow=True)
    lathe_y("Crystal", c, 0, 0, [(-0.0075, 0.0), (-0.0145, 0.0058), (-0.041, 0.0058), (-0.0555, 0.0)], ice, segs=6,
            smooth=False, rot=math.pi / 6)
    for sx, h in ((-1, 0.019), (1, 0.015)):   # two small crystals at its sides
        bm_obj = lathe_y("Shard", c, 0, 0, [(0.0, 0.0), (-0.003, 0.0026), (-h, 0.0026), (-h - 0.006, 0.0)], ice, segs=6,
                         smooth=False)
        bm_obj.data.transform(Matrix.Translation(G(sx * 0.0058, -0.024, 0.0)) @ Matrix.Rotation(sx * 0.5, 4, "Y"))
    lathe_y("Cap", c, 0, 0, [(-0.0068, 0.0), (-0.0068, 0.0034), (-0.0098, 0.0040), (-0.0102, 0.0)], SILVER(), segs=16)


def royal_crown(c):
    hang_loop(c, GOLD())
    lathe_y("Orb", c, 0, 0, [(-0.0080, 0.0), (-0.0085, 0.0014), (-0.0100, 0.0021), (-0.0115, 0.0014), (-0.0120, 0.0)], GOLD(), segs=16)
    band_top, band_bot, R = -0.0225, -0.0335, 0.0125
    lathe_y("Band", c, 0, 0, [(band_top, R - 0.0012), (band_top, R), (band_bot, R), (band_bot, R - 0.0012)], GOLD(), segs=40)
    lathe_y("Velvet", c, 0, 0, [(band_top + 0.008, 0.0), (band_top + 0.006, 0.0065), (band_top + 0.001, R - 0.0013),
                                (band_bot + 0.001, R - 0.0013), (band_bot + 0.001, 0.0)], mat("Velvet", (150, 20, 40), 0.0, 0.9))
    gems = [mat("GemRed", (255, 40, 60), 0.0, 0.1, glow=True), mat("GemBlue", (60, 140, 255), 0.0, 0.1, glow=True)]
    for k in range(6):   # points round the top, each with a ball, and a gem on the band below
        a = k * math.pi / 3
        x, z = math.cos(a) * (R - 0.0006), math.sin(a) * (R - 0.0006)
        pt = lathe_y("Point", c, x, z, [(band_top - 0.0002, 0.0026), (band_top + 0.0068, 0.0), ], GOLD(), segs=8)
        ellipsoid("Ball", c, (x, band_top + 0.0074, z), 0.0013, GOLD(), segs=(10, 8))
        gx, gz = math.cos(a + math.pi / 6) * (R + 0.0004), math.sin(a + math.pi / 6) * (R + 0.0004)
        ellipsoid("Gem", c, (gx, (band_top + band_bot) / 2, gz), 0.0019, gems[k % 2], segs=(8, 6), smooth=False)
    lathe_y("Stem", c, 0, 0, [(-0.0118, 0.0008), (band_top + 0.0075, 0.0008)], GOLD(), segs=10)


def phoenix_orb(c):
    hang_loop(c, GOLD())
    cy = -0.0235
    ellipsoid("Core", c, (0, cy, 0), 0.0088, mat("PhoenixFire", (255, 120, 30), 0.0, 0.2, glow=True))
    for k in range(3):   # a cage of gold rings round it
        torus(f"Cage{k}", c, (0, cy, 0), 0.0108, 0.0008, GOLD(), axis="z", spin=k * math.pi / 3, segs=(36, 8))
    torus("Belt", c, (0, cy, 0), 0.0108, 0.0008, GOLD(), axis="y", segs=(36, 8))
    lathe_y("Crown", c, 0, 0, [(-0.0085, 0.0), (-0.0090, 0.0018), (-0.0128, 0.0042), (-0.0136, 0.0)], GOLD(), segs=20)
    lathe_y("Tip", c, 0, 0, [(cy - 0.0102, 0.0), (cy - 0.0102, 0.0036), (cy - 0.0145, 0.0014), (cy - 0.0185, 0.0)], GOLD(), segs=20)
    for k in range(3):   # tail feathers below
        a = (k - 1) * 0.45
        f = slab("Feather", c, [(-0.0016, 0), (0.0016, 0), (0.001, -0.011), (0, -0.0135), (-0.001, -0.011)], 0.0012,
                 mat("Feather", (255, 70, 30), 0.0, 0.3, glow=True), 0.0004)
        f.data.transform(Matrix.Translation(G(0, cy - 0.0165, 0)) @ Matrix.Rotation(a, 4, "Y"))


CHARMS = {
    "dog_tag": dog_tag, "brass_round": brass_round, "lucky_die": lucky_die,
    "rubber_duck": rubber_duck, "mini_grenade": mini_grenade, "bone_skull": bone_skull,
    "ruby_heart": ruby_heart, "frost_crystal": frost_crystal,
    "royal_crown": royal_crown, "phoenix_orb": phoenix_orb,
}

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
os.makedirs(OUT, exist_ok=True)
os.makedirs(OUT_BLEND, exist_ok=True)
colls = {}
for i, (name, build) in enumerate(CHARMS.items()):
    c = bpy.data.collections.new("charm_" + name)
    scene.collection.children.link(c)
    build(c)
    for ob in c.objects:
        bake_shade(ob)
    colls[name] = c

for name, c in colls.items():
    bpy.ops.object.select_all(action="DESELECT")
    for ob in c.objects:
        ob.select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format="GLB", use_selection=True,
                              export_yup=True, export_apply=True, export_normals=True, export_colors=True,
                              export_materials="EXPORT")
    print(f"[charm] {name}: {len(c.objects)} parts", flush=True)

# Spread them out in a row for the .blend, so they're easy to look at side by side.
for i, c in enumerate(colls.values()):
    for ob in c.objects:
        ob.location.x += i * 0.05
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT_BLEND, "charms.blend"))
