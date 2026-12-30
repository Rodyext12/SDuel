// The match maps made in Blender: loading them and drawing the current one.

#include "Maps.hpp"

#include "../core/Utils.hpp"

#include <cmath>
#include <fstream>
#include <sstream>

// --- The map list ---
static std::vector<GameMap> maps;
static int current = -1;

// In the order they're played (the match moves to the next one each round).
static const char* MAP_KEYS[] = {"dockyard", "frost"};

// --- Loading ---
static std::string FindMapsFolder() {
    const std::string tries[] = {"assets/maps/", std::string(GetApplicationDirectory()) + "assets/maps/"};
    for (const std::string& dir : tries)
        if (DirectoryExists(dir.c_str())) return dir;
    return "";
}

// kai: colour space stuff. if the maps look washed out, start here.
static unsigned char ToSrgb(unsigned char v) {
    const float c = v / 255.f;
    const float s = c <= 0.0031308f ? c * 12.92f : 1.055f * powf(c, 1 / 2.4f) - 0.055f;
    return (unsigned char)(s * 255.f + 0.5f);
}

static bool LoadOne(const std::string& dir, const std::string& key, GameMap& m) {
    std::ifstream f(dir + key + ".txt");
    if (!f) return false;
    m.key = key;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::string what;
        in >> what;
        if (what == "name") { std::getline(in >> std::ws, m.name); }
        else if (what == "size") { in >> m.halfX >> m.halfZ; }
        else if (what == "sky") {
            int c[6];
            for (int& v : c) in >> v;
            m.skyTop = {(unsigned char)c[0], (unsigned char)c[1], (unsigned char)c[2], 255};
            m.skyBottom = {(unsigned char)c[3], (unsigned char)c[4], (unsigned char)c[5], 255};
        } else if (what == "spawn") {
            int team; float x, z, yaw;
            if (in >> team >> x >> z >> yaw && team >= 0 && team < 2) m.spawns[team].push_back({{x, 0, z}, yaw});
        } else if (what == "ffa") {
            float x, z;
            if (in >> x >> z) m.ffaSpawns.push_back({x, 0, z});
        } else if (what == "box") {
            BoundingBox b;
            if (in >> b.min.x >> b.min.y >> b.min.z >> b.max.x >> b.max.y >> b.max.z) m.boxes.push_back(b);
        } else if (what == "ramp") {   // box corners, then which way it climbs (0..3: +x, -x, +z, -z)
            Ramp r;
            if (in >> r.bb.min.x >> r.bb.min.y >> r.bb.min.z >> r.bb.max.x >> r.bb.max.y >> r.bb.max.z >> r.dir && r.dir >= 0 && r.dir < 4)
                m.ramps.push_back(r);
        }
    }
    if (m.boxes.empty() || m.spawns[0].empty() || m.spawns[1].empty()) return false;

    m.model = LoadModel((dir + key + ".glb").c_str());
    m.light = LoadTexture((dir + key + "_light.png").c_str());
    if (m.model.meshCount == 0 || m.light.id == 0) return false;
    GenTextureMipmaps(&m.light);
    SetTextureFilter(m.light, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(m.light, TEXTURE_WRAP_CLAMP);
    for (int i = 0; i < m.model.materialCount; i++) {   // the lightmap already holds the colours and the light
        m.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = m.light;
        m.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    }
    m.backdrop = LoadModel((dir + key + "_backdrop.glb").c_str());
    for (int i = 0; i < m.backdrop.materialCount; i++) {  // glTF colours are linear; the game draws in sRGB
        Color& c = m.backdrop.materials[i].maps[MATERIAL_MAP_DIFFUSE].color;
        c = {ToSrgb(c.r), ToSrgb(c.g), ToSrgb(c.b), 255};
    }
    if (m.name.empty()) m.name = key;
    return true;
}

int LoadMaps() {
    const std::string dir = FindMapsFolder();
    if (dir.empty()) {
        TraceLog(LOG_WARNING, "Map files not found (assets/maps); using the built-in test arenas.");
        return 0;
    }
    for (const char* key : MAP_KEYS) {
        GameMap m;
        if (LoadOne(dir, key, m)) maps.push_back(m);
        else TraceLog(LOG_WARNING, "Map '%s' is missing or incomplete in %s", key, dir.c_str());
    }
    return (int)maps.size();
}

void UnloadMaps() {
    for (GameMap& m : maps) {
        for (int i = 0; i < m.model.materialCount; i++) m.model.materials[i].maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
        UnloadModel(m.model);
        if (m.backdrop.meshCount) UnloadModel(m.backdrop);
        UnloadTexture(m.light);
    }
    maps.clear();
    current = -1;
}

// --- Using them ---
int MapCount() { return (int)maps.size(); }
const GameMap& GetMap(int i) { return maps[i]; }
int CurrentMap() { return current; }
void SetCurrentMap(int i) { current = i; }

void DrawCurrentMap() {
    if (current < 0) return;
    const GameMap& m = maps[current];
    if (m.backdrop.meshCount) DrawModel(m.backdrop, {0, 0, 0}, 1.f, WHITE);
    DrawModel(m.model, {0, 0, 0}, 1.f, WHITE);
}
