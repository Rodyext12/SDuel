// Weapon skins: values, the Blender skin images with wear and patterns, case rolls and trade codes.

#include "Skins.hpp"

#include "../core/Utils.hpp"

#include <algorithm>

// --- Value ---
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

// --- The skin images ---
// Painted in Blender (tools/blender/make_skins.py).
// Each one is laid out like the weapon's UVs: x along the weapon, y from its top to its bottom. The alpha
// channel marks glowing paint (255 = plain paint, down to 128 = full glow). wear.png says where paint comes
// off first as a skin gets more worn.
static Image skinImage[CATALOG_N];
static Image wearImage;
static bool imagesLoaded = false;

static std::string FindSkinsFolder() {
    const std::string tries[] = {"assets/skins/", std::string(GetApplicationDirectory()) + "assets/skins/"};
    for (const std::string& dir : tries)
        if (FileExists((dir + "wear.png").c_str())) return dir;
    return "";
}

bool LoadSkinImages() {
    const std::string dir = FindSkinsFolder();
    if (dir.empty()) {
        TraceLog(LOG_WARNING, "Skin images not found (assets/skins); skins will be plain colours.");
        return false;
    }
    wearImage = LoadImage((dir + "wear.png").c_str());
    ImageFormat(&wearImage, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
    for (int i = 0; i < CATALOG_N; i++) {
        skinImage[i] = LoadImage((dir + CATALOG[i].file + ".png").c_str());
        if (skinImage[i].data) ImageFormat(&skinImage[i], PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    }
    imagesLoaded = wearImage.data != nullptr;
    return imagesLoaded;
}

void UnloadSkinImages() {
    for (Image& img : skinImage)
        if (img.data) { UnloadImage(img); img = Image{}; }
    if (wearImage.data) { UnloadImage(wearImage); wearImage = Image{}; }
    imagesLoaded = false;
}

bool SkinImagesLoaded() { return imagesLoaded; }

// --- Building a skin's image ---
static int Pixel(float t, int size) { return std::max(0, std::min(size - 1, (int)(t * size))); }

static Color Texel(const Image& img, float u, float v) {
    const int x = Pixel(u, img.width), y = Pixel(v, img.height);
    return ((const Color*)img.data)[y * img.width + x];
}

static float WearAt(float u, float v) {
    if (!wearImage.data) return 0;
    const int x = Pixel(u, wearImage.width), y = Pixel(v, wearImage.height);
    return ((const unsigned char*)wearImage.data)[y * wearImage.width + x] / 255.f;
}

// The pattern number picks a variant: odd patterns are mirrored along the weapon.
static float PatternU(const Skin& s, float u) { return (s.pattern & 1) ? 1.f - u : u; }

// Worn paint: scratches and chips (from the wear mask) show bare metal, and the paint dulls a little.
static Color ApplyWear(Color c, float wear, float mask) {
    static const Color METAL = {168, 170, 174, 255};
    if (mask > 1.03f - wear * 0.75f) {
        c = Mix(c, METAL, 0.85f);
        c.a = 255;  // bare metal doesn't glow
    }
    const unsigned char a = c.a;
    c = Shade(c, 1.0f - wear * 0.2f);
    c.a = a;
    return c;
}

// Paint colour of a skin at one spot on the weapon (for menus and anything drawn without the texture).
Color SkinColorAt(const Skin* s, int weapon, float u, float v) {
    if (!s) return weapon == W_SNIPER ? Color{55, 58, 62, 255} : Color{38, 40, 44, 255};
    const SkinDef& d = CATALOG[s->cat];
    const Image& img = skinImage[s->cat];
    Color c = img.data ? Texel(img, PatternU(*s, u), v) : Mix(d.base, d.accent, u);
    c = ApplyWear(c, s->wear, WearAt(u, v));
    c.a = 255;
    return c;
}

Image MakeSkinImage(const Skin* s) {
    if (!s || !skinImage[s->cat].data) {
        Color c = SkinColorAt(s, s ? CATALOG[s->cat].weapon : W_SNIPER, 0.5f, 0.5f);
        return GenImageColor(4, 4, c);
    }
    Image img = ImageCopy(skinImage[s->cat]);
    if (s->pattern & 1) ImageFlipHorizontal(&img);
    Color* px = (Color*)img.data;
    for (int y = 0; y < img.height; y++)
        for (int x = 0; x < img.width; x++) {
            const float u = (x + 0.5f) / img.width, v = (y + 0.5f) / img.height;
            px[y * img.width + x] = ApplyWear(px[y * img.width + x], s->wear, WearAt(u, v));
        }
    return img;
}

// --- Case rolls ---
// juno: the odds are fair. I checked. I still got Traffic Cone four times in a row.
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

Charm RollCharm() {
    const int r = irand(0, 999);
    const Rarity rar = r < 700 ? COMMON : r < 920 ? RARE : r < 990 ? EPIC : LEGENDARY;
    std::vector<int> pool;
    for (int i = 0; i < CHARMS_N; i++)
        if (CHARMS[i].rarity == rar) pool.push_back(i);
    return {pool[irand(0, (int)pool.size() - 1)], irand(0, 999)};
}

int CharmSellValue(const Charm& c) { return (int)(RARITY_VALUE[CHARMS[c.cat].rarity] * 0.4f); }

// --- Trade codes ---
// Trading works by copying a code: the sender loses the skin, and whoever pastes the code gets it.
// The checksum only stops typos and casual editing; it is not real security.
// mira: the checksum is so nobody types a fake code and gives themselves a Golden Crown. I see you.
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
