#include "World.hpp"
#include "../core/Utils.hpp"

// Every texture is generated in code when a map loads, so there are no image files to ship.
// A map theme is really just a palette that gets fed into these generators.

struct Theme { Color wall, dark, hazA, hazB, floor, crate, trim, lamp, skyTop, skyBottom; };

static const Theme THEMES[] = {
    // 0: Sunset Yard - sandstone panels, teal crates, amber hazard stripes, dusk sky
    {{216, 186, 146, 255}, {156, 84, 62, 255}, {240, 180, 50, 255}, {44, 44, 50, 255}, {136, 138, 146, 255},
     {48, 140, 142, 255}, {72, 76, 86, 255}, {255, 236, 180, 255}, {92, 96, 170, 255}, {255, 176, 120, 255}},
    // 1: Frost Port - steel-blue panels, rust crates, red/white hazard stripes, pale winter sky
    {{196, 206, 222, 255}, {52, 74, 116, 255}, {220, 66, 58, 255}, {238, 238, 242, 255}, {160, 164, 172, 255},
     {178, 74, 52, 255}, {92, 98, 112, 255}, {220, 240, 255, 255}, {96, 150, 220, 255}, {220, 236, 250, 255}},
    // 2: Lobby - clean white panels with mint accents
    {{232, 234, 238, 255}, {56, 150, 132, 255}, {70, 180, 160, 255}, {240, 242, 244, 255}, {200, 204, 212, 255},
     {120, 132, 156, 255}, {120, 126, 140, 255}, {255, 250, 230, 255}, {150, 190, 230, 255}, {235, 242, 250, 255}},
};

struct MatInfo { Texture2D tex{}; float tw = 1, th = 1; bool topAnchor = false; };

static MatInfo mats[MAT_COUNT];

static int curTheme = -1;

Color skyTop{150, 190, 230, 255}, skyBottom{235, 242, 250, 255};

static Texture2D FinishTexture(Image img) {
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&t);
    SetTextureFilter(t, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    return t;
}

// Wall panels (each 1 m wide, 2 m tall) with seams, a soft top-to-bottom gradient and corner rivets.
static Texture2D PanelTexture(Color c, uint32_t seed) {
    const int W = 128, H = 128;
    Image img = GenImageColor(W, H, c);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const int px = x % 64;
            float f = 1.04f - 0.08f * (y / (float)H);
            f *= 0.985f + 0.03f * hashf(seed, x / 3, y / 3);
            if (px < 2 || y < 2) f = 0.62f;
            else if (px < 3 || y < 3) f = 1.12f;
            ImageDrawPixel(&img, x, y, Shade(c, f));
        }
    for (int px0 = 0; px0 < W; px0 += 64)
        for (int k = 0; k < 4; k++) {
            const int rx = px0 + (k % 2 ? 56 : 6), ry = k / 2 ? 120 : 6;
            ImageDrawRectangle(&img, rx, ry, 3, 3, Shade(c, 0.7f));
            ImageDrawPixel(&img, rx, ry, Shade(c, 1.2f));
        }
    return FinishTexture(img);
}

// Concrete slab (2 m) with seams and speckles.
static Texture2D SlabTexture(Color c, uint32_t seed) {
    const int S = 128;
    Image img = GenImageColor(S, S, c);
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            float f = 0.96f + 0.06f * hashf(seed, x / 8, y / 8) + 0.05f * (hashf(seed + 3, x, y) - 0.5f);
            if (x < 2 || y < 2) f = 0.72f;
            ImageDrawPixel(&img, x, y, Shade(c, f));
        }
    return FinishTexture(img);
}

// Shipping-crate side: vertical corrugation, top and bottom rails, door bars.
static Texture2D ContainerTexture(Color c) {
    const int W = 128, H = 256;
    Image img = GenImageColor(W, H, c);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const int ph = x % 16;
            float f = ph < 8 ? 0.86f + ph * 0.03f : 1.1f - (ph - 8) * 0.03f;
            if (y < 12 || y > H - 13) f = 0.7f;
            if (x < 2) f = 0.6f;
            ImageDrawPixel(&img, x, y, Shade(c, f));
        }
    for (const int bx : {44, 84}) ImageDrawRectangle(&img, bx, 20, 3, H - 40, Shade(c, 0.55f));
    return FinishTexture(img);
}

// Diagonal hazard stripes.
static Texture2D HazardTexture(Color a, Color b) {
    const int S = 64;
    Image img = GenImageColor(S, S, a);
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++)
            if (((x + y) / 16) % 2) ImageDrawPixel(&img, x, y, b);
    return FinishTexture(img);
}

void SetTheme(int t) {
    if (t == curTheme) return;
    for (auto& m : mats) if (m.tex.id) UnloadTexture(m.tex);
    const Theme& th = THEMES[t];
    mats[MAT_WALL] = {PanelTexture(th.wall, 11), 2.f, 2.f, false};
    mats[MAT_DARK] = {PanelTexture(th.dark, 12), 2.f, 2.f, false};
    mats[MAT_BAND] = {HazardTexture(th.hazA, th.hazB), 0.8f, 0.8f, false};
    mats[MAT_FLOOR] = {SlabTexture(th.floor, 14), 2.f, 2.f, false};
    mats[MAT_LOCKER] = {ContainerTexture(th.crate), 1.2f, 2.4f, true};
    mats[MAT_TRIM] = {FinishTexture(GenImageColor(4, 4, th.trim)), 1.f, 1.f, false};
    mats[MAT_LAMP] = {FinishTexture(GenImageColor(4, 4, th.lamp)), 1.f, 1.f, false};
    skyTop = th.skyTop;
    skyBottom = th.skyBottom;
    curTheme = t;
}

// Box with per-face shading (fake sunlight) and world-aligned tiling.
void DrawTexBox(const BoundingBox& b, int mat) {
    const MatInfo& m = mats[mat];
    const float x0 = b.min.x, y0 = b.min.y, z0 = b.min.z, x1 = b.max.x, y1 = b.max.y, z1 = b.max.z, tw = m.tw;
    auto V = [&](float y) { return m.topAnchor ? (y1 - y) / m.th : -y / m.th; };
    auto L = [](float f) { const unsigned char v = (unsigned char)(255 * f); rlColor4ub(v, v, v, 255); };
    auto P = [](float u, float v, float x, float y, float z) { rlTexCoord2f(u, v); rlVertex3f(x, y, z); };
    rlSetTexture(m.tex.id);
    rlBegin(RL_QUADS);
    L(0.86f);  // +z
    P(x0 / tw, V(y0), x0, y0, z1); P(x1 / tw, V(y0), x1, y0, z1); P(x1 / tw, V(y1), x1, y1, z1); P(x0 / tw, V(y1), x0, y1, z1);
    L(0.74f);  // -z
    P(-x1 / tw, V(y0), x1, y0, z0); P(-x0 / tw, V(y0), x0, y0, z0); P(-x0 / tw, V(y1), x0, y1, z0); P(-x1 / tw, V(y1), x1, y1, z0);
    L(0.93f);  // +x
    P(-z1 / tw, V(y0), x1, y0, z1); P(-z0 / tw, V(y0), x1, y0, z0); P(-z0 / tw, V(y1), x1, y1, z0); P(-z1 / tw, V(y1), x1, y1, z1);
    L(0.8f);   // -x
    P(z0 / tw, V(y0), x0, y0, z0); P(z1 / tw, V(y0), x0, y0, z1); P(z1 / tw, V(y1), x0, y1, z1); P(z0 / tw, V(y1), x0, y1, z0);
    L(1.f);    // top
    P(x0 / tw, z0 / tw, x0, y1, z0); P(x0 / tw, z1 / tw, x0, y1, z1); P(x1 / tw, z1 / tw, x1, y1, z1); P(x1 / tw, z0 / tw, x1, y1, z0);
    L(0.55f);  // bottom
    P(x0 / tw, z0 / tw, x0, y0, z0); P(x1 / tw, z0 / tw, x1, y0, z0); P(x1 / tw, z1 / tw, x1, y0, z1); P(x0 / tw, z1 / tw, x0, y0, z1);
    rlEnd();
    rlSetTexture(0);
}

void DrawFloor(float hx, float hz) {
    const MatInfo& m = mats[MAT_FLOOR];
    const float tw = m.tw;
    rlSetTexture(m.tex.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255, 255, 255, 255);
    rlTexCoord2f(-hx / tw, -hz / tw); rlVertex3f(-hx, 0, -hz);
    rlTexCoord2f(-hx / tw, hz / tw); rlVertex3f(-hx, 0, hz);
    rlTexCoord2f(hx / tw, hz / tw); rlVertex3f(hx, 0, hz);
    rlTexCoord2f(hx / tw, -hz / tw); rlVertex3f(hx, 0, -hz);
    rlEnd();
    rlSetTexture(0);
}

// Untextured cube with the same per-face shading, used for weapons and characters.
void DrawCubeS(Vector3 p, float w, float h, float l, Color c) {
    const float x0 = p.x - w / 2, x1 = p.x + w / 2, y0 = p.y - h / 2, y1 = p.y + h / 2, z0 = p.z - l / 2, z1 = p.z + l / 2;
    auto C = [&](float f) {
        rlColor4ub((unsigned char)Clamp(c.r * f, 0, 255), (unsigned char)Clamp(c.g * f, 0, 255), (unsigned char)Clamp(c.b * f, 0, 255), c.a);
    };
    rlBegin(RL_QUADS);
    C(0.86f); rlVertex3f(x0, y0, z1); rlVertex3f(x1, y0, z1); rlVertex3f(x1, y1, z1); rlVertex3f(x0, y1, z1);
    C(0.74f); rlVertex3f(x1, y0, z0); rlVertex3f(x0, y0, z0); rlVertex3f(x0, y1, z0); rlVertex3f(x1, y1, z0);
    C(0.93f); rlVertex3f(x1, y0, z1); rlVertex3f(x1, y0, z0); rlVertex3f(x1, y1, z0); rlVertex3f(x1, y1, z1);
    C(0.8f);  rlVertex3f(x0, y0, z0); rlVertex3f(x0, y0, z1); rlVertex3f(x0, y1, z1); rlVertex3f(x0, y1, z0);
    C(1.f);   rlVertex3f(x0, y1, z0); rlVertex3f(x0, y1, z1); rlVertex3f(x1, y1, z1); rlVertex3f(x1, y1, z0);
    C(0.6f);  rlVertex3f(x0, y0, z0); rlVertex3f(x1, y0, z0); rlVertex3f(x1, y0, z1); rlVertex3f(x0, y0, z1);
    rlEnd();
}

std::vector<Box> walls;   // solid

std::vector<Box> decor;   // visual only

void AddBox(Vector3 c, Vector3 size, int mat) {
    walls.push_back({{{c.x - size.x / 2, c.y - size.y / 2, c.z - size.z / 2}, {c.x + size.x / 2, c.y + size.y / 2, c.z + size.z / 2}}, mat});
}

static void AddMirrored(Vector3 c, Vector3 size, int mat) {
    AddBox(c, size, mat);
    if (c.z != 0) AddBox({-c.x, c.y, -c.z}, size, mat);
    else if (c.x != 0) AddBox({-c.x, c.y, c.z}, size, mat);
}

void AddDecor(Vector3 mn, Vector3 mx, int mat) { decor.push_back({{mn, mx}, mat}); }

// Trim on the inside of the outer walls: a darker strip along the floor and a thin hazard stripe higher up.
void WallTrim(float X, float Z) {
    const float e = 0.04f;
    const float ys[2][2] = {{0.f, 0.9f}, {1.9f, 2.15f}};
    const int mt[2] = {MAT_DARK, MAT_BAND};
    for (int k = 0; k < 2; k++) {
        AddDecor({-X, ys[k][0], Z - e}, {X, ys[k][1], Z}, mt[k]);
        AddDecor({-X, ys[k][0], -Z}, {X, ys[k][1], -Z + e}, mt[k]);
        AddDecor({X - e, ys[k][0], -Z}, {X, ys[k][1], Z}, mt[k]);
        AddDecor({-X, ys[k][0], -Z}, {-X + e, ys[k][1], Z}, mt[k]);
    }
}

void BuildArena(int theme) {
    SetTheme(theme);
    walls.clear();
    decor.clear();
    const float X = ARENA_X, Z = ARENA_Z, H = 8.f;
    AddBox({0, H / 2, Z + 0.5f}, {X * 2 + 2, H, 1}, MAT_WALL);
    AddBox({0, H / 2, -Z - 0.5f}, {X * 2 + 2, H, 1}, MAT_WALL);
    AddBox({X + 0.5f, H / 2, 0}, {1, H, Z * 2}, MAT_WALL);
    AddBox({-X - 0.5f, H / 2, 0}, {1, H, Z * 2}, MAT_WALL);
    WallTrim(X, Z);
    AddBox({0, 1.75f, 0}, {5, 3.5f, 3}, MAT_DARK);                 // center block
    AddMirrored({8, 1.2f, 0}, {1.f, 2.4f, 6}, MAT_LOCKER);         // locker rows
    AddMirrored({5, 0.5f, 7}, {2.5f, 1.f, 1.2f}, MAT_BAND);        // low benches
    AddMirrored({-5, 0.5f, 7}, {2.5f, 1.f, 1.2f}, MAT_BAND);
    AddMirrored({0, 1, 10.5f}, {6, 2, 1}, MAT_WALL);                // half walls
    AddMirrored({11, 3.5f, 12}, {1.6f, 7, 1.6f}, MAT_DARK);         // pillars
    AddMirrored({-11, 3.5f, 12}, {1.6f, 7, 1.6f}, MAT_DARK);
    AddMirrored({4.5f, 3.5f, 15}, {1.6f, 7, 1.6f}, MAT_WALL);
    AddMirrored({-4.5f, 3.5f, 15}, {1.6f, 7, 1.6f}, MAT_WALL);
    AddMirrored({0, 0.5f, 18}, {3, 1, 1}, MAT_BAND);                // spawn cover
    AddMirrored({14.5f, 1.2f, 7}, {1, 2.4f, 6}, MAT_LOCKER);        // lockers along the side walls
    AddMirrored({-14.5f, 1.2f, 7}, {1, 2.4f, 6}, MAT_LOCKER);
    // Caps along the top of the walls, and a light pole in each corner.
    AddDecor({-X, H - 0.3f, Z - 0.3f}, {X, H, Z}, MAT_TRIM);
    AddDecor({-X, H - 0.3f, -Z}, {X, H, -Z + 0.3f}, MAT_TRIM);
    AddDecor({X - 0.3f, H - 0.3f, -Z}, {X, H, Z}, MAT_TRIM);
    AddDecor({-X, H - 0.3f, -Z}, {-X + 0.3f, H, Z}, MAT_TRIM);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2) {
            const float px = sx * (X - 1.2f), pz = sz * (Z - 1.2f);
            AddDecor({px - 0.12f, 0, pz - 0.12f}, {px + 0.12f, 6.6f, pz + 0.12f}, MAT_TRIM);
            const float ix = px - sx * 1.1f;
            AddDecor({std::min(px, ix) - 0.1f, 6.4f, pz - 0.25f}, {std::max(px, ix) + 0.1f, 6.65f, pz + 0.25f}, MAT_TRIM);
            AddDecor({ix - 0.35f, 6.25f, pz - 0.2f}, {ix + 0.35f, 6.4f, pz + 0.2f}, MAT_LAMP);
        }
}

std::vector<Pad> pads;

void BuildLobby() {
    SetTheme(2);
    walls.clear();
    decor.clear();
    const float R = LOBBY_R;
    AddBox({0, 3, R + 0.5f}, {R * 2 + 2, 6, 1}, MAT_WALL);
    AddBox({0, 3, -R - 0.5f}, {R * 2 + 2, 6, 1}, MAT_WALL);
    AddBox({R + 0.5f, 3, 0}, {1, 6, R * 2}, MAT_WALL);
    AddBox({-R - 0.5f, 3, 0}, {1, 6, R * 2}, MAT_WALL);
    WallTrim(R, R);
    AddDecor({-R, 5.7f, R - 0.3f}, {R, 6.f, R}, MAT_TRIM);
    AddDecor({-R, 5.7f, -R}, {R, 6.f, -R + 0.3f}, MAT_TRIM);
    pads.clear();
    struct P { const char* l; int n; bool f; Color c; } defs[] = {
        {"1V1", 1, false, {80, 190, 255, 255}}, {"2V2", 2, false, {80, 220, 130, 255}},
        {"3V3", 3, false, {250, 200, 60, 255}}, {"4V4", 4, false, {255, 140, 60, 255}},
        {"12V12", 12, false, {240, 70, 90, 255}}, {"FFA", 6, true, {180, 100, 255, 255}}, {"RANGE", 0, false, {240, 240, 245, 255}}};
    // One row of duel pads in front of where you spawn, each with a sign on the wall behind it.
    for (int i = 0; i < 7; i++) {
        float x = -9.f + i * 3.f;
        pads.push_back({{x, 0, 6.5f}, defs[i].l, defs[i].n, defs[i].f, defs[i].c});
        AddDecor({x - 1.3f, 2.2f, R - 0.2f}, {x + 1.3f, 3.7f, R - 0.04f}, MAT_DARK);
    }
}

// How far a ray gets before it hits a wall (1e9 if it never does). Doesn't look at players.
float RayWalls(Ray r, float maxDist) {
    float best = 1e9f;
    for (auto& w : walls) {
        const RayCollision c = GetRayCollisionBox(r, w.bb);
        if (c.hit && c.distance < best && c.distance <= maxDist) best = c.distance;
    }
    return best;
}
