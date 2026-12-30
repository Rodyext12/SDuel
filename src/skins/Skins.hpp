// Weapon skins: the catalog, the Blender-made skin images (with wear and pattern variants), case rolls and trade codes.
#ifndef BB_SKINS_SKINS_HPP
#define BB_SKINS_SKINS_HPP

#include "../core/types.hpp"

enum Rarity { COMMON, RARE, EPIC, LEGENDARY };   // case odds: 70%, 22%, 7%, 1%

static const char* RARITY_NAME[] = {"Common", "Rare", "Epic", "Legendary"};
static const Color RARITY_COLOR[] = {{170, 180, 195, 255}, {70, 140, 255, 255}, {180, 80, 255, 255}, {255, 190, 40, 255}};

enum WeaponKind { W_SNIPER = 0, W_KNIFE = 1 };

static const char* WEAPON_NAME[] = {"Sniper", "Knife"};

// Each skin's look is painted in Blender (tools/blender/make_skins.py) and loaded from assets/skins/<file>.png.
// base and accent are the skin's two main colours, used where a single colour is needed (the scope tint) and
// if the image is missing.
struct SkinDef { const char* name; const char* file; int weapon; Rarity rarity; Color base, accent; };

static const SkinDef CATALOG[] = {
    {"Desert Viper",   "desert_viper",   W_SNIPER, COMMON,    {194, 164, 110, 255}, {120, 90, 50, 255}},
    {"Arctic Frost",   "arctic_frost",   W_SNIPER, COMMON,    {225, 235, 245, 255}, {130, 170, 210, 255}},
    {"Jungle Patrol",  "jungle_patrol",  W_SNIPER, COMMON,    {70, 100, 60, 255},   {35, 50, 30, 255}},
    {"Traffic Cone",   "traffic_cone",   W_SNIPER, COMMON,    {250, 120, 30, 255},  {240, 240, 240, 255}},
    {"Crimson Weave",  "crimson_weave",  W_SNIPER, RARE,      {150, 20, 30, 255},   {20, 20, 20, 255}},
    {"Neon Rider",     "neon_rider",     W_SNIPER, RARE,      {20, 20, 40, 255},    {0, 255, 200, 255}},
    {"Ocean Tide",     "ocean_tide",     W_SNIPER, RARE,      {20, 90, 180, 255},   {120, 230, 255, 255}},
    {"Midnight Lotus", "midnight_lotus", W_SNIPER, EPIC,      {40, 10, 70, 255},    {255, 110, 200, 255}},
    {"Solar Flare",    "solar_flare",    W_SNIPER, EPIC,      {255, 210, 40, 255},  {230, 50, 20, 255}},
    {"Void Walker",    "void_walker",    W_SNIPER, LEGENDARY, {10, 10, 15, 255},    {150, 60, 255, 255}},
    {"Golden Crown",   "golden_crown",   W_SNIPER, LEGENDARY, {255, 200, 60, 255},  {255, 250, 220, 255}},
    {"Rust Bucket",    "rust_bucket",    W_KNIFE,  COMMON,    {140, 80, 50, 255},   {90, 60, 40, 255}},
    {"Urban Grey",     "urban_grey",     W_KNIFE,  COMMON,    {120, 125, 130, 255}, {70, 72, 75, 255}},
    {"Candy Cane",     "candy_cane",     W_KNIFE,  RARE,      {240, 240, 240, 255}, {220, 30, 40, 255}},
    {"Toxic Drip",     "toxic_drip",     W_KNIFE,  RARE,      {30, 30, 30, 255},    {120, 255, 40, 255}},
    {"Glacier Edge",   "glacier_edge",   W_KNIFE,  EPIC,      {150, 220, 255, 255}, {255, 255, 255, 255}},
    {"Dragon Ember",   "dragon_ember",   W_KNIFE,  LEGENDARY, {200, 30, 10, 255},   {255, 220, 60, 255}},
};
static const int CATALOG_N = sizeof(CATALOG) / sizeof(CATALOG[0]);

// One skin you own. cat: which skin (an index into CATALOG). pattern: its pattern number (odd ones are mirrored).
// wear: 0 (Mint Condition) to 0.8 (Battle-Scarred), see ConditionName.
// charm: the charm hanging from this rifle (an index into profile.charms), or -1. Only snipers carry one.
struct Skin { int cat; int pattern; float wear; int charm = -1; };

// --- Charms: little models hanging from the rifle on a chain ---
// Each one is modelled in Blender (tools/blender/make_charms.py) and loaded from assets/charms/<file>.glb.
// color is used for the card and if the model is missing.
struct CharmDef { const char* name; const char* file; Rarity rarity; Color color; };

static const CharmDef CHARMS[] = {
    {"Dog Tag",       "dog_tag",       COMMON,    {190, 196, 204, 255}},
    {"Brass Round",   "brass_round",   COMMON,    {214, 168, 76, 255}},
    {"Lucky Die",     "lucky_die",     COMMON,    {236, 230, 214, 255}},
    {"Rubber Duck",   "rubber_duck",   RARE,      {255, 214, 40, 255}},
    {"Mini Grenade",  "mini_grenade",  RARE,      {92, 108, 58, 255}},
    {"Skull",         "bone_skull",    RARE,      {232, 224, 204, 255}},
    {"Ruby Heart",    "ruby_heart",    EPIC,      {230, 30, 64, 255}},
    {"Frost Crystal", "frost_crystal", EPIC,      {120, 220, 255, 255}},
    {"Royal Crown",   "royal_crown",   LEGENDARY, {236, 186, 60, 255}},
    {"Phoenix Orb",   "phoenix_orb",   LEGENDARY, {255, 120, 30, 255}},
};
static const int CHARMS_N = sizeof(CHARMS) / sizeof(CHARMS[0]);

struct Charm { int cat; int pattern; };   // one charm you own: cat is an index into CHARMS

bool        LoadSkinImages();    // the Blender-made skin images; call once at startup
void        UnloadSkinImages();
bool        SkinImagesLoaded();
const char* ConditionName(float w);   // "Mint Condition" ... "Battle-Scarred"
int         SellValue(const Skin& s); // coins you get for selling it (rarity and condition)
Color       SkinColorAt(const Skin* s, int weapon, float u, float v);  // u along the weapon, v from top (0) to bottom (1)
Image       MakeSkinImage(const Skin* s);  // a skin's full texture with wear and pattern applied; alpha = glow (255 = none)
Skin        RollSkin(int weapon);       // open a case for W_SNIPER or W_KNIFE: a random skin, pattern and wear
Charm       RollCharm();                     // the charm case: same odds as the weapon cases
int         CharmSellValue(const Charm& c);   // coins you get for selling a charm
std::string MakeTradeCode(const Skin& s);                      // "SD1-cat-pattern-wear-checksum", to give a skin to a friend
bool        ParseTradeCode(const std::string& code, Skin& out); // false if the code is mistyped or made up (the checksum doesn't match)

#endif
