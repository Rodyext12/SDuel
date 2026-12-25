# Paints every weapon skin in Blender and bakes it to a texture the game loads.
#
#   blender -b --python tools/blender/make_skins.py
#
# Writes assets/skins/<skin_name>.png (one per skin in the catalog) and assets/skins/wear.png, and saves the
# node setups to assets/blender/skins.blend so they can be opened and tweaked by hand.
#
# Each skin is a node material: noise, Voronoi, wave and gradient textures run through colour ramps. It is
# baked (Cycles, "Emit") onto the same UV layout the weapon models use (see make_weapons.py: u along the
# weapon, v from top to bottom), so the PNG drops straight onto the model.
#
# The alpha channel is a glow mask: 255 = normal paint, lower = glowing (the game draws those pixels at full
# brightness and pulses them). How fancy a skin is depends on its rarity:
#   Common     clean, detailed patterns (camo, stripes, rust), fine grain, no glow
#   Rare       richer layered designs with a glossy sheen
#   Epic       glowing accents
#   Legendary  more glow, and the game adds a moving shimmer
#
# wear.png is a scratch and chip mask: the more worn a skin is, the more of it shows as bare metal.

import math
import os

import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "assets", "skins")
os.makedirs(OUT, exist_ok=True)

# Texture sizes and the real proportions of the painted area (length / height), so patterns aren't stretched.
SIZES = {"sniper": (1024, 384, 0.86 / 0.26), "knife": (1024, 256, 0.286 / 0.06)}


def lin(c):
    """sRGB 0-255 colour -> linear 0-1 (node colours are linear; the bake writes sRGB again)."""
    def ch(v):
        v /= 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return (ch(c[0]), ch(c[1]), ch(c[2]), 1.0)


class Nodes:
    """A small helper for building node trees in code. Inputs can be numbers, colours or node outputs."""

    def __init__(self, mat):
        self.nt = mat.node_tree
        self.nt.nodes.clear()

    def new(self, kind, **props):
        n = self.nt.nodes.new(kind)
        for k, v in props.items():
            setattr(n, k, v)
        return n

    def put(self, sock, value):
        if hasattr(value, "is_output"):
            self.nt.links.new(value, sock)
        elif isinstance(value, tuple) and sock.type == "RGBA":
            sock.default_value = lin(value)
        else:
            sock.default_value = value

    def math(self, op, a, b=0.0, c=0.0, clamp=False):
        n = self.new("ShaderNodeMath", operation=op, use_clamp=clamp)
        self.put(n.inputs[0], a)
        self.put(n.inputs[1], b)
        self.put(n.inputs[2], c)
        return n.outputs[0]

    def add(self, a, b): return self.math("ADD", a, b)
    def sub(self, a, b): return self.math("SUBTRACT", a, b)
    def mul(self, a, b): return self.math("MULTIPLY", a, b)
    def mx(self, a, b): return self.math("MAXIMUM", a, b)
    def mn(self, a, b): return self.math("MINIMUM", a, b)

    def vec(self, x, y, z=0.0):
        n = self.new("ShaderNodeCombineXYZ")
        self.put(n.inputs[0], x)
        self.put(n.inputs[1], y)
        self.put(n.inputs[2], z)
        return n.outputs[0]

    def xyz(self, v):
        n = self.new("ShaderNodeSeparateXYZ")
        self.put(n.inputs[0], v)
        return n.outputs[0], n.outputs[1], n.outputs[2]

    def noise(self, v, scale, detail=2.0, rough=0.5, distort=0.0):
        n = self.new("ShaderNodeTexNoise")
        self.put(n.inputs["Vector"], v)
        n.inputs["Scale"].default_value = scale
        n.inputs["Detail"].default_value = detail
        n.inputs["Roughness"].default_value = rough
        n.inputs["Distortion"].default_value = distort
        return n.outputs["Fac"]

    def voronoi(self, v, scale, feature="F1", rand=1.0, out="Distance"):
        n = self.new("ShaderNodeTexVoronoi", feature=feature)
        self.put(n.inputs["Vector"], v)
        n.inputs["Scale"].default_value = scale
        n.inputs["Randomness"].default_value = rand
        return n.outputs[out]

    def wave(self, v, scale, kind="BANDS", direction="X", profile="SIN", distort=0.0, detail=0.0):
        n = self.new("ShaderNodeTexWave", wave_type=kind, wave_profile=profile)
        if kind == "BANDS":
            n.bands_direction = direction
        else:
            n.rings_direction = direction
        self.put(n.inputs["Vector"], v)
        n.inputs["Scale"].default_value = scale
        n.inputs["Distortion"].default_value = distort
        n.inputs["Detail"].default_value = detail
        return n.outputs["Fac"]

    def ramp(self, fac, stops, constant=True):
        """Colour ramp. stops: [(position, colour 0-255)]."""
        n = self.new("ShaderNodeValToRGB")
        n.color_ramp.interpolation = "CONSTANT" if constant else "LINEAR"
        els = n.color_ramp.elements
        while len(els) < len(stops):
            els.new(0.5)
        for e, (pos, col) in zip(els, stops):
            e.position = pos
            e.color = lin(col)
        self.put(n.inputs[0], fac)
        return n.outputs[0]

    def step(self, x, lo, hi):
        """0 below lo, 1 above hi, smooth in between (a soft-edged threshold)."""
        n = self.new("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP")
        self.put(n.inputs["Value"], x)
        n.inputs["From Min"].default_value = lo
        n.inputs["From Max"].default_value = hi
        return n.outputs["Result"]

    def mix(self, fac, a, b, blend="MIX"):
        n = self.new("ShaderNodeMix", data_type="RGBA", blend_type=blend)
        n.clamp_result = True
        self.put(n.inputs[0], fac)
        self.put(n.inputs[6], a)
        self.put(n.inputs[7], b)
        return n.outputs[2]

    def scale(self, col, f):
        n = self.new("ShaderNodeVectorMath", operation="SCALE")
        self.put(n.inputs[0], col)
        self.put(n.inputs["Scale"], f)
        return n.outputs[0]

    def vadd(self, a, b):
        n = self.new("ShaderNodeVectorMath", operation="ADD")
        self.put(n.inputs[0], a)
        self.put(n.inputs[1], b)
        return n.outputs[0]

    def vmul(self, a, b):
        n = self.new("ShaderNodeVectorMath", operation="MULTIPLY")
        self.put(n.inputs[0], a)
        self.put(n.inputs[1], b)
        return n.outputs[0]


# --- Shared touches ---

def grain(n, P, col, amount=0.06, scale=90.0):
    """Fine paint grain, so flat colours don't look like plastic."""
    g = n.noise(P, scale, detail=1.0)
    return n.scale(col, n.add(1.0 - amount, n.mul(g, amount * 2)))


def sheen(n, P, A, col, strength=0.18):
    """A soft diagonal gloss band baked in (Rare and up): reads as a polished finish."""
    x, y, _ = n.xyz(P)
    d = n.math("ABSOLUTE", n.sub(n.add(n.mul(x, 1.0 / A), n.mul(y, 0.35)), 0.42))
    band = n.mul(n.sub(1.0, n.step(d, 0.0, 0.12)), 0.5)
    thin = n.sub(1.0, n.step(n.math("ABSOLUTE", n.sub(n.add(n.mul(x, 1.0 / A), n.mul(y, 0.35)), 0.62)), 0.0, 0.03))
    # brighten in proportion to the paint (an added grey would wash dark skins out), plus a faint thin streak
    lit = n.scale(col, n.add(1.0, n.mul(n.add(band, n.mul(thin, 0.6)), strength * 4.0)))
    return n.mix(n.mul(thin, strength * 0.25), lit, (255, 255, 255), "SCREEN")


def outline_bands(n, t, width):
    """1 near the edges of the integer steps of t (thin dividing lines between stripes)."""
    f = n.math("FRACT", t)
    return n.sub(1.0, n.step(n.mn(f, n.sub(1.0, f)), width * 0.6, width))


# --- The skins. Each returns (colour, glow) built from P = (u * aspect, v): x along the weapon, y from 0 at the
# top to 1 at the bottom. ---

def desert_viper(n, P, A):  # Common: three-tone desert camo
    warp = n.vadd(P, n.scale(n.vec(n.noise(P, 3.0), n.noise(n.vadd(P, (5, 0, 0)), 3.0)), 0.25))
    big = n.noise(n.vmul(warp, (0.9, 1.4, 1.0)), 1.4, detail=1.5)
    small = n.noise(n.vadd(warp, (11, 3, 0)), 3.2, detail=1.0)
    col = n.ramp(big, [(0, (198, 170, 118)), (0.53, (150, 118, 74))])
    col = n.mix(n.step(small, 0.6, 0.61), col, (96, 70, 42))
    col = n.mix(n.step(n.noise(n.vadd(warp, (2, 9, 0)), 5.5), 0.66, 0.67), col, (226, 204, 160))
    return grain(n, P, col), 0.0


def arctic_frost(n, P, A):  # Common: splinter snow camo
    warp = n.vadd(P, n.scale(n.vec(n.noise(P, 4.0), 0.0), 0.2))
    cells = n.voronoi(n.vmul(warp, (0.55, 1.6, 1.0)), 3.2, out="Color")
    x, _, _ = n.xyz(cells)
    col = n.ramp(x, [(0, (236, 242, 248)), (0.48, (168, 196, 224)), (0.78, (104, 124, 146)), (0.93, (60, 74, 92))])
    speck = n.step(n.noise(P, 40.0, detail=0.0), 0.7, 0.71)
    col = n.mix(n.mul(speck, 0.5), col, (255, 255, 255))
    return grain(n, P, col, 0.04), 0.0


def jungle_patrol(n, P, A):  # Common: tiger-stripe jungle camo
    warp = n.vadd(n.vmul(P, (0.35, 1.0, 1.0)), n.scale(n.vec(0.0, n.noise(n.vmul(P, (0.6, 1.0, 1.0)), 2.0, detail=3.0)), 0.6))
    stripes = n.wave(warp, 3.0, direction="Y", distort=3.0, detail=3.0)
    breakup = n.noise(n.vadd(P, (7, 1, 0)), 2.6, detail=2.0)
    stroke = n.mul(n.step(stripes, 0.62, 0.64), n.step(breakup, 0.42, 0.44))
    col = n.ramp(n.noise(P, 1.2), [(0, (78, 106, 62)), (0.55, (104, 118, 68))])
    col = n.mix(stroke, col, (30, 42, 26))
    blot = n.step(n.noise(n.vadd(P, (4, 4, 0)), 2.5), 0.62, 0.63)
    col = n.mix(n.mul(blot, 0.85), col, (50, 66, 38))
    return grain(n, P, col), 0.0


def traffic_cone(n, P, A):  # Common: hazard stripes with dark dividers and road grime
    x, y, _ = n.xyz(P)
    t = n.mul(n.add(x, n.mul(y, 0.9)), 1.25)
    col = n.mix(n.step(n.math("FRACT", t), 0.5, 0.505), (250, 118, 26), (244, 244, 240))
    col = n.mix(outline_bands(n, n.mul(t, 2.0), 0.05), col, (36, 36, 38))
    grime = n.step(n.noise(P, 6.0, detail=6.0, rough=0.7), 0.58, 0.75)
    col = n.mix(n.mul(grime, 0.45), col, (90, 70, 50), "MULTIPLY")
    return grain(n, P, col), 0.0


def rust_bucket(n, P, A):  # Common (knife): rusted steel with pitting
    r = n.noise(P, 3.0, detail=8.0, rough=0.68)
    col = n.ramp(r, [(0, (64, 38, 24)), (0.4, (132, 66, 32)), (0.55, (186, 98, 44)), (0.7, (128, 120, 112))], constant=False)
    pits = n.sub(1.0, n.step(n.voronoi(P, 26.0), 0.0, 0.12))
    col = n.mix(n.mul(pits, 0.6), col, (40, 22, 14))
    return grain(n, P, col, 0.08), 0.0


def urban_grey(n, P, A):  # Common (knife): digital city camo
    q = n.vmul(P, (14.0, 14.0, 1.0))
    qs = n.vec(*[n.math("FLOOR", c) for c in n.xyz(q)][:2])
    v = n.noise(n.vmul(qs, (1 / 14.0, 1 / 14.0, 1.0)), 2.4, detail=0.0)
    col = n.ramp(v, [(0, (156, 160, 166)), (0.45, (118, 122, 128)), (0.55, (82, 86, 92)), (0.64, (52, 54, 58))])
    return grain(n, P, col, 0.04), 0.0


def crimson_weave(n, P, A):  # Rare: red carbon-fibre weave with a gloss band
    a = n.wave(P, 13.0, direction="X", profile="TRI")
    b = n.wave(P, 13.0, direction="Y", profile="TRI")
    chk = n.new("ShaderNodeTexChecker")
    n.put(chk.inputs["Vector"], P)
    chk.inputs["Scale"].default_value = 4.15
    w = n.mix(chk.outputs["Fac"], a, b)
    x, _, _ = n.xyz(w)
    col = n.mix(n.math("POWER", x, 2.2), (12, 10, 12), (196, 26, 40))
    col = n.mix(n.mul(n.step(n.noise(P, 1.2), 0.45, 0.7), 0.35), col, (255, 70, 80), "SCREEN")
    return sheen(n, P, A, col), 0.0


def neon_rider(n, P, A):  # Rare: night paint with neon racing stripes
    x, y, _ = n.xyz(P)
    line = lambda c, w: n.sub(1.0, n.step(n.math("ABSOLUTE", n.sub(y, c)), w * 0.7, w))
    grid = n.mx(outline_bands(n, n.mul(x, 7.0), 0.04), outline_bands(n, n.mul(y, 7.0), 0.04))
    col = n.mix(n.mul(grid, 0.35), (18, 18, 38), (40, 40, 90))
    chev = n.sub(1.0, n.step(n.math("ABSOLUTE", n.sub(n.math("FRACT", n.add(n.mul(x, 2.2), n.math("ABSOLUTE", n.sub(y, 0.5)))), 0.5)), 0.04, 0.06))
    col = n.mix(chev, col, (255, 40, 160))
    col = n.mix(n.mx(line(0.36, 0.035), line(0.62, 0.035)), col, (0, 255, 205))
    col = n.mix(line(0.49, 0.012), col, (240, 255, 255))
    return sheen(n, P, A, col, 0.05), 0.0


def ocean_tide(n, P, A):  # Rare: layered waves and foam
    x, y, _ = n.xyz(P)
    t = n.add(y, n.add(n.mul(n.math("SINE", n.mul(x, 5.0)), 0.05), n.mul(n.math("SINE", n.add(n.mul(x, 13.0), 1.3)), 0.025)))
    t = n.add(t, n.mul(n.noise(P, 4.0), 0.08))
    f = n.math("FRACT", n.mul(t, 4.0))
    col = n.ramp(f, [(0, (12, 52, 124)), (0.55, (24, 104, 196)), (0.85, (110, 214, 250))], constant=False)
    foam = n.sub(1.0, n.step(f, 0.0, 0.06))
    col = n.mix(foam, col, (236, 252, 255))
    return sheen(n, P, A, col, 0.15), 0.0


def candy_cane(n, P, A):  # Rare (knife): glossy twisted candy stripes
    x, y, _ = n.xyz(P)
    t = n.mul(n.sub(x, n.mul(y, 1.3)), 1.6)
    f = n.math("FRACT", t)
    col = n.mix(n.step(f, 0.5, 0.52), (244, 242, 240), (214, 26, 40))
    col = n.mix(n.mul(n.sub(1.0, n.step(n.math("ABSOLUTE", n.sub(f, 0.5)), 0.0, 0.04)), 0.6), col, (255, 150, 170))
    gloss = n.sub(1.0, n.step(n.math("ABSOLUTE", n.sub(y, 0.24)), 0.02, 0.09))
    col = n.mix(n.mul(gloss, 0.55), col, (255, 255, 255), "SCREEN")
    return sheen(n, P, A, col, 0.1), 0.0


def toxic_drip(n, P, A):  # Rare (knife): black with green slime running down from the spine
    x, y, _ = n.xyz(P)
    length = n.add(0.18, n.mul(n.math("POWER", n.noise(n.vec(n.mul(x, 1.0), 0.0), 2.2, detail=0.0), 3.0), 1.6))
    drip = n.sub(1.0, n.step(n.sub(y, length), -0.02, 0.0))
    blob = n.sub(1.0, n.step(n.voronoi(n.vmul(P, (1.0, 1.0, 1.0)), 9.0), 0.08, 0.1))
    blob = n.mul(blob, n.step(n.noise(P, 3.0), 0.55, 0.56))
    slime = n.mx(drip, blob)
    edge = n.mul(slime, n.sub(1.0, n.step(n.sub(length, y), 0.0, 0.06)))
    col = n.mix(slime, (26, 26, 30), (104, 236, 36))
    col = n.mix(edge, col, (200, 255, 120))
    col = n.mix(n.mul(n.step(n.noise(P, 30.0), 0.62, 0.64), 0.5), col, (60, 60, 66))
    return sheen(n, P, A, col, 0.05), 0.0


def midnight_lotus(n, P, A):  # Epic: purple night with glowing petal outlines and stars
    x, y, _ = n.xyz(P)
    col = n.mix(n.add(n.mul(x, 1.0 / A), n.mul(n.noise(P, 2.0), 0.3)), (44, 10, 78), (14, 4, 34))
    petals = n.voronoi(n.vmul(P, (1.0, 1.0, 1.0)), 3.0, feature="DISTANCE_TO_EDGE")
    edge = n.sub(1.0, n.step(petals, 0.015, 0.04))
    inner = n.sub(1.0, n.step(petals, 0.04, 0.22))
    col = n.mix(n.mul(inner, 0.35), col, (140, 40, 150))
    col = n.mix(edge, col, (255, 120, 210))
    stars = n.sub(1.0, n.step(n.voronoi(P, 22.0), 0.0, 0.05))
    stars = n.mul(stars, n.step(n.noise(P, 9.0), 0.55, 0.56))
    col = n.mix(stars, col, (255, 255, 255))
    return sheen(n, P, A, col, 0.05), n.mx(n.mul(edge, 0.9), stars)


def solar_flare(n, P, A):  # Epic: sun-hot fade with glowing flame tongues
    x, y, _ = n.xyz(P)
    u = n.mul(x, 1.0 / A)
    # classic hot-rod flames: tongues licking back from the front, wavy and tapering
    tongue = n.mul(n.add(n.math("SINE", n.add(n.mul(y, 21.0), n.mul(x, 1.5))), 1.0), 0.5)
    reach = n.add(n.mul(n.sub(1.0, n.mul(n.math("ABSOLUTE", n.sub(y, 0.5)), 1.6)), 0.55), n.mul(tongue, 0.3))
    reach = n.add(reach, n.mul(n.noise(P, 2.5), 0.12))
    f = n.sub(reach, u)  # > 0 inside the flames
    col = n.ramp(n.add(n.mul(y, 0.3), n.mul(n.noise(P, 1.5), 0.4)), [(0, (60, 10, 14)), (0.5, (28, 6, 10))], constant=False)
    col = n.mix(n.step(f, 0.0, 0.01), col, (200, 30, 16))
    col = n.mix(n.step(f, 0.04, 0.05), col, (255, 120, 20))
    col = n.mix(n.step(f, 0.1, 0.11), col, (255, 206, 44))
    col = n.mix(n.step(f, 0.3, 0.33), col, (255, 248, 200))
    return sheen(n, P, A, grain(n, P, col, 0.03), 0.1), n.mul(n.step(f, 0.14, 0.33), 0.9)


def glacier_edge(n, P, A):  # Epic (knife): ice with glowing cracks
    x, y, _ = n.xyz(P)
    warp = n.vadd(P, n.scale(n.vec(n.noise(P, 5.0), n.noise(n.vadd(P, (3, 3, 0)), 5.0)), 0.12))
    cracks = n.voronoi(n.vmul(warp, (0.7, 1.4, 1.0)), 4.0, feature="DISTANCE_TO_EDGE")
    crack = n.sub(1.0, n.step(cracks, 0.01, 0.03))
    col = n.ramp(n.add(n.mul(y, 0.6), n.mul(n.noise(P, 3.0), 0.5)), [(0, (236, 248, 255)), (0.45, (150, 216, 250)),
                                                                     (0.8, (72, 150, 220))], constant=False)
    frost = n.step(n.noise(P, 25.0, detail=3.0), 0.6, 0.7)
    col = n.mix(n.mul(frost, 0.5), col, (255, 255, 255))
    col = n.mix(crack, col, (120, 255, 255))
    return sheen(n, P, A, col, 0.2), n.mul(crack, 0.95)


def void_walker(n, P, A):  # Legendary: nebula black with a glowing hex-grid and stars
    x, y, _ = n.xyz(P)
    neb = n.noise(P, 1.6, detail=6.0, rough=0.6)
    col = n.ramp(neb, [(0, (6, 6, 10)), (0.5, (20, 8, 40)), (0.7, (70, 24, 130))], constant=False)
    s = 5.0
    lines = []
    for ang in (0.0, 60.0, 120.0):  # three line sets at 60 degrees make a triangle/hex lattice
        a = math.radians(ang)
        t = n.mul(n.add(n.mul(x, math.cos(a)), n.mul(y, math.sin(a))), s)
        lines.append(outline_bands(n, t, 0.05))
    grid = n.mx(n.mx(lines[0], lines[1]), lines[2])
    fade = n.step(n.noise(P, 1.3), 0.35, 0.6)
    grid = n.mul(grid, fade)
    col = n.mix(grid, col, (170, 80, 255))
    stars = n.mul(n.sub(1.0, n.step(n.voronoi(P, 30.0), 0.0, 0.06)), n.step(n.noise(P, 7.0), 0.5, 0.51))
    col = n.mix(stars, col, (255, 255, 255))
    return sheen(n, P, A, col, 0.04), n.mx(grid, stars)


def golden_crown(n, P, A):  # Legendary: polished gold with engraved filigree
    x, y, _ = n.xyz(P)
    brushed = n.noise(n.vmul(P, (0.08, 3.0, 1.0)), 30.0, detail=2.0)
    col = n.ramp(n.add(n.mul(y, 0.5), n.mul(brushed, 0.5)), [(0, (255, 236, 160)), (0.35, (246, 192, 58)),
                                                             (0.7, (196, 132, 28)), (1.0, (130, 82, 14))], constant=False)
    # scrollwork: rings around a row of centres, warped into swirls, only between the trim lines
    ctr = n.voronoi(n.vadd(P, (0.0, 0.5 / 2.2, 0.0)), 2.2, rand=0.0, out="Distance")  # regular grid of centres
    medal = n.sub(1.0, n.step(ctr, 0.3, 0.32))
    swirl = n.mx(n.mul(n.math("FRACT", n.mul(ctr, 9.0)), medal),
                 n.mul(n.mx(outline_bands(n, n.mul(n.add(x, y), 2.2), 0.05), outline_bands(n, n.mul(n.sub(x, y), 2.2), 0.05)),
                       n.sub(1.0, medal)))
    trim = n.mx(n.sub(1.0, n.step(n.math("ABSOLUTE", n.sub(y, 0.12)), 0.006, 0.012)),
                n.sub(1.0, n.step(n.math("ABSOLUTE", n.sub(y, 0.88)), 0.006, 0.012)))
    inside = n.mul(n.step(y, 0.14, 0.15), n.sub(1.0, n.step(y, 0.85, 0.86)))
    engr = n.mx(n.mul(n.mx(n.mul(n.sub(1.0, n.step(n.math("ABSOLUTE", n.sub(swirl, 0.5)), 0.08, 0.14)), medal),
                           n.mul(swirl, n.sub(1.0, medal))), inside), trim)
    col = n.mix(n.mul(engr, 0.8), col, (120, 72, 12))
    hi = n.mul(n.mul(n.sub(1.0, n.step(n.math("ABSOLUTE", n.sub(swirl, 0.35)), 0.0, 0.05)), medal), inside)
    col = n.mix(n.mul(hi, 0.8), col, (255, 250, 220))
    gems = n.sub(1.0, n.step(ctr, 0.0, 0.06))
    gems = n.mul(gems, inside)
    col = n.mix(gems, col, (240, 30, 60))
    return sheen(n, P, A, col, 0.28), n.mx(n.mul(hi, 0.6), gems)


def dragon_ember(n, P, A):  # Legendary (knife): dragon scales with glowing seams and embers toward the tip
    x, y, _ = n.xyz(P)
    u = n.mul(x, 1.0 / A)
    sc = n.vmul(P, (1.0, 1.5, 1.0))
    dist = n.voronoi(sc, 7.0, rand=0.7)
    edge = n.voronoi(sc, 7.0, feature="DISTANCE_TO_EDGE", rand=0.7)
    scale_col = n.mix(n.step(dist, 0.1, 0.6), (232, 46, 14), (88, 10, 6))
    flame = n.wave(n.vmul(P, (1.0, 0.4, 1.0)), 1.4, direction="X", distort=5.0, detail=2.0)
    heat = n.add(n.mul(u, 0.9), n.mul(flame, 0.3))
    col = n.mix(n.step(heat, 0.55, 1.0), scale_col, (255, 196, 40))
    seam = n.sub(1.0, n.step(edge, 0.01, 0.035))
    col = n.mix(seam, col, (255, 150, 30))
    embers = n.mul(n.sub(1.0, n.step(n.voronoi(P, 24.0), 0.0, 0.07)), n.step(u, 0.4, 0.8))
    col = n.mix(embers, col, (255, 250, 180))
    return sheen(n, P, A, col, 0.14), n.mx(n.mx(n.mul(seam, 0.8), embers), n.mul(n.step(heat, 0.8, 1.05), 0.7))


SKINS = {  # file name -> (weapon, painter). Must match the catalog in src/skins/Skins.hpp.
    "desert_viper": ("sniper", desert_viper), "arctic_frost": ("sniper", arctic_frost),
    "jungle_patrol": ("sniper", jungle_patrol), "traffic_cone": ("sniper", traffic_cone),
    "crimson_weave": ("sniper", crimson_weave), "neon_rider": ("sniper", neon_rider),
    "ocean_tide": ("sniper", ocean_tide), "midnight_lotus": ("sniper", midnight_lotus),
    "solar_flare": ("sniper", solar_flare), "void_walker": ("sniper", void_walker),
    "golden_crown": ("sniper", golden_crown), "rust_bucket": ("knife", rust_bucket),
    "urban_grey": ("knife", urban_grey), "candy_cane": ("knife", candy_cane), "toxic_drip": ("knife", toxic_drip),
    "glacier_edge": ("knife", glacier_edge), "dragon_ember": ("knife", dragon_ember),
}


def wear_mask(n, P, A):
    """Where paint comes off first: long scratches, chips, and more along the top and bottom edges."""
    x, y, _ = n.xyz(P)
    scratch = n.step(n.noise(n.vmul(P, (0.05, 2.5, 1.0)), 18.0, detail=2.0), 0.6, 0.66)
    scratch2 = n.step(n.noise(n.vadd(n.vmul(P, (0.08, 3.5, 1.0)), (9, 0, 0)), 12.0, detail=2.0), 0.62, 0.68)
    chips = n.noise(P, 9.0, detail=6.0, rough=0.7)
    edges = n.mx(n.sub(1.0, n.step(y, 0.0, 0.12)), n.step(y, 0.88, 1.0))
    m = n.mx(n.mx(scratch, scratch2), n.add(n.mul(chips, 0.85), n.mul(edges, 0.25)))
    return n.vec(m, m, m), 0.0


# --- Baking ---

def setup_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.samples = 8  # a few samples smooth the edges of the patterns
    sc.cycles.use_denoising = False  # nothing to denoise in a flat bake (and some Blender builds don't include it)
    sc.render.bake.margin = 0
    bpy.ops.mesh.primitive_plane_add(size=1, location=(0, 0, 0))
    return bpy.context.active_object


def bake(plane, name, painter, w, h, A):
    """Bakes one painter to an RGBA float array (colour, glow)."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    mat.use_fake_user = True  # keep the node setup in skins.blend
    n = Nodes(mat)
    tc = n.new("ShaderNodeTexCoord")
    u, v, _ = n.xyz(tc.outputs["UV"])
    P = n.vec(n.mul(u, A), n.sub(1.0, v))  # x along the weapon, y from the top
    col, glow = painter(n, P, A)
    emit = n.new("ShaderNodeEmission")
    out = n.new("ShaderNodeOutputMaterial")
    n.nt.links.new(emit.outputs[0], out.inputs["Surface"])
    target = n.new("ShaderNodeTexImage")
    plane.data.materials.clear()
    plane.data.materials.append(mat)

    def run(source, colorspace):
        img = bpy.data.images.new(f"{name}_{colorspace}", w, h, alpha=False, float_buffer=True)
        img.colorspace_settings.name = colorspace
        target.image = img
        n.nt.nodes.active = target
        n.put(emit.inputs["Color"], source)
        bpy.ops.object.bake(type="EMIT")
        return np.array(img.pixels[:]).reshape(h, w, 4)

    c = run(col, "Linear Rec.709")
    if not isinstance(glow, float):
        g = run(n.vec(glow, glow, glow), "Non-Color")[:, :, 0]
    else:
        g = np.zeros((h, w))
    return c, g


def save_png(path, rgb_linear, alpha):
    h, w = alpha.shape
    srgb = np.where(rgb_linear <= 0.0031308, rgb_linear * 12.92, 1.055 * np.power(np.clip(rgb_linear, 0, None), 1 / 2.4) - 0.055)
    out = np.dstack([np.clip(srgb[:, :, :3], 0, 1), np.clip(alpha, 0, 1)])
    img = bpy.data.images.new("out", w, h, alpha=True)
    img.alpha_mode = "STRAIGHT"
    img.pixels[:] = out.ravel()
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


plane = setup_scene()
plane.select_set(True)
bpy.context.view_layer.objects.active = plane

for name, (weapon, painter) in SKINS.items():
    w, h, A = SIZES[weapon]
    c, g = bake(plane, name, painter, w, h, A)
    # alpha: 1 = plain paint, down to 0.5 = full glow (never fully transparent, so it still draws without the shader)
    save_png(os.path.join(OUT, name + ".png"), c, 1.0 - 0.5 * np.clip(g, 0, 1))
    print("baked", name, flush=True)

w, h, A = 1024, 384, SIZES["sniper"][2]
c, _ = bake(plane, "wear", wear_mask, w, h, A)
save_png(os.path.join(OUT, "wear.png"), np.power(np.clip(c, 0, 1), 2.2), np.ones((h, w)))  # stored as plain grey values
print("baked wear", flush=True)

bpy.data.objects.remove(plane)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "assets", "blender", "skins.blend"))
