# Checks the weapon models for parts clipping into each other.
#
#   blender -b --python tools/blender/check_clipping.py
#
# For every pair of parts in the same weapon it prints how many triangles cross (one part goes into the other)
# and how many faces lie on top of the other part (closer than 0.4 mm, facing the same way). Crossings are
# normal where one part is seated in another (the barrel in the receiver); they are a problem only if the
# part pokes out where you can see it. Faces lying on top of each other always flicker in the game: that
# count should be 0 (apart from a face or two where two parts share an outline, like the blade and its edge).
import bpy, os, sys, itertools
from mathutils.bvhtree import BVHTree
here = os.path.dirname(os.path.abspath(__file__))
path = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(here, "..", "..", "assets", "blender", "weapons.blend")
bpy.ops.wm.open_mainfile(filepath=path)
dg = bpy.context.evaluated_depsgraph_get()
from mathutils import Matrix
G = lambda x, y, z: (x, -z, y)
# put the moving parts where the game draws them (idle bolt, magazine in)
for o in bpy.data.collections["sniper_mag"].objects: o.data.transform(Matrix.Translation(G(0, -0.085, -0.86)))
for o in bpy.data.collections["sniper_bolt"].objects: o.data.transform(Matrix.Translation(G(0.05, 0.025, -0.78)))
bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get()
groups = {"rifle": ["sniper_body", "sniper_frame", "sniper_scope", "sniper_mag", "sniper_bolt"], "knife": ["knife_blade", "knife_parts"]}
for gname, colls in groups.items():
    obs = [o for c in colls for o in bpy.data.collections[c].objects if o.type == "MESH"]
    trees = {o.name: (BVHTree.FromObject(o, dg), o) for o in obs}
    for (na, (ta, oa)), (nb, (tb, ob)) in itertools.combinations(trees.items(), 2):
        hits = ta.overlap(tb)
        # surfaces lying on each other: face centres of A that are within 0.4 mm of B, facing the same way
        flat = 0
        for p in oa.data.polygons:
            loc, nrm, idx, d = tb.find_nearest(oa.matrix_world @ p.center)
            n = (oa.matrix_world.to_3x3() @ p.normal).normalized()
            if loc is not None and d < 0.0004 and nrm.dot(n) > 0.95: flat += 1
        if hits or flat:
            print(f"{gname:5} {na:16} x {nb:16} crossings {len(hits):5}  on-top faces {flat}")
