# Builds the match maps in Blender and bakes their lighting.
#
#   blender -b --python tools/blender/make_maps.py            (all maps)
#   blender -b --python tools/blender/make_maps.py -- dockyard (one map)
#
# For each map this writes, into assets/maps/:
#   <map>.glb          the playable area as one mesh, with lightmap UVs
#   <map>_light.png    its baked lighting: sun, soft shadows, bounce light and the surface colours, all in one image
#   <map>_backdrop.glb what you see beyond the walls (sea, cranes, mountains, trees), simple coloured shapes
#   <map>.txt          what the game needs to play it: size, sky colours, spawn points and collision boxes
# and saves the scene to assets/blender/<map>.blend.
#
# Coordinates in this file are the game's: x right, y up, z forward (Blue spawns at -z, Red at +z).
# Every map is point-symmetric (each piece also appears turned 180 degrees around the middle), so neither side
# has an advantage. Collision boxes come from the same pieces that are drawn, so they always line up.

import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "assets", "maps")
BLEND_DIR = os.path.join(ROOT, "assets", "blender")
os.makedirs(OUT, exist_ok=True)

LIGHTMAP_SIZE = 4096   # the maps are big: more texels keep the shadows sharp
BAKE_SAMPLES = 24


def G(x, y, z):
    """Game coordinates -> Blender coordinates."""
    return Vector((x, -z, y))


def lin(c):
    def ch(v):
        v /= 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return (ch(c[0]), ch(c[1]), ch(c[2]), 1.0)


# ---------------------------------------------------------------- scene state

class MapBuilder:
    def __init__(self):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.scene = bpy.context.scene
        self.play = bpy.data.collections.new("play")       # lightmapped
        self.back = bpy.data.collections.new("backdrop")   # simple colours
        self.scene.collection.children.link(self.play)
        self.scene.collection.children.link(self.back)
        self.colliders = []   # (min, max) in game coordinates
        self.ramps = []       # (min, max, direction code) in game coordinates
        self.mats = {}
        self.count = 0

    # -- materials: a colour, roughness, and optional grime so big surfaces aren't flat
    def mat(self, name, col, grime=0.0, grime_scale=1.5):
        if name in self.mats:
            return self.mats[name]
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        nt = m.node_tree
        bsdf = nt.nodes["Principled BSDF"]
        bsdf.inputs["Roughness"].default_value = 0.85
        bsdf.inputs["Specular IOR Level"].default_value = 0.2 if "Specular IOR Level" in bsdf.inputs else 0
        if grime > 0:
            tc = nt.nodes.new("ShaderNodeTexCoord")
            nz = nt.nodes.new("ShaderNodeTexNoise")
            nz.inputs["Scale"].default_value = grime_scale
            nz.inputs["Detail"].default_value = 4
            nt.links.new(tc.outputs["Object"], nz.inputs["Vector"])
            ramp = nt.nodes.new("ShaderNodeValToRGB")
            dark = [c * (1 - grime) for c in col]
            ramp.color_ramp.elements[0].color = lin(dark)
            ramp.color_ramp.elements[0].position = 0.35
            ramp.color_ramp.elements[1].color = lin(col)
            ramp.color_ramp.elements[1].position = 0.65
            nt.links.new(nz.outputs["Fac"], ramp.inputs[0])
            nt.links.new(ramp.outputs[0], bsdf.inputs["Base Color"])
        else:
            bsdf.inputs["Base Color"].default_value = lin(col)
        m.diffuse_color = lin(col)
        self.mats[name] = m
        return m

    def emit_mat(self, name, col):
        """A light fixture: glows, so its bake comes out bright."""
        if name in self.mats:
            return self.mats[name]
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        bsdf = m.node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Base Color"].default_value = lin(col)
        self.mats[name] = m
        return m

    # -- meshes
    def _obj(self, name, bm, m, back=False):
        me = bpy.data.meshes.new(name)
        bm.to_mesh(me)
        bm.free()
        ob = bpy.data.objects.new(name, me)
        (self.back if back else self.play).objects.link(ob)
        me.materials.append(m)
        self.count += 1
        return ob

    def collide(self, mn, mx):
        self.colliders.append((tuple(mn), tuple(mx)))

    def box(self, c, size, m, bevel=0.0, collide=True, back=False, name="box"):
        """Axis-aligned box: centre c and size (w, h, l) in game coordinates."""
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        for v in bm.verts:
            v.co = G(c[0] + v.co.x * size[0], c[1] + v.co.z * size[1], c[2] - v.co.y * size[2])
        if bevel > 0:
            bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=2, affect="EDGES", clamp_overlap=True)
        if collide:
            self.collide((c[0] - size[0] / 2, c[1] - size[1] / 2, c[2] - size[2] / 2),
                         (c[0] + size[0] / 2, c[1] + size[1] / 2, c[2] + size[2] / 2))
        return self._obj(name, bm, m, back)

    def cyl(self, c, r, h, m, axis="y", segs=20, collide=True, back=False, r2=None, name="cyl"):
        """Cylinder (or cone with r2) centred on c, along a game axis."""
        bm = bmesh.new()
        r2 = r if r2 is None else r2
        bmesh.ops.create_cone(bm, cap_ends=True, segments=segs, radius1=r, radius2=r2, depth=h)
        for v in bm.verts:
            x, y, z = v.co.x, v.co.y, v.co.z  # cone along Blender z
            if axis == "y":
                v.co = G(c[0] + x, c[1] + z, c[2] + y)
            elif axis == "x":
                v.co = G(c[0] + z, c[1] + y, c[2] + x)
            else:
                v.co = G(c[0] + x, c[1] + y, c[2] + z)
        # Swapping axes mirrors the mesh and turns it inside out. It is convex, so any face
        # pointing toward the centre is backwards: flip those.
        bm.normal_update()
        mid = G(*c)
        inward = [f for f in bm.faces if (f.calc_center_median() - mid).dot(f.normal) < 0]
        if inward:
            bmesh.ops.reverse_faces(bm, faces=inward)
        if collide:
            rr = max(r, r2)
            ext = {"y": (rr, h / 2, rr), "x": (h / 2, rr, rr), "z": (rr, rr, h / 2)}[axis]
            self.collide((c[0] - ext[0], c[1] - ext[1], c[2] - ext[2]), (c[0] + ext[0], c[1] + ext[1], c[2] + ext[2]))
        return self._obj(name, bm, m, back)

    def prism(self, c, profile, length, m, axis="x", collide=True, back=False, name="prism"):
        """A 2D profile [(across, up)] extruded along a game axis (x or z), centred on c."""
        bm = bmesh.new()
        rings = []
        for s in (-0.5, 0.5):
            ring = []
            for a, u in profile:
                if axis == "x":
                    ring.append(bm.verts.new(G(c[0] + s * length, c[1] + u, c[2] + a)))
                else:
                    ring.append(bm.verts.new(G(c[0] + a, c[1] + u, c[2] + s * length)))
            rings.append(ring)
        n = len(profile)
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new([rings[0][i], rings[0][j], rings[1][j], rings[1][i]])
        bm.faces.new(rings[0])
        bm.faces.new(list(reversed(rings[1])))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        if collide:
            amin = min(p[0] for p in profile); amax = max(p[0] for p in profile)
            umin = min(p[1] for p in profile); umax = max(p[1] for p in profile)
            if axis == "x":
                self.collide((c[0] - length / 2, c[1] + umin, c[2] + amin), (c[0] + length / 2, c[1] + umax, c[2] + amax))
            else:
                self.collide((c[0] + amin, c[1] + umin, c[2] - length / 2), (c[0] + amax, c[1] + umax, c[2] + length / 2))
        return self._obj(name, bm, m, back)


CURRENT = None   # the map being built (set in build())


def sym(fn, x, z, *args, **kw):
    """Places a piece and its twin turned 180 degrees around the middle of the map. Library pieces (which take
    the builder first) get the current map's builder; small one-off lambdas don't need it."""
    if fn in PIECES:
        fn(CURRENT, x, z, False, *args, **kw)
        fn(CURRENT, -x, -z, True, *args, **kw)
    else:
        fn(x, z, False, *args, **kw)
        fn(-x, -z, True, *args, **kw)


# ---------------------------------------------------------------- pieces

def container(B, x, z, flip, along="z", color=(180, 60, 40), y0=0.0, ridge_sides=(-1, 1)):
    """A shipping container with ridged sides and doors at one end."""
    L, W, H = 6.06, 2.44, 2.59
    body = B.mat(f"container_{color}", color, grime=0.25, grime_scale=2.5)
    trim = B.mat(f"container_trim_{color}", tuple(int(v * 0.72) for v in color))
    sx, sz = (W, L) if along == "z" else (L, W)
    B.box((x, y0 + H / 2, z), (sx, H, sz), body, bevel=0.02, name="container")
    # ridges along both long sides
    n = 18
    sides = tuple(-v for v in ridge_sides) if flip else ridge_sides   # the mirrored twin keeps the same outer side
    for i in range(n):
        t = -L / 2 + 0.35 + i * (L - 0.7) / (n - 1)
        for side in sides:
            if along == "z":
                B.box((x + side * (W / 2 + 0.025), y0 + H / 2, z + t), (0.05, H - 0.25, 0.12), trim, collide=False, name="ridge")
            else:
                B.box((x + t, y0 + H / 2, z + side * (W / 2 + 0.025)), (0.12, H - 0.25, 0.05), trim, collide=False, name="ridge")
    # door end: frame and locking bars
    end = -1 if flip else 1
    steel = B.mat("steel", (120, 124, 130))
    for k in range(4):
        a = -W / 2 + 0.35 + k * (W - 0.7) / 3
        if along == "z":
            B.box((x + a, y0 + H / 2, z + end * (L / 2 + 0.04)), (0.05, H - 0.3, 0.05), steel, collide=False, name="bar")
        else:
            B.box((x + end * (L / 2 + 0.04), y0 + H / 2, z + a), (0.05, H - 0.3, 0.05), steel, collide=False, name="bar")
    # Roof panel, sitting a touch above the body (two surfaces at the same height bake black). It overhangs the
    # long sides but stops short of the ends, so it never runs into a container or wall placed end to end.
    if along == "z":
        B.box((x, y0 + H - 0.03, z), (W + 0.04, 0.1, L - 0.06), trim, collide=False, name="roof")
    else:
        B.box((x, y0 + H - 0.03, z), (L - 0.06, 0.1, W + 0.04), trim, collide=False, name="roof")


def crate(B, x, z, flip, s=1.2, y0=0.0, stack=1):
    """Wooden crates with a darker frame around each edge. The frame pieces meet end to end (overlapping pieces
    would flicker): corner posts run the full height of the stack, and the rails fit between them."""
    wood = B.mat("wood", (176, 128, 74), grime=0.2, grime_scale=4)
    frame = B.mat("wood_dark", (120, 82, 44))
    e, t, out = s / 2, 0.09, 0.01           # half size, frame thickness, how far the frame stands proud
    c = e - t / 2 + out                      # centre line of a frame piece
    rail = s - 2 * (t - out)                 # rails stop at the posts' inner faces
    for a in (-1, 1):
        for b in (-1, 1):                    # corner posts, the whole stack tall, a touch above the top
            B.box((x + a * c, y0 + (stack * s + 0.01) / 2, z + b * c), (t, stack * s + 0.01, t), frame, collide=False)
    for k in range(stack):
        cy = y0 + s / 2 + k * s
        B.box((x, cy, z), (s, s, s), wood, bevel=0.015, name="crate")
        for a in ((-1, 1) if k == 0 else (1,)):   # a stacked crate sits on the one below's top rails
            for b in (-1, 1):
                B.box((x, cy + a * c, z + b * c), (rail, t, t), frame, collide=False)
                B.box((x + b * c, cy + a * c, z), (t, t, rail), frame, collide=False)


def barrier(B, x, z, flip, along="x", length=2.0, color=(196, 196, 190)):
    """A concrete road barrier (sloped sides)."""
    con = B.mat(f"concrete_{color}", color, grime=0.18, grime_scale=3)
    prof = [(-0.3, 0.0), (0.3, 0.0), (0.3, 0.08), (0.12, 0.3), (0.1, 0.85), (-0.1, 0.85), (-0.12, 0.3), (-0.3, 0.08)]
    B.prism((x, 0, z), prof, length, con, axis=along, name="barrier")
    stripe = B.mat("barrier_stripe", (230, 170, 40))
    if along == "x":
        B.box((x, 0.6, z), (length + 0.016, 0.08, 0.25), stripe, collide=False)
    else:
        B.box((x, 0.6, z), (0.25, 0.08, length + 0.016), stripe, collide=False)


RAMP_DIRS = {"x+": (1, 0), "x-": (-1, 0), "z+": (0, 1), "z-": (0, -1)}
RAMP_CODE = {(1, 0): 0, (-1, 0): 1, (0, 1): 2, (0, -1): 3}   # how the game numbers the four directions


def wedge(B, x0, z0, d, length, height, width, m, y0=0.0, lift=0.0, name="ramp"):
    """A solid ramp from (x0, z0) at its low end, climbing `height` over `length` in direction d.
    lift raises the whole slope (for trim strips that sit just on top of a ramp)."""
    bm = bmesh.new()
    ax, az = (0, 1) if d[0] else (1, 0)   # across the ramp
    pts = []
    for t in (0, 1):
        for s in (-0.5, 0.5):
            px = x0 + d[0] * length * t + ax * width * s
            pz = z0 + d[1] * length * t + az * width * s
            pts.append((px, pz, t))
    v = {}
    for (px, pz, t) in pts:
        v[(px, pz, "b")] = bm.verts.new(G(px, y0, pz))
        top = y0 + height * t + lift
        if top > y0 + 1e-4:
            v[(px, pz, "t")] = bm.verts.new(G(px, top, pz))
    (l0, l1, h0, h1) = pts
    def V(p, k):
        return v.get((p[0], p[1], k)) or v[(p[0], p[1], "b")]
    faces = [
        [V(l0, "t"), V(l1, "t"), V(h1, "t"), V(h0, "t")],      # slope
        [V(h0, "b"), V(h0, "t"), V(h1, "t"), V(h1, "b")],      # high end
        [V(l0, "b"), V(h0, "b"), V(h1, "b"), V(l1, "b")],      # floor
        [V(l0, "b"), V(l0, "t"), V(h0, "t"), V(h0, "b")],      # sides
        [V(l1, "b"), V(h1, "b"), V(h1, "t"), V(l1, "t")],
    ]
    if lift > 0:
        faces.append([V(l0, "b"), V(l1, "b"), V(l1, "t"), V(l0, "t")])   # low end
    for f in faces:
        uniq = []
        for vert in f:
            if vert not in uniq:
                uniq.append(vert)
        if len(uniq) >= 3:
            bm.faces.new(uniq)
    bm.normal_update()   # convex, so flip any face that points inward
    mid = G(x0 + d[0] * length / 2, y0 + height / 3, z0 + d[1] * length / 2)
    inward = [f for f in bm.faces if (f.calc_center_median() - mid).dot(f.normal) < 0]
    if inward:
        bmesh.ops.reverse_faces(bm, faces=inward)
    return B._obj(name, bm, m)


def ramp(B, x, z, flip, direction, length, height, width, m, y0=0.0, trim=(230, 170, 40)):
    """A walkable ramp starting at (x, z) and climbing toward direction ('x+', 'x-', 'z+', 'z-'), with
    painted strips along its edges. The game gets it as a real slope, not as steps."""
    d = RAMP_DIRS[direction]
    if flip:
        d = (-d[0], -d[1])
    wedge(B, x, z, d, length, height, width, m, y0=y0)
    edge = B.mat(f"ramp_edge_{trim}", trim)
    ax, az = (0, 1) if d[0] else (1, 0)
    for s in (-1, 1):   # strips just inside each edge, slightly proud of the slope
        off = s * (width / 2 - 0.06)
        shrink = 0.02 / length   # end 2 cm before the high end, a little lower to keep the same slope
        wedge(B, x + ax * off, z + az * off, d, length * (1 - shrink), height * (1 - shrink), 0.1, edge, y0=y0, lift=0.02, name="ramp_edge")
    x1, z1 = x + d[0] * length, z + d[1] * length
    if d[0]:
        mn, mx = (min(x, x1), y0, z - width / 2), (max(x, x1), y0 + height, z + width / 2)
    else:
        mn, mx = (x - width / 2, y0, min(z, z1)), (x + width / 2, y0 + height, max(z, z1))
    B.ramps.append((mn, mx, RAMP_CODE[d]))


def lamp(B, x, z, flip, h=6.0, arm=1.2, face=None):
    """A street lamp: pole, arm and a lit head."""
    pole = B.mat("lamp_pole", (70, 74, 82))
    B.cyl((x, h / 2, z), 0.09, h, pole, segs=12, name="pole")
    B.cyl((x, 0.15, z), 0.2, 0.3, pole, segs=12, collide=False)
    dx, dz = face if face else (0, 1)
    if flip:
        dx, dz = -dx, -dz
    ax, az = x + dx * arm / 2, z + dz * arm / 2
    B.box((ax, h - 0.1, az), (abs(dx) * arm + 0.1, 0.1, abs(dz) * arm + 0.1), pole, collide=False)
    hx, hz = x + dx * arm, z + dz * arm
    B.box((hx, h - 0.22, hz), (0.5, 0.16, 0.5), pole, collide=False)
    B.box((hx, h - 0.31, hz), (0.4, 0.03, 0.4), B.emit_mat("lamp_glow", (255, 236, 190)), collide=False)


def tank(B, x, z, flip, along="x", r=1.2, length=5.0, color=(220, 220, 214)):
    """A horizontal fuel tank on two cradles."""
    body = B.mat(f"tank_{color}", color, grime=0.15)
    B.cyl((x, r + 0.35, z), r, length, body, axis=along, segs=28, name="tank")
    dark = B.mat("tank_cradle", (80, 84, 92))
    for s in (-0.32, 0.32):
        if along == "x":
            B.box((x + s * length, 0.45, z), (0.3, 0.9, r * 1.7), dark, collide=False)
        else:
            B.box((x, 0.45, z + s * length), (r * 1.7, 0.9, 0.3), dark, collide=False)
    band = B.mat("tank_band", (200, 60, 50))
    B.cyl((x, r + 0.35, z), r + 0.02, 0.25, band, axis=along, segs=28, collide=False)


def hut(B, x, z, flip, along="z", length=7.0, r=2.4, color=(150, 160, 170)):
    """A half-round metal hut (quonset) with an end wall and a door."""
    skin = B.mat(f"hut_{color}", color, grime=0.12)
    segs = 16
    prof = [(math.cos(math.pi * i / segs) * r, math.sin(math.pi * i / segs) * r) for i in range(segs + 1)]
    B.prism((x, 0, z), prof, length, skin, axis="x" if along == "x" else "z", name="hut")
    end = -1 if flip else 1
    door = B.mat("hut_door", (60, 64, 72))
    if along == "z":
        B.box((x, 1.0, z + end * (length / 2 + 0.03)), (1.2, 2.0, 0.06), door, collide=False)
    else:
        B.box((x + end * (length / 2 + 0.03), 1.0, z), (0.06, 2.0, 1.2), door, collide=False)
    ribs = B.mat(f"hut_rib_{color}", tuple(int(v * 0.8) for v in color))
    for k in range(5):
        t = -length / 2 + 0.5 + k * (length - 1) / 4
        rib = [(math.cos(math.pi * i / segs) * (r + 0.04), math.sin(math.pi * i / segs) * (r + 0.04)) for i in range(segs + 1)]
        rib += [(math.cos(math.pi * i / segs) * (r - 0.01), math.sin(math.pi * i / segs) * (r - 0.01)) for i in range(segs, -1, -1)]
        if along == "z":
            B.prism((x, 0, z + t), rib, 0.12, ribs, axis="z", collide=False)
        else:
            B.prism((x + t, 0, z), rib, 0.12, ribs, axis="x", collide=False)


def pine(B, x, z, h=7.0, back=True):
    """A pine tree for scenery: trunk and three stacked cones."""
    trunk = B.mat("pine_trunk", (92, 64, 44))
    needles = B.mat("pine_needles", (46, 92, 64))
    snow = B.mat("pine_snow", (236, 242, 248))
    B.cyl((x, h * 0.12, z), 0.18, h * 0.24, trunk, segs=8, collide=False, back=back)
    for k, (y, r) in enumerate(((0.25, 0.42), (0.5, 0.32), (0.72, 0.22))):
        B.cyl((x, h * (y + 0.12), z), h * r, h * 0.3, needles, segs=10, r2=0.05, collide=False, back=back)
        B.cyl((x, h * (y + 0.25), z), h * r * 0.45, h * 0.08, snow, segs=10, r2=0.05, collide=False, back=back)


def mountain(B, x, z, r, h, col, snowcap=None):
    m = B.mat(f"mountain_{col}", col)
    B.cyl((x, h / 2, z), r, h, m, segs=9, r2=r * 0.08, collide=False, back=True)
    if snowcap:
        s = B.mat("mountain_snow", snowcap)
        # from 60% of the way up to just over the top, a little wider than the mountain at each height
        B.cyl((x, h * 0.8 + h * 0.004, z), r * (1 - 0.92 * 0.6) * 1.04, h * 0.408, s, segs=9, r2=r * 0.08 * 1.04, collide=False, back=True)


PIECES = {container, crate, barrier, ramp, lamp, tank, hut}


# ---------------------------------------------------------------- maps

def outer_walls(B, X, Z, H, wall, cap, inner_band=None):
    """The four walls around the playable area, with a cap along the top and a band on the inside."""
    t = 1.0
    B.box((0, H / 2, Z + t / 2), (2 * X + 2 * t, H, t), wall, name="wall")
    B.box((0, H / 2, -Z - t / 2), (2 * X + 2 * t, H, t), wall, name="wall")
    B.box((X + t / 2, H / 2, 0), (t, H, 2 * Z), wall, name="wall")
    B.box((-X - t / 2, H / 2, 0), (t, H, 2 * Z), wall, name="wall")
    B.box((0, H + 0.1, Z + t / 2), (2 * X + 2 * t + 0.2, 0.2, t + 0.2), cap, collide=False)
    B.box((0, H + 0.1, -Z - t / 2), (2 * X + 2 * t + 0.2, 0.2, t + 0.2), cap, collide=False)
    B.box((X + t / 2, H + 0.1, 0), (t + 0.2, 0.2, 2 * Z - 0.2), cap, collide=False)   # stop at the end caps
    B.box((-X - t / 2, H + 0.1, 0), (t + 0.2, 0.2, 2 * Z - 0.2), cap, collide=False)
    if inner_band:
        for (y0, y1, m) in inner_band:
            e = 0.04
            B.box((0, (y0 + y1) / 2, Z - e / 2), (2 * X - 2 * e, y1 - y0, e), m, collide=False)   # stop at the side bands
            B.box((0, (y0 + y1) / 2, -Z + e / 2), (2 * X - 2 * e, y1 - y0, e), m, collide=False)
            B.box((X - e / 2, (y0 + y1) / 2, 0), (e, y1 - y0, 2 * Z), m, collide=False)
            B.box((-X + e / 2, (y0 + y1) / 2, 0), (e, y1 - y0, 2 * Z), m, collide=False)


def team_spawns(Z):
    """Spawn points at the back of each half: two rows of six, kept narrow so the shelter wall hides all of them."""
    xs = (-1.0, 1.0, -3.0, 3.0, -5.0, 5.0)
    return [(xs[k % 6], Z - 3.6 - (k // 6) * 1.6) for k in range(12)]


def build_dockyard(B):
    """Dockyard: a big container yard on the harbour at sunset."""
    X, Z, H = 22.0, 34.0, 8.0
    ground = B.mat("asphalt", (92, 94, 100), grime=0.22, grime_scale=0.3)
    B.box((0, -0.05, 0), (2 * X, 0.1, 2 * Z), ground, collide=False, name="ground")
    paint = B.mat("road_paint", (236, 206, 90))
    white = B.mat("road_white", (232, 232, 226))
    MARK_Y = 0.014   # painted lines float 1.2-1.6 cm up: any closer to the ground and they flicker far away
    for side in (-1, 1):  # painted lanes
        B.box((side * 9.5, MARK_Y, 0), (0.18, 0.004, 2 * Z - 2), paint, collide=False)
    for k in range(-5, 6):
        B.box((0, MARK_Y, k * 4.8), (0.16, 0.004, 2.2), white, collide=False)
    for s in (-1, 1):  # hatched spawn zones behind the shelter walls
        for k in range(-5, 6):
            B.box((k * 2.2, MARK_Y, s * (Z - 4.4)), (0.2, 0.004, 3.2), white, collide=False)

    wall = B.mat("warehouse", (168, 150, 128), grime=0.2, grime_scale=0.5)
    cap = B.mat("warehouse_cap", (96, 88, 80))
    band = B.mat("warehouse_band", (120, 96, 74))
    outer_walls(B, X, Z, H, wall, cap, inner_band=[(0, 1.0, band)])
    glass = B.mat("window", (52, 62, 78))
    door = B.mat("rollup", (140, 146, 152))
    for zz in (-28, -20, -12, -4, 4, 12, 20, 28):   # windows high up on the long walls
        for side in (-1, 1):
            B.box((side * (X - 0.03), 5.4, zz), (0.06, 1.3, 2.6), glass, collide=False)
            B.box((side * (X - 0.04), 5.4, zz), (0.07, 0.1, 2.7), cap, collide=False)
    for side in (-1, 1):   # roll-up doors on the end walls, behind the loading docks
        for xx in (-16.5, -5.0, 5.0, 16.5):
            B.box((xx, 2.2, side * (Z - 0.04)), (4.2, 4.4, 0.08), door, collide=False)
            for k in range(11):
                B.box((xx, 0.25 + k * 0.4, side * (Z - 0.09)), (4.1, 0.04, 0.03), cap, collide=False)

    # Spawn shelter: a row of containers in front of each spawn, open at both ends. Nothing in the other
    # half (container tops and catwalks included) can see over it to where players appear.
    shelter = ((176, 62, 44), (48, 110, 150), (200, 140, 40), (64, 126, 84))
    for k, xx in enumerate((-9.09, -3.03, 3.03, 9.09)):
        sym(container, xx, -26.0, along="x", color=shelter[k])
    # Short concrete wings at each end, turned back toward the spawn, so nobody can look in along the shelter.
    wing = B.mat("wing_concrete", (150, 146, 138), grime=0.2)
    hazard = B.mat("wing_hazard", (230, 170, 40))
    def shelter_wing(x, z, flip):
        B.box((x, 1.3, z), (1.0, 2.6, 3.6), wing, bevel=0.03, name="wing")
        B.box((x, 2.62, z), (1.04, 0.04, 3.64), hazard, collide=False)
    for xx in (-12.62, 12.62):
        sym(shelter_wing, xx, -26.6)

    # Loading docks in the back corners, with ramps down toward the shelter's ends.
    dock = B.mat("dock_concrete", (150, 146, 138), grime=0.2)
    edge = B.mat("dock_edge", (230, 170, 40))
    def loading_dock(x, z, flip):
        s = -1 if flip else 1
        B.box((x, 0.6, z), (8.0, 1.2, 2.4), dock, bevel=0.03, name="dock")
        B.box((x, 1.21, z + s * 1.15), (8.0, 0.02, 0.1), edge, collide=False)
    for xx in (-16.5, 16.5):
        sym(loading_dock, xx, -32.8)
        sym(ramp, xx, -28.0, "z-", 3.6, 1.2, 2.6, dock)

    # The middle: two containers side by side make a raised platform, with a ramp up each end.
    sym(container, 0.0, -1.25, along="x", color=(120, 70, 140), ridge_sides=(-1,))   # no ridges in the slit between them
    steel = B.mat("ramp_steel", (110, 114, 120), grime=0.1)
    sym(ramp, -10.8, 1.25, "x+", 7.77, 2.59, 2.3, steel)
    rail = B.mat("rail", (230, 170, 40))
    sym(lambda x, z, f: B.box((x, 2.59 + 0.5, z), (6.06, 0.06, 0.06), rail, collide=False), 0.0, -2.42)

    # Catwalks along the side walls, halfway down, each reached by a ramp from one team's side.
    walk = B.mat("catwalk", (100, 104, 112), grime=0.12)
    def catwalk(x, z, flip):
        s = -1 if flip else 1
        B.box((x, 1.0, z), (3.5, 2.0, 12.0), walk, bevel=0.02, name="catwalk")
        B.box((x - s * 1.65, 2.45, z), (0.2, 0.9, 12.0), walk, name="parapet")   # cover along its edge
        B.box((x - s * 1.65, 2.92, z), (0.24, 0.04, 12.0), rail, collide=False)
    sym(catwalk, 20.25, 0.0)
    sym(ramp, 20.25, -12.0, "z+", 6.0, 2.0, 3.4, walk)

    # Flanks: a tall stack on one side, single containers and a lane blocker on the other.
    sym(container, -16.0, -12.0, along="z", color=(176, 62, 44))
    sym(container, -16.0, -12.0, along="z", color=(48, 110, 150), y0=2.59)
    sym(container, 15.0, -16.0, along="z", color=(64, 126, 84))
    sym(container, 8.0, -19.0, along="x", color=(200, 140, 40))
    sym(container, -5.0, -14.0, along="x", color=(150, 150, 156))

    # Crates, barriers and pallets for cover between the big pieces.
    sym(crate, -4.5, -21.5, stack=2)
    sym(crate, -3.22, -21.6)   # a few cm clear of its neighbour, so their frames don't overlap
    sym(crate, 4.5, -23.0, s=1.0)
    sym(crate, 10.0, -7.0, stack=2)
    sym(crate, 11.2, -7.6, s=1.0)
    sym(crate, -8.0, -5.0)
    sym(crate, -12.0, -20.0, stack=2)
    sym(crate, 3.0, -8.0, s=1.0)
    sym(barrier, 0.0, -9.5, along="x", length=3.0)
    sym(barrier, -9.0, -17.5, along="z", length=2.4)
    sym(barrier, 16.0, -22.5, along="x", length=2.4)
    sym(barrier, -17.0, -22.5, along="x", length=2.4)
    sym(barrier, 13.0, -2.0, along="z", length=2.4)
    pallet = B.mat("pallet", (150, 112, 70))
    def pallets(x, z, flip):
        for k in range(4):
            B.box((x, 0.07 + k * 0.15, z), (1.2, 0.14, 1.0), pallet, bevel=0.01, collide=False, name="pallet")
        B.collide((x - 0.6, 0, z - 0.5), (x + 0.6, 0.6, z + 0.5))
    sym(pallets, 18.0, -17.0)
    sym(pallets, -18.8, -19.0)
    bollard = B.mat("bollard", (230, 170, 40))
    for bx in (-3.0, -1.0, 1.0, 3.0):
        sym(lambda x, z, f: B.cyl((x, 0.45, z), 0.13, 0.9, bollard, segs=12), bx, -23.6)
    sym(lamp, -20.8, -16.0, face=(1, 0))
    sym(lamp, 20.8, -24.0, face=(-1, 0))
    sym(lamp, -20.8, 14.0, face=(1, 0))

    # Beyond the walls: the sea, a quay, cranes and warehouses on the far side.
    sea = B.mat("sea", (40, 92, 130))
    B.box((0, -1.2, 0), (500, 0.2, 500), sea, collide=False, back=True)
    quay = B.mat("quay", (120, 116, 110))
    B.box((0, -0.7, 0), (2 * X + 30, 1.2, 2 * Z + 30), quay, collide=False, back=True)  # 10 cm below the yard
    crane = B.mat("crane", (210, 80, 50))
    for (cx, cz) in ((-34, -46), (32, 48), (50, -12)):
        for dx in (-3, 3):
            for dz in (-3, 3):
                B.box((cx + dx, 10, cz + dz), (0.6, 20, 0.6), crane, collide=False, back=True)
        B.box((cx, 20.5, cz), (7, 1.2, 7), crane, collide=False, back=True)
        B.box((cx + 10, 22, cz), (30, 1.0, 1.4), crane, collide=False, back=True)
    shed = B.mat("far_shed", (150, 130, 118))
    for (sx, sz, w, l, h) in ((-50, 24, 18, 30, 11), (46, -48, 30, 16, 13), (0, 72, 56, 14, 10), (0, -74, 50, 14, 12)):
        B.box((sx, h / 2, sz), (w, h, l), shed, collide=False, back=True)
        B.box((sx, -0.6, sz), (w + 8, 1.2, l + 8), quay, collide=False, back=True)   # the pier it stands on
    sky = ((58, 70, 150), (255, 170, 120))
    sun = dict(elev=34, azim=-35, color=(255, 214, 170), strength=4.6, sky=(0.5, 0.52, 0.7), sky_strength=1.3)
    ffa = ((-19, -29), (19, 29), (12, -10), (-12, 10), (-19, 13), (19, -13), (0, -18), (0, 18))
    return X, Z, sky, sun, ffa


def build_frost(B):
    """Frost Outpost: a big snowed-in research base in the mountains."""
    X, Z, H = 21.0, 32.0, 5.5
    snow = B.mat("snow", (232, 238, 244), grime=0.06, grime_scale=0.35)
    B.box((0, -0.05, 0), (2 * X, 0.1, 2 * Z), snow, collide=False, name="ground")
    path = B.mat("trodden_snow", (200, 206, 214), grime=0.08)
    B.box((0, 0.014, 0), (3.0, 0.004, 2 * Z - 1), path, collide=False)   # 1.2-1.6 cm up, clear of the snow
    for side in (-1, 1):
        B.box((side * 12.0, 0.014, 0), (2.0, 0.004, 2 * Z - 14), path, collide=False)
    wall = B.mat("concrete_wall", (150, 156, 164), grime=0.16, grime_scale=0.6)
    cap = B.mat("wall_snow", (240, 244, 248))
    stripe = B.mat("wall_stripe", (200, 60, 50))
    outer_walls(B, X, Z, H, wall, cap, inner_band=[(1.6, 1.8, stripe)])
    fence = B.mat("fence", (90, 96, 106))
    for side in (-1, 1):  # fence posts on top of the long walls
        for k in range(-15, 16):
            B.box((side * (X + 0.5), H + 0.2 + 0.8, k * 2.0), (0.08, 1.6, 0.08), fence, collide=False)   # on the cap
        B.box((side * (X + 0.5), H + 1.7, 0), (0.05, 0.05, 2 * Z), fence, collide=False)

    # Spawn shelter: a row of concrete blast walls in front of each spawn, open at both ends. Too tall for
    # anyone in the other half (the watchtower included) to see over to where players appear.
    tw = B.mat("blast_wall", (168, 172, 178), grime=0.14)
    def blast_walls(x, z, flip):
        B.collide((x - 12.5, 0, z - 0.35), (x + 12.5, 2.8, z + 0.35))   # one box: no cracks to shoot through
        for k in range(10):
            cx = x - 11.25 + k * 2.5
            B.box((cx, 1.45, z), (2.46, 2.7, 0.7), tw, bevel=0.03, collide=False, name="blastwall")
            B.box((cx, 0.15, z), (2.40, 0.3, 1.3), tw, bevel=0.02, collide=False, name="blastfoot")
            B.box((cx, 2.84, z), (2.46, 0.1, 0.78), cap, collide=False, name="blastsnow")
            B.box((cx, 1.7, z + (0.36 if flip else -0.36)), (2.46, 0.2, 0.02), stripe, collide=False)
    sym(blast_walls, 0.0, -25.0)
    def blast_wing(x, z, flip):   # short wings at each end, turned back toward the spawn
        B.collide((x - 0.35, 0, z - 1.8), (x + 0.35, 2.8, z + 1.8))
        out = 1 if x > 0 else -1   # the foot sticks out on the outside only, clear of the shelter's feet
        for k in (-0.9, 0.9):
            B.box((x, 1.45, z + k), (0.7, 2.7, 1.76), tw, bevel=0.03, collide=False, name="blastwall")
            B.box((x + out * 0.15, 0.15, z + k), (1.0, 0.3, 1.76), tw, bevel=0.02, collide=False, name="blastfoot")
            B.box((x, 2.84, z + k), (0.72, 0.1, 1.76), cap, collide=False, name="blastsnow")
    for xx in (-12.85, 12.85):
        sym(blast_wing, xx, -26.85)

    # The watchtower in the middle: stand on the deck or fight under it. Ramps climb its sides.
    deck = B.mat("tower_deck", (120, 100, 80))
    legs = B.mat("tower_legs", (80, 86, 96))
    B.box((0, 2.6, 0), (5.0, 0.3, 5.0), deck, bevel=0.03, name="deck")
    for a in (-2.2, 2.2):
        for b in (-2.2, 2.2):
            B.box((a, 1.225, b), (0.3, 2.45, 0.3), legs, name="leg")
    for s in (-1, 1):  # railings along the deck's front and back (the ramps come up the sides)
        B.box((0, 3.3, s * 2.42), (4.84, 0.08, 0.08), legs, collide=False)
        for a in (-2.42, 0.0, 2.42):
            B.box((a, 3.15, s * 2.42), (0.1, 0.8, 0.1), legs, collide=False)   # standing on the deck
    roof = B.mat("tower_roof", (190, 60, 50))
    for a in (-2.2, 2.2):
        for b in (-2.2, 2.2):
            B.box((a, 4.15, b), (0.16, 2.8, 0.16), legs, collide=False)
    B.prism((0, 5.5, 0), [(-2.9, 0.0), (2.9, 0.0), (0.0, 1.2)], 5.8, roof, axis="x", collide=False)
    steel = B.mat("ramp_steel", (110, 114, 120), grime=0.1)
    sym(ramp, -11.25, 1.6, "x+", 8.75, 2.75, 1.5, steel, trim=(200, 60, 50))
    antenna = B.mat("antenna", (200, 200, 205))
    B.cyl((0, 7.5, 0), 0.05, 3.2, antenna, segs=8, collide=False)

    # Generator sheds: flat roofs you can climb by a ramp from your own side.
    shed = B.mat("shed", (120, 130, 140), grime=0.15)
    shed_roof = B.mat("shed_roof", (236, 240, 246))
    def gen_shed(x, z, flip):
        B.box((x, 1.1, z), (4.0, 2.2, 3.0), shed, bevel=0.03, name="shed")
        B.box((x, 2.24, z), (4.1, 0.08, 3.1), shed_roof, collide=False)
        s = -1 if flip else 1   # door on the side away from the ramp
        B.box((x + 1.0, 0.9, z + s * 1.51), (0.9, 1.8, 0.04), B.mat("hut_door", (60, 64, 72)), collide=False)
    sym(gen_shed, -7.0, -9.0)
    sym(ramp, -7.0, -17.1, "z+", 6.6, 2.2, 2.0, steel, trim=(200, 60, 50))

    # Huts on the flanks and fuel tanks near the shelters.
    sym(hut, -14.0, -15.0, along="z", length=8.0, color=(150, 162, 176))
    sym(hut, 15.5, -9.0, along="z", length=7.0, r=2.2, color=(196, 120, 70))
    sym(tank, 6.0, -19.0, along="x", r=1.1, length=4.6)

    crate_mat = B.mat("supply_crate", (70, 110, 90), grime=0.15)
    def supply(x, z, flip, stack=1):
        for k in range(stack):
            B.box((x, 0.55 + k * 1.1, z), (1.1, 1.1, 1.1), crate_mat, bevel=0.03, name="supply")
    sym(supply, -3.5, -21.0, stack=2)
    sym(supply, -2.3, -21.2)
    sym(supply, 9.0, -12.0)
    sym(supply, 6.0, 2.0, stack=2)
    sym(supply, -17.5, -6.0, stack=2)
    sym(supply, 12.0, -21.5)
    sym(barrier, 0.0, -14.0, along="x", length=3.0, color=(176, 180, 186))
    sym(barrier, -11.0, -4.0, along="z", length=2.4, color=(176, 180, 186))
    sym(barrier, 17.5, -19.0, along="z", length=2.4, color=(176, 180, 186))
    sym(barrier, 16.0, -24.0, along="x", length=2.4, color=(176, 180, 186))
    sym(barrier, -16.5, -24.0, along="x", length=2.4, color=(176, 180, 186))
    drift = B.mat("snow_drift", (240, 244, 250))
    def snow_drift(x, z, flip):
        B.prism((x, 0, z), [(-1.2, 0), (1.2, 0), (0.6, 0.55), (-0.5, 0.65)], 3.0, drift, axis="x")
    sym(snow_drift, -17.0, -30.6)
    sym(snow_drift, 9.0, -30.6)
    sym(lamp, -20.0, -22.0, h=5.0, face=(1, 0))
    sym(lamp, 20.0, -10.0, h=5.0, face=(-1, 0))
    sym(lamp, -20.0, 6.0, h=5.0, face=(1, 0))

    # Beyond the walls: snowfield, pine forest and mountains.
    field = B.mat("snowfield", (226, 232, 240))
    B.box((0, -0.14, 0), (600, 0.2, 600), field, collide=False, back=True)
    rnd = random.Random(7)
    for _ in range(80):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(38, 85)
        pine(B, math.cos(a) * d * 0.8, math.sin(a) * d, h=rnd.uniform(6, 12))
    for k in range(10):
        a = k / 10 * 2 * math.pi + 0.3
        mountain(B, math.cos(a) * 180, math.sin(a) * 190, rnd.uniform(50, 75), rnd.uniform(45, 80), (110, 124, 146), (240, 244, 250))
    sky = ((96, 150, 214), (226, 238, 250))
    sun = dict(elev=32, azim=40, color=(255, 246, 232), strength=3.0, sky=(0.55, 0.65, 0.85), sky_strength=0.7)
    ffa = ((-18, -27), (18, 27), (18.5, -15), (-18.5, 15), (0, -20), (0, 20), (10, -4), (-10, 4))
    return X, Z, sky, sun, ffa


MAPS = {"dockyard": ("Dockyard", build_dockyard), "frost": ("Frost Outpost", build_frost)}


# ---------------------------------------------------------------- finishing: join, bake, export

def drop_hidden_faces(bm, X, Z):
    """Faces nobody can see waste lightmap space: undersides on the ground, and the outsides of the outer walls."""
    kill = []
    for f in bm.faces:
        c = f.calc_center_median()
        n = f.normal
        gx, gy, gz = c.x, c.z, -c.y
        if n.z < -0.9 and gy < 0.02:
            kill.append(f)          # underside sitting on the ground
        elif (abs(gx) > X + 0.9 or abs(gz) > Z + 0.9) and gy < 50:
            kill.append(f)          # outside face of an outer wall
    bmesh.ops.delete(bm, geom=kill, context="FACES")


def shade_backdrop(ob):
    """Simple light on the scenery (top brightest), stored as vertex colours, matching the weapons' look."""
    me = ob.data
    attr = me.color_attributes.new("Shade", "FLOAT_COLOR", "CORNER")
    for poly in me.polygons:
        n = poly.normal
        gx, gy, gz = n.x, n.z, -n.y
        s = gx * gx * (0.93 if gx > 0 else 0.8) + gy * gy * (1.0 if gy > 0 else 0.6) + gz * gz * (0.86 if gz > 0 else 0.74)
        for li in poly.loop_indices:
            attr.data[li].color = (s, s, s, 1.0)


def join(collection, name):
    obs = [o for o in collection.objects if o.type == "MESH"]
    bpy.ops.object.select_all(action="DESELECT")
    for o in obs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = name
    return ob


def setup_light(scene, sun_cfg):
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.use_denoising = False
    scene.cycles.samples = BAKE_SAMPLES
    scene.cycles.max_bounces = 3
    world = bpy.data.worlds.new("sky")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes["Background"]
    bg.inputs[0].default_value = (*sun_cfg["sky"], 1.0)
    bg.inputs[1].default_value = sun_cfg["sky_strength"]
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    scene.collection.objects.link(sun)
    sun.data.energy = sun_cfg["strength"]
    sun.data.color = lin(sun_cfg["color"])[:3]
    sun.data.angle = math.radians(2.5)
    # a sun at elevation e and compass azimuth a (in game terms: 0 = shining toward +z)
    sun.rotation_euler = (math.radians(90 - sun_cfg["elev"]), 0, math.radians(sun_cfg["azim"]))



# ---------------------------------------------------------------- clipping check

def _poly_area(pts):
    a = 0.0
    for i in range(len(pts)):
        x1, y1 = pts[i]; x2, y2 = pts[(i + 1) % len(pts)]
        a += x1 * y2 - x2 * y1
    return a / 2


def _clip(subject, clipper):
    """Sutherland-Hodgman: the part of convex polygon subject inside convex polygon clipper (both counter-clockwise)."""
    out = subject
    for i in range(len(clipper)):
        if not out:
            break
        ax, ay = clipper[i]; bx, by = clipper[(i + 1) % len(clipper)]
        def inside(p):
            return (bx - ax) * (p[1] - ay) - (by - ay) * (p[0] - ax) >= -1e-9
        def cross(p, q):
            dx1, dy1 = q[0] - p[0], q[1] - p[1]
            dx2, dy2 = bx - ax, by - ay
            den = dx1 * dy2 - dy1 * dx2
            if abs(den) < 1e-12:
                return p
            t = ((ax - p[0]) * dy2 - (ay - p[1]) * dx2) / den
            return (p[0] + dx1 * t, p[1] + dy1 * t)
        inp, out = out, []
        for j in range(len(inp)):
            p, q = inp[j], inp[(j + 1) % len(inp)]
            if inside(q):
                if not inside(p):
                    out.append(cross(p, q))
                out.append(q)
            elif inside(p):
                out.append(cross(p, q))
    return out


def check_clipping(B, X, Z, tol=0.02):
    """Finds texture clipping in the map: faces of different pieces lying in (nearly) the same plane, facing the same
    way and overlapping (they flicker, "z-fighting"), and pieces poking through each other's surfaces."""
    import re
    from mathutils.bvhtree import BVHTree
    def base(name):
        return re.sub(r"\.\d+$", "", name)
    pieces = []
    for coll in (B.play, B.back):
        for ob in coll.objects:
            if ob.type != "MESH":
                continue
            me = ob.data
            mw = ob.matrix_world
            verts = [mw @ v.co for v in me.vertices]
            faces = []
            label = "play" if coll == B.play else "backdrop"
            for poly in me.polygons:
                pts = [verts[i] for i in poly.vertices]
                n = (mw.to_3x3() @ poly.normal).normalized()
                c = sum(pts, Vector()) / len(pts)
                gx, gy, gz = c.x, c.z, -c.y
                if label == "play":   # faces nobody sees (the same ones drop_hidden_faces removes) don't count
                    if n.z < -0.9 and gy < 0.02:
                        continue
                    if abs(gx) > X - 0.005 and n.x * gx > 0.9 * abs(gx) or abs(gz) > Z - 0.005 and -n.y * gz > 0.9 * abs(gz):
                        continue      # at or beyond a wall, facing into it
                elif n.z < -0.9 and gy < 0.5:
                    continue
                faces.append((n, n.dot(pts[0]), pts))
            lo = Vector((min(v.x for v in verts), min(v.y for v in verts), min(v.z for v in verts)))
            hi = Vector((max(v.x for v in verts), max(v.y for v in verts), max(v.z for v in verts)))
            mat = me.materials[0].name if me.materials else "?"
            bm = bmesh.new(); bm.from_mesh(me); bm.transform(mw)
            pieces.append(dict(name=f"{base(ob.name)}[{mat}]", lo=lo, hi=hi, faces=faces, bvh=BVHTree.FromBMesh(bm), label=label))
            if not faces:
                pieces.pop()
            bm.free()
    flicker, poke = {}, {}
    for i in range(len(pieces)):
        a = pieces[i]
        for j in range(i + 1, len(pieces)):
            b = pieces[j]
            if any(a["lo"][k] > b["hi"][k] + tol or b["lo"][k] > a["hi"][k] + tol for k in range(3)):
                continue
            # 1. coplanar faces facing the same way that overlap
            for (na, da, pa) in a["faces"]:
                ax = max(range(3), key=lambda k: abs(na[k]))
                u, v = [k for k in range(3) if k != ax]
                for (nb, db, pb) in b["faces"]:
                    if na.dot(nb) < 0.999 or abs(da - db) > tol:
                        continue
                    A = [(p[u], p[v]) for p in pa]; Bp = [(p[u], p[v]) for p in pb]
                    if _poly_area(A) < 0: A.reverse()
                    if _poly_area(Bp) < 0: Bp.reverse()
                    inter = _clip(A, Bp)
                    area = abs(_poly_area(inter)) if len(inter) >= 3 else 0
                    if area > 2e-4:
                        key = tuple(sorted((a["name"], b["name"])))
                        c = sum(pa, Vector()) / len(pa)
                        old = flicker.get(key)
                        gap = abs(da - db)
                        if not old or gap < old[0]:
                            flicker[key] = (gap, area, (round(c.x, 2), round(c.z, 2), round(-c.y, 2)), a["label"])
            # 2. pieces poking through each other
            hits = a["bvh"].overlap(b["bvh"])
            if hits:
                key = tuple(sorted((a["name"], b["name"])))
                c = (a["lo"] + a["hi"]) / 2
                poke[key] = (len(hits), (round(c.x, 2), round(c.z, 2), round(-c.y, 2)))
    print(f"--- flickering surfaces (same plane within {tol} m, facing the same way): {len(flicker)} pairs")
    for k, (gap, area, c, label) in sorted(flicker.items(), key=lambda kv: kv[1][0]):
        print(f"  gap {gap * 1000:5.1f} mm  area {area:6.3f} m2  at {c}  {label}: {k[0]}  /  {k[1]}")
    print(f"--- pieces poking through each other: {len(poke)} pairs")
    for k, (n, c) in sorted(poke.items(), key=lambda kv: -kv[1][0]):
        print(f"  {n:4d} crossings at {c}: {k[0]}  /  {k[1]}")
    return flicker, poke


def write_txt(key, title, X, Z, sky, ffa, B):
    """What the game needs to play the map: name, size, sky, spawns, collision boxes and ramps."""
    with open(os.path.join(OUT, key + ".txt"), "w") as f:
        f.write(f"name {title}\nsize {X} {Z}\n")
        f.write("sky {} {} {} {} {} {}\n".format(*sky[0], *sky[1]))
        for (x, z) in team_spawns(Z):
            f.write(f"spawn 0 {x:.2f} {-z:.2f} 0\n")
            f.write(f"spawn 1 {-x:.2f} {z:.2f} 3.14159\n")
        for (x, z) in ffa:
            f.write(f"ffa {x} {z}\n")
        for mn, mx in B.colliders:
            f.write("box " + " ".join(f"{v:.3f}" for v in (*mn, *mx)) + "\n")
        for mn, mx, d in B.ramps:
            f.write("ramp " + " ".join(f"{v:.3f}" for v in (*mn, *mx)) + f" {d}\n")


def build(key):
    global CURRENT
    title, fn = MAPS[key]
    B = MapBuilder()
    CURRENT = B
    X, Z, sky, sun_cfg, ffa = fn(B)
    if os.environ.get("MAPS_CHECK"):   # look for texture clipping (no bake)
        check_clipping(B, X, Z)
        return
    if os.environ.get("MAPS_TXT_ONLY"):   # quick layout check: just the collision and spawns, no bake
        write_txt(key, title, X, Z, sky, ffa, B)
        print(f"[{key}] layout only: {len(B.colliders)} boxes, {len(B.ramps)} ramps", flush=True)
        return
    setup_light(B.scene, sun_cfg)

    # Playable area: one mesh, hidden faces dropped, lightmap UVs, then bake.
    play = join(B.play, key)
    bm = bmesh.new()
    bm.from_mesh(play.data)
    drop_hidden_faces(bm, X, Z)
    bm.to_mesh(play.data)
    bm.free()
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.0015)
    bpy.ops.object.mode_set(mode="OBJECT")
    img = bpy.data.images.new(key + "_light", LIGHTMAP_SIZE, LIGHTMAP_SIZE)
    for m in play.data.materials:
        node = m.node_tree.nodes.new("ShaderNodeTexImage")
        node.image = img
        m.node_tree.nodes.active = node
    B.scene.render.bake.margin = 6
    B.back.hide_render = True  # the scenery stays out of the bake (it would only shade the edges of the yard)
    bpy.ops.object.select_all(action="DESELECT")
    play.select_set(True)
    bpy.context.view_layer.objects.active = play
    print(f"[{key}] baking {len(play.data.polygons)} faces ...", flush=True)
    bpy.ops.object.bake(type="DIFFUSE", pass_filter={"DIRECT", "INDIRECT", "COLOR"})
    img.filepath_raw = os.path.join(OUT, key + "_light.png")
    img.file_format = "PNG"
    img.save()

    # The exported mesh only carries geometry and the lightmap UVs; the game puts the lightmap on it.
    plain = bpy.data.materials.new(key + "_lightmapped")
    play.data.materials.clear()
    play.data.materials.append(plain)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, key + ".glb"), export_format="GLB", use_selection=True,
                              export_yup=True, export_apply=True, export_colors=False, export_materials="EXPORT")

    B.back.hide_render = False
    back = join(B.back, key + "_backdrop")
    shade_backdrop(back)
    bpy.ops.object.select_all(action="DESELECT")
    back.select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, key + "_backdrop.glb"), export_format="GLB", use_selection=True,
                              export_yup=True, export_apply=True, export_colors=True, export_materials="EXPORT")

    write_txt(key, title, X, Z, sky, ffa, B)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(BLEND_DIR, key + ".blend"))
    print(f"[{key}] done: {len(B.colliders)} collision boxes, {len(B.ramps)} ramps", flush=True)


wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(MAPS)
for key in wanted:
    build(key)
