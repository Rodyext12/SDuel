"""Checks a map made by make_maps.py (plain Python, no Blender needed):
  - no spawn point is inside or touching a collision box or a ramp
  - nobody in the other half can see a team's spawn points (no spawn killing)
Usage: python3 tools/blender/check_spawns.py assets/maps/dockyard.txt"""
import sys

def load(path):
    m = {"boxes": [], "ramps": [], "spawn": {0: [], 1: []}, "ffa": []}
    for line in open(path):
        p = line.split()
        if not p:
            continue
        if p[0] == "size":
            m["X"], m["Z"] = float(p[1]), float(p[2])
        elif p[0] == "box":
            v = list(map(float, p[1:7])); m["boxes"].append((v[:3], v[3:]))
        elif p[0] == "ramp":
            v = list(map(float, p[1:7])); m["ramps"].append((v[:3], v[3:], int(p[7])))
        elif p[0] == "spawn":
            m["spawn"][int(p[1])].append((float(p[2]), float(p[3])))
        elif p[0] == "ffa":
            m["ffa"].append((float(p[1]), float(p[2])))
    return m

def ramp_h(r, x, z):
    mn, mx, d = r
    t = [(x - mn[0]) / (mx[0] - mn[0]), (mx[0] - x) / (mx[0] - mn[0]),
         (z - mn[2]) / (mx[2] - mn[2]), (mx[2] - z) / (mx[2] - mn[2])][d]
    return mn[1] + max(0.0, min(1.0, t)) * (mx[1] - mn[1])

def blocked(a, b, boxes):
    """Does the segment a-b pass through any box?"""
    for mn, mx in boxes:
        t0, t1 = 0.0, 1.0
        for k in range(3):
            d = b[k] - a[k]
            if abs(d) < 1e-9:
                if a[k] < mn[k] or a[k] > mx[k]:
                    break
                continue
            u0, u1 = (mn[k] - a[k]) / d, (mx[k] - a[k]) / d
            if u0 > u1:
                u0, u1 = u1, u0
            t0, t1 = max(t0, u0), min(t1, u1)
            if t0 > t1:
                break
        else:
            return True
    return False

JUMP = 1.25   # how high a jump gets you (7.2^2 / (2 * 20) = 1.3 m, with a little margin)


def reachable_tops(m):
    """Which boxes can a player get on top of: by jumping from the ground, from a ramp, or from a box next to it."""
    boxes = m["boxes"]
    def near(a, b, gap=0.7):
        return a[0][0] - gap < b[1][0] and b[0][0] - gap < a[1][0] and a[0][2] - gap < b[1][2] and b[0][2] - gap < a[1][2]
    ok = set(i for i, b in enumerate(boxes) if b[1][1] <= JUMP)
    for i, b in enumerate(boxes):   # ramps: the box at a ramp's high end (or anything a jump above it)
        for mn, mx, _ in m["ramps"]:
            if near(b, (mn, mx), 0.5) and b[1][1] <= mx[1] + JUMP:
                ok.add(i)
    grew = True
    while grew:
        grew = False
        for i, b in enumerate(boxes):
            if i not in ok and any(near(b, boxes[k]) and b[1][1] <= boxes[k][1][1] + JUMP for k in ok):
                ok.add(i); grew = True
    return ok


def stand_height(m, x, z):
    """How high you'd stand at (x, z), or None if that spot is inside something you can't get on top of."""
    h = 0.0
    for i, (mn, mx) in enumerate(m["boxes"]):
        if mn[0] - 0.3 < x < mx[0] + 0.3 and mn[2] - 0.3 < z < mx[2] + 0.3 and mn[1] < 1.8 + h:
            if i not in m["tops"]:
                return None
            h = max(h, mx[1])
    for r in m["ramps"]:
        mn, mx, _ = r
        if mn[0] <= x <= mx[0] and mn[2] <= z <= mx[2]:
            h = max(h, ramp_h(r, x, z))
    return h


def main(path):
    m = load(path)
    m["tops"] = reachable_tops(m)
    X, Z = m["X"], m["Z"]
    bad = 0
    for name, pts in (("blue", m["spawn"][0]), ("red", m["spawn"][1]), ("ffa", m["ffa"])):
        for (x, z) in pts:
            hit = [b for b in m["boxes"] if b[0][1] < 1.8 and b[0][0] - 0.45 < x < b[1][0] + 0.45 and b[0][2] - 0.45 < z < b[1][2] + 0.45]
            hit += [r for r in m["ramps"] if r[0][0] - 0.45 < x < r[1][0] + 0.45 and r[0][2] - 0.45 < z < r[1][2] + 0.45]
            if hit or abs(x) > X - 0.5 or abs(z) > Z - 0.5:
                print(f"  BLOCKED {name} spawn at ({x}, {z})"); bad += 1
    # Watchers: every reachable spot in front of the blue shelter (z > front), standing or on top of things.
    front = -Z + 9.0
    seen = 0
    watchers = 0
    zz = front
    while zz < Z - 0.5:
        xx = -X + 0.5
        while xx < X - 0.5:
            h = stand_height(m, xx, zz)
            if h is not None:
                watchers += 1
                eye = (xx, h + 1.6, zz)
                for (sx, sz) in m["spawn"][0]:
                    for th in (1.0, 1.65):   # body and head
                        if not blocked(eye, (sx, th, sz), m["boxes"]):
                            seen += 1
                            if seen <= 8:
                                print(f"  spawn ({sx}, {sz}) seen from ({xx:.1f}, {h:.2f}, {zz:.1f})")
                            break
            xx += 0.5
        zz += 0.5
    print(f"{path}: {len(m['boxes'])} boxes, {len(m['ramps'])} ramps, {bad} blocked spawns, "
          f"spawn seen {seen} times from {watchers} spots")
    return bad == 0 and seen == 0

if __name__ == "__main__":
    ok = all([main(p) for p in sys.argv[1:]])
    sys.exit(0 if ok else 1)
