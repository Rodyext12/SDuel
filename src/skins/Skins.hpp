// Weapon skins: the catalog, how patterns and wear are painted, case rolls and trade codes.
#ifndef SD_SKINS_SKINS_HPP
#define SD_SKINS_SKINS_HPP

#include "../core/types.hpp"

enum Rarity { COMMON, RARE, EPIC, LEGENDARY };

static const char* RARITY_NAME[] = {"Common", "Rare", "Epic", "Legendary"};
static const Color RARITY_COLOR[] = {{170, 180, 195, 255}, {70, 140, 255, 255}, {180, 80, 255, 255}, {255, 190, 40, 255}};

enum Style { STRIPES, CAMO, FADE, GEOMETRIC };

enum WeaponKind { W_SNIPER = 0, W_KNIFE = 1 };

static const char* WEAPON_NAME[] = {"Sniper", "Knife"};

struct SkinDef { const char* name; int weapon; Rarity rarity; Color base, accent; Style style; };

static const SkinDef CATALOG[] = {
    {"Desert Viper",   W_SNIPER, COMMON,    {194, 164, 110, 255}, {120, 90, 50, 255},  CAMO},
    {"Arctic Frost",   W_SNIPER, COMMON,    {225, 235, 245, 255}, {130, 170, 210, 255}, CAMO},
    {"Jungle Patrol",  W_SNIPER, COMMON,    {70, 100, 60, 255},   {35, 50, 30, 255},   CAMO},
    {"Traffic Cone",   W_SNIPER, COMMON,    {250, 120, 30, 255},  {240, 240, 240, 255}, STRIPES},
    {"Crimson Weave",  W_SNIPER, RARE,      {150, 20, 30, 255},   {20, 20, 20, 255},   GEOMETRIC},
    {"Neon Rider",     W_SNIPER, RARE,      {20, 20, 40, 255},    {0, 255, 200, 255},  STRIPES},
    {"Ocean Tide",     W_SNIPER, RARE,      {20, 90, 180, 255},   {120, 230, 255, 255}, FADE},
    {"Midnight Lotus", W_SNIPER, EPIC,      {40, 10, 70, 255},    {255, 110, 200, 255}, FADE},
    {"Solar Flare",    W_SNIPER, EPIC,      {255, 210, 40, 255},  {230, 50, 20, 255},  FADE},
    {"Void Walker",    W_SNIPER, LEGENDARY, {10, 10, 15, 255},    {150, 60, 255, 255}, GEOMETRIC},
    {"Golden Crown",   W_SNIPER, LEGENDARY, {255, 200, 60, 255},  {255, 250, 220, 255}, STRIPES},
    {"Rust Bucket",    W_KNIFE,  COMMON,    {140, 80, 50, 255},   {90, 60, 40, 255},   CAMO},
    {"Urban Grey",     W_KNIFE,  COMMON,    {120, 125, 130, 255}, {70, 72, 75, 255},   CAMO},
    {"Candy Cane",     W_KNIFE,  RARE,      {240, 240, 240, 255}, {220, 30, 40, 255},  STRIPES},
    {"Toxic Drip",     W_KNIFE,  RARE,      {30, 30, 30, 255},    {120, 255, 40, 255}, FADE},
    {"Glacier Edge",   W_KNIFE,  EPIC,      {150, 220, 255, 255}, {255, 255, 255, 255}, GEOMETRIC},
    {"Dragon Ember",   W_KNIFE,  LEGENDARY, {200, 30, 10, 255},   {255, 220, 60, 255}, FADE},
};
static const int CATALOG_N = sizeof(CATALOG) / sizeof(CATALOG[0]);

struct Skin { int cat; int pattern; float wear; };

const char* ConditionName(float w);
int         SellValue(const Skin& s);
Color       SkinColorAt(const Skin* s, int weapon, float u, float v);
Skin        RollSkin(int weapon);
std::string MakeTradeCode(const Skin& s);
bool        ParseTradeCode(const std::string& code, Skin& out);

#endif
