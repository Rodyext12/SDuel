#include "Skins.hpp"
#include "../core/Utils.hpp"

static const int RARITY_VALUE[] = {40, 120, 400, 1500};

const char* ConditionName(float w) {
    if (w < 0.07f) return "Mint Condition";
    if (w < 0.15f) return "Lightly Used";
    if (w < 0.38f) return "Standard Issue";
    if (w < 0.45f) return "Well-Worn";
    return "Battle-Scarred";
}

static float ConditionMult(float w) {
    if (w < 0.07f) return 1.6f;
    if (w < 0.15f) return 1.25f;
    if (w < 0.38f) return 1.0f;
    if (w < 0.45f) return 0.8f;
    return 0.6f;
}

int SellValue(const Skin& s) { return (int)(RARITY_VALUE[CATALOG[s.cat].rarity] * ConditionMult(s.wear) * 0.5f); }

// Paint color of a skin at one spot on the weapon. u runs along the weapon (0 to 1), v runs across it.
Color SkinColorAt(const Skin* s, int weapon, float u, float v) {
    if (!s) return weapon == W_SNIPER ? Color{55, 58, 62, 255} : Color{38, 40, 44, 255};
    const SkinDef& d = CATALOG[s->cat];
    const uint32_t seed = (uint32_t)s->pattern;
    Color c;
    switch (d.style) {
        case STRIPES: {
            const float freq = 3.f + seed % 6;
            const float tilt = (hashf(seed, 1, 2) - 0.5f) * 2.f;
            const float t = u * freq + v * tilt + hashf(seed, 3, 4);
            c = ((int)floorf(t) % 2 == 0) ? d.base : d.accent;
        } break;
        case CAMO: {
            const int cx = (int)(u * 14), cy = (int)(v * 4);
            const float n = hashf(seed, cx / 2, cy) * 0.6f + hashf(seed + 7, cx, cy) * 0.4f;
            c = n < 0.45f ? d.base : (n < 0.8f ? d.accent : Shade(d.accent, 0.6f));
        } break;
        case FADE: {
            const float off = hashf(seed, 9, 9) * 0.6f - 0.3f;
            const float t = u + off + 0.15f * sinf(v * 6.f + seed);
            c = Mix(d.base, d.accent, t);
        } break;
        default: {  // GEOMETRIC
            const int cx = (int)(u * 10), cy = (int)(v * 3);
            const int k = (cx + cy * 2 + (int)(seed % 3)) % 3;
            c = k == 0 ? d.base : (k == 1 ? d.accent : Shade(d.base, 0.5f));
        } break;
    }
    // Worn skins get duller, and get grey scratches.
    const float scratch = hashf(seed, (uint32_t)(u * 60), (uint32_t)(v * 20));
    if (scratch < s->wear * 0.55f) c = Mix(c, Color{150, 150, 150, 255}, 0.75f);
    return Shade(c, 1.0f - s->wear * 0.35f);
}

Skin RollSkin(int weapon) {
    const int r = irand(0, 999);
    const Rarity rar = r < 700 ? COMMON : r < 920 ? RARE : r < 990 ? EPIC : LEGENDARY;
    std::vector<int> pool;
    for (int i = 0; i < CATALOG_N; i++)
        if (CATALOG[i].weapon == weapon && CATALOG[i].rarity == rar) pool.push_back(i);
    if (pool.empty())
        for (int i = 0; i < CATALOG_N; i++)
            if (CATALOG[i].weapon == weapon) pool.push_back(i);
    Skin s;
    s.cat = pool[irand(0, (int)pool.size() - 1)];
    s.pattern = irand(0, 999);
    s.wear = powf(frand(0.f, 1.f), 1.6f) * 0.8f;  // skewed toward lower wear
    return s;
}

// Trading works by copying a code: the sender loses the skin, and whoever pastes the code gets it.
// The checksum only stops typos and casual editing; it is not real security.
static uint32_t CodeChecksum(int cat, int pat, int wearI) { return hash3(cat * 31 + 7, pat * 17 + 3, wearI) % 100000; }

std::string MakeTradeCode(const Skin& s) {
    const int w = (int)roundf(s.wear * 10000);
    char buf[64];
    snprintf(buf, sizeof buf, "SD1-%d-%d-%d-%u", s.cat, s.pattern, w, CodeChecksum(s.cat, s.pattern, w));
    return buf;
}

bool ParseTradeCode(const std::string& code, Skin& out) {
    int cat, pat, w; unsigned ck;
    if (sscanf(code.c_str(), "SD1-%d-%d-%d-%u", &cat, &pat, &w, &ck) != 4) return false;
    if (cat < 0 || cat >= CATALOG_N || pat < 0 || pat > 999 || w < 0 || w > 10000) return false;
    if (ck != CodeChecksum(cat, pat, w)) return false;
    out = {cat, pat, w / 10000.f};
    return true;
}
