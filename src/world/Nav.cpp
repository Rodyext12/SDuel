// Bot navigation: a grid of every place a player can stand, and paths across it.

#include "Nav.hpp"

#include "../core/Utils.hpp"
#include "World.hpp"

#include <queue>

// The grid: 0.5 m cells over the match area. Each cell holds the heights you can stand at there ("layers"):
// usually just the ground, but under a platform there's the ground and the platform's top.

// --- The grid ---
static const float CELL     = 0.5f;
static const float CLEAR_R  = 0.45f;   // a player's radius (0.4) plus a little room
static const float HEADROOM = 1.75f;
static const float STEP     = 0.5f;    // walk up this without jumping (matches the movement code)
// kai: if the bots start jumping onto roofs, this is why.
static const float JUMP_UP  = 1.15f;   // the highest ledge a bot will jump onto
static const float DROP     = 3.2f;    // the furthest a bot will drop off a ledge

static int   gridW = 0, gridH = 0;
static float originX = 0, originZ = 0;
static std::vector<int>   cellFirst;   // layers of cell c are layerH[cellFirst[c] .. cellFirst[c + 1])
static std::vector<float> layerH;
static std::vector<int>   layerCell;
static std::vector<char>  reachable;   // can you get here from the ground (by walking, ramps, jumps and drops)?

static void FloodReachable();

bool NavReady() { return !layerH.empty(); }

static Vector3 NodePos(int n) {
    const int c = layerCell[n];
    return {originX + (c % gridW + 0.5f) * CELL, layerH[n], originZ + (c / gridW + 0.5f) * CELL};
}

static bool CircleTouchesBox(float x, float z, float r, const BoundingBox& b) {
    const float cx = Clamp(x, b.min.x, b.max.x), cz = Clamp(z, b.min.z, b.max.z);
    return (x - cx) * (x - cx) + (z - cz) * (z - cz) < r * r;
}

// Can a player stand with their feet at height h here, with room for their body?
static bool Standable(float x, float z, float h) {
    if (fabsf(x) > arenaX - CLEAR_R || fabsf(z) > arenaZ - CLEAR_R) return false;
    for (const Box& w : walls) {
        if (w.bb.min.y >= h + HEADROOM || w.bb.max.y <= h + 0.05f) continue;
        if (CircleTouchesBox(x, z, CLEAR_R, w.bb)) return false;
    }
    for (const Ramp& r : ramps) {
        if (r.bb.min.y >= h + HEADROOM || h >= r.bb.max.y - 0.05f) continue;
        if (!CircleTouchesBox(x, z, CLEAR_R, r.bb)) continue;
        const float cx = Clamp(x, r.bb.min.x, r.bb.max.x), cz = Clamp(z, r.bb.min.z, r.bb.max.z);
        if (h < RampHeight(r, cx, cz) - STEP) return false;   // inside the ramp, or against its high side
    }
    return true;
}

// --- Building it ---
void BuildNav() {
    originX = -arenaX; originZ = -arenaZ;
    gridW = (int)ceilf(2 * arenaX / CELL);
    gridH = (int)ceilf(2 * arenaZ / CELL);
    cellFirst.assign(gridW * gridH + 1, 0);
    layerH.clear(); layerCell.clear();
    std::vector<float> cand;
    for (int c = 0; c < gridW * gridH; c++) {
        cellFirst[c] = (int)layerH.size();
        const float x = originX + (c % gridW + 0.5f) * CELL, z = originZ + (c / gridW + 0.5f) * CELL;
        cand.assign(1, 0.f);   // the ground, the tops of things, and ramps
        for (const Box& w : walls)
            if (x > w.bb.min.x - 0.2f && x < w.bb.max.x + 0.2f && z > w.bb.min.z - 0.2f && z < w.bb.max.z + 0.2f && w.bb.max.y < 6.f)
                cand.push_back(w.bb.max.y);
        for (const Ramp& r : ramps)
            if (x >= r.bb.min.x && x <= r.bb.max.x && z >= r.bb.min.z && z <= r.bb.max.z) cand.push_back(RampHeight(r, x, z));
        std::sort(cand.begin(), cand.end());
        float last = -100.f;
        for (float h : cand) {
            if (h - last < 0.08f) continue;
            if (Standable(x, z, h)) { layerH.push_back(h); layerCell.push_back(c); last = h; }
        }
    }
    cellFirst[gridW * gridH] = (int)layerH.size();

    FloodReachable();
}

// --- Finding a way ---
static int CellAt(float x, float z) {
    const int cx = (int)floorf((x - originX) / CELL), cz = (int)floorf((z - originZ) / CELL);
    if (cx < 0 || cz < 0 || cx >= gridW || cz >= gridH) return -1;
    return cz * gridW + cx;
}

// The layer nearest to p: close by, and preferably at or just below the height of p's feet.
static int NearestNode(Vector3 p) {
    const int cx0 = (int)floorf((p.x - originX) / CELL), cz0 = (int)floorf((p.z - originZ) / CELL);
    int best = -1; float bestScore = 1e9f;
    for (int r = 0; r <= 8 && best < 0; r++) {
        for (int dz = -r; dz <= r; dz++) {
            for (int dx = -r; dx <= r; dx++) {
                if (std::max(abs(dx), abs(dz)) != r) continue;   // just the ring
                const int cx = cx0 + dx, cz = cz0 + dz;
                if (cx < 0 || cz < 0 || cx >= gridW || cz >= gridH) continue;
                const int c = cz * gridW + cx;
                for (int n = cellFirst[c]; n < cellFirst[c + 1]; n++) {
                    const Vector3 q = NodePos(n);
                    float dh = layerH[n] - p.y;
                    if (dh > 0.6f) dh *= 3.f;   // above our feet: probably the top of something we're next to
                    const float s = (q.x - p.x) * (q.x - p.x) + (q.z - p.z) * (q.z - p.z) + dh * dh * 4.f;
                    if (s < bestScore) { bestScore = s; best = n; }
                }
            }
        }
    }
    return best;
}

Vector3 NavSnap(Vector3 p) {
    const int n = NavReady() ? NearestNode(p) : -1;
    return n >= 0 ? NodePos(n) : p;
}

// Is there a layer in cell c near enough to heights lo..hi to squeeze past (stops paths cutting corners)?
static bool CellHasNear(int c, float lo, float hi) {
    for (int n = cellFirst[c]; n < cellFirst[c + 1]; n++)
        if (layerH[n] >= lo - 0.3f && layerH[n] <= hi + 0.3f) return true;
    return false;
}

// Walking straight from a to b without jumping or dropping: every cell along the way has a layer that
// carries on smoothly from the last.
static bool Walkable(Vector3 a, Vector3 b) {
    const float dx = b.x - a.x, dz = b.z - a.z, len = sqrtf(dx * dx + dz * dz);
    const int steps = std::max(1, (int)(len / 0.2f));
    float cur = a.y;
    for (int i = 1; i <= steps; i++) {
        const float t = i / (float)steps;
        const int c = CellAt(a.x + dx * t, a.z + dz * t);
        if (c < 0) return false;
        float best = 1e9f, bestH = 0;
        for (int n = cellFirst[c]; n < cellFirst[c + 1]; n++) {
            const float d = fabsf(layerH[n] - cur);
            if (d < best) { best = d; bestH = layerH[n]; }
        }
        if (best > 0.45f) return false;
        cur = bestH;
    }
    return fabsf(cur - b.y) < 0.3f;
}

// Every layer you can move to from layer n in one step, with what it costs.
template <class F> static void ForEachStep(int n, F&& visit) {
    static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DZ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
    const int c = layerCell[n], cx = c % gridW, cz = c / gridW;
    const float h = layerH[n];
    for (int k = 0; k < 8; k++) {
        const int nx = cx + DX[k], nz = cz + DZ[k];
        if (nx < 0 || nz < 0 || nx >= gridW || nz >= gridH) continue;
        const int nc = nz * gridW + nx;
        const bool diag = k >= 4;
        for (int m = cellFirst[nc]; m < cellFirst[nc + 1]; m++) {
            const float dh = layerH[m] - h;
            if (dh > JUMP_UP || dh < -DROP) continue;
            if (diag) {
                const float lo = std::min(h, layerH[m]), hi = std::max(h, layerH[m]);
                if (!CellHasNear(cz * gridW + nx, lo, hi) || !CellHasNear(nz * gridW + cx, lo, hi)) continue;
            }
            float cost = (diag ? 1.414f : 1.f) * CELL;
            if (dh > STEP) cost += 3.f;            // jumping up: only when it saves a lot of walking
            else if (dh < -STEP) cost += 0.4f;     // dropping off a ledge
            visit(m, cost);
        }
    }
}

// Flood out from everywhere on the ground to find the places you can actually get to.
static void FloodReachable() {
    reachable.assign(layerH.size(), 0);
    std::vector<int> todo;
    for (size_t n = 0; n < layerH.size(); n++)
        if (layerH[n] < 0.05f) { reachable[n] = 1; todo.push_back((int)n); }
    while (!todo.empty()) {
        const int n = todo.back();
        todo.pop_back();
        ForEachStep(n, [&](int m, float) { if (!reachable[m]) { reachable[m] = 1; todo.push_back(m); } });
    }
}

// mira: it's A*. no I'm not explaining A* again. look it up.
bool FindPath(Vector3 from, Vector3 to, NavPath& out) {
    out.points.clear(); out.jump.clear();
    if (!NavReady()) return false;
    const int start = NearestNode(from), goal = NearestNode(to);
    if (start < 0 || goal < 0) return false;

    static std::vector<float> g;
    static std::vector<int>   parent, seen;
    static int stamp = 0;
    const size_t N = layerH.size();
    if (g.size() != N) { g.assign(N, 0); parent.assign(N, -1); seen.assign(N, 0); stamp = 0; }
    if (++stamp == 0x7fffffff) { std::fill(seen.begin(), seen.end(), 0); stamp = 1; }

    const Vector3 gp = NodePos(goal);
    auto heur = [&](int n) {
        const Vector3 p = NodePos(n);
        const float ax = fabsf(p.x - gp.x), az = fabsf(p.z - gp.z);
        return std::max(ax, az) + 0.414f * std::min(ax, az);
    };
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    g[start] = 0; parent[start] = -1; seen[start] = stamp;
    open.push({heur(start), start});
    bool found = false;
    int expanded = 0;
    while (!open.empty()) {
        const auto [f, n] = open.top();
        open.pop();
        if (f - heur(n) > g[n] + 1e-3f) continue;   // stale entry
        if (n == goal) { found = true; break; }
        if (++expanded > 60000) break;
        ForEachStep(n, [&](int m, float cost) {
            const float ng = g[n] + cost;
            if (seen[m] == stamp && ng >= g[m]) return;
            seen[m] = stamp; g[m] = ng; parent[m] = n;
            open.push({ng + heur(m), m});
        });
    }
    if (!found) return false;

    std::vector<int> nodes;
    for (int n = goal; n >= 0; n = parent[n]) nodes.push_back(n);
    std::reverse(nodes.begin(), nodes.end());
    std::vector<Vector3> raw;
    std::vector<char> rawJump;
    for (size_t i = 0; i < nodes.size(); i++) {
        raw.push_back(NodePos(nodes[i]));
        rawJump.push_back(i > 0 && layerH[nodes[i]] - layerH[nodes[i - 1]] > STEP);
    }
    // Straighten it: skip ahead to the furthest point we can walk to in a straight line.
    size_t i = 0;
    out.points.push_back(raw[0]); out.jump.push_back(0);
    while (i + 1 < raw.size()) {
        size_t j = std::min(raw.size() - 1, i + 16);
        for (; j > i + 1; j--) {
            bool jumpInside = false;
            for (size_t k = i + 1; k <= j; k++) jumpInside |= rawJump[k] != 0;
            if (!jumpInside && fabsf(raw[j].y - raw[i].y) < 3.f && Walkable(raw[i], raw[j])) break;
        }
        out.points.push_back(raw[j]); out.jump.push_back(rawJump[j]);
        i = j;
    }
    out.length = 0;
    for (size_t k = 1; k < out.points.size(); k++) out.length += Vector3Distance(out.points[k - 1], out.points[k]);
    return true;
}

Vector3 NavRandomPoint(float x0, float z0, float x1, float z1, float minH) {
    std::vector<int> pick;
    for (size_t n = 0; n < layerH.size(); n++) {
        if (!reachable[n] || (minH >= 0 && layerH[n] < minH)) continue;
        const Vector3 p = NodePos((int)n);
        if (p.x >= std::min(x0, x1) && p.x <= std::max(x0, x1) && p.z >= std::min(z0, z1) && p.z <= std::max(z0, z1)) pick.push_back((int)n);
    }
    if (pick.empty()) return NavSnap({(x0 + x1) / 2, 0, (z0 + z1) / 2});
    return NodePos(pick[irand(0, (int)pick.size() - 1)]);
}
