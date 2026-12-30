// The Tab menu: cases, inventory and the charm picker, settings, and the pause menus.

#include "Menus.hpp"

#include "../core/Version.hpp"
#include "../game/Game.hpp"
#include "../game/PlayerInput.hpp"
#include "../net/Multiplayer.hpp"
#include "../range/Range.hpp"
#include "../render/WeaponModels.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"
#include "Widgets.hpp"

// --- Tabs ---
void DrawHubTabs(int sw) {
    if (game.menu != MENU_HUB_INV) game.charmPick = CHARM_PICK_CLOSED;
    DrawRectangle(0, 0, sw, GetScreenHeight(), {10, 12, 20, 235});
    DrawText("BOLT & BLADE", 30, 22, 34, {255, 200, 60, 255});
    DrawText(TextFormat("Coins: %d", profile.coins), sw - 220, 30, 26, GOLD);
    const char* tabs[] = {"CASES", "INVENTORY", "MULTIPLAYER", "SETTINGS"};
    const Menu ids[] = {MENU_HUB_CASES, MENU_HUB_INV, MENU_HUB_MP, MENU_HUB_SETTINGS};
    int cur = 0;
    for (int i = 0; i < 4; i++) if (game.menu == ids[i]) cur = i;
    for (int i = 0; i < 4; i++) {
        const Rectangle r{340.f + i * 170, 20, 160, 44};
        if (Button(r, tabs[i], true, game.menu == ids[i] ? Color{90, 70, 30, 255} : Color{45, 50, 70, 255})) game.menu = ids[i];
    }
    if (UiTabLeft()) game.menu = ids[(cur + 3) % 4];   // LB / RB flip through the tabs
    if (UiTabRight()) game.menu = ids[(cur + 1) % 4];
    DrawText(UiPadMode() ? "LB / RB tabs   B to close" : "TAB / ESC to close", sw - 220, 62, 14, GRAY);
}

// --- Cases ---
void MenuCases(int sw, int sh) {
    const int COST[3] = {150, 150, 100};
    const char* TITLE[3] = {"SNIPER CASE", "KNIFE CASE", "CHARM CASE"};
    const char* NOTE[3] = {"Random pattern #0-999 + random wear", "Random pattern #0-999 + random wear",
                           "Hang it on any sniper skin (Inventory > Charms)"};
    const float gap = 24, boxW = (sw - 80 - 2 * gap) / 3.f;
    for (int k = 0; k < 3; k++) {
        const Rectangle box{40 + k * (boxW + gap), 110, boxW, 250};
        DrawRectangleRounded(box, 0.06f, 6, {28, 30, 45, 255});
        DrawText(TITLE[k], (int)box.x + 20, (int)box.y + 16, 26, WHITE);
        int y = (int)box.y + 58;
        for (int r = 0; r < 4; r++) {
            const char* odds[] = {"70%", "22%", "7%", "1%"};
            DrawText(TextFormat("%-10s %s", RARITY_NAME[r], odds[r]), (int)box.x + 24, y, 18, RARITY_COLOR[r]);
            y += 26;
        }
        DrawText(NOTE[k], (int)box.x + 24, y + 8, 13, GRAY);
        if (Button({box.x + 20, box.y + box.height - 64, box.width - 40, 46}, TextFormat("OPEN (%d coins)", COST[k]),
                   profile.coins >= COST[k] && game.caseRollT < 0, {40, 90, 50, 255})) {
            profile.coins -= COST[k];
            game.caseWeapon = k;
            if (k == CASE_CHARM) game.caseCharm = RollCharm();
            else game.caseResult = RollSkin(k);
            game.caseRollT = 0;
            game.caseHasResult = false;
            SaveProfile();
        }
    }
    const bool charm = game.caseWeapon == CASE_CHARM;
    const Rectangle res{sw / 2.f - 260, 390, 520, (float)sh - 420};
    if (game.caseRollT >= 0) {
        game.caseRollT += GetFrameTime();
        // Flicker through random items, slowing down, then reveal.
        const float dur = 2.2f;
        if (game.caseRollT < dur) {
            static Skin flick{}; static Charm flickCharm{}; static float next = 0;
            if (game.caseRollT < 0.001f) next = 0;
            if (game.caseRollT >= next) {
                if (charm) flickCharm = RollCharm(); else flick = RollSkin(game.caseWeapon);
                next = game.caseRollT + 0.04f + game.caseRollT * game.caseRollT * 0.05f;
            }
            if (charm) DrawCharmCard(flickCharm, {res.x + 110, res.y + 20, 300, 100}, false);
            else DrawSkinCard(flick, {res.x + 110, res.y + 20, 300, 100}, false, false);
            DrawTextCentered("Rolling...", sw / 2, (int)res.y + 140, 22, LIGHTGRAY);
        } else {
            if (charm) profile.charms.push_back(game.caseCharm);
            else profile.inv.push_back(game.caseResult);
            SaveProfile();
            game.caseRollT = -1;
            game.caseHasResult = true;
        }
    }
    if (game.caseHasResult) {
        DrawRectangleRounded(res, 0.05f, 6, {28, 30, 45, 255});
        if (charm) {
            const Charm& c = game.caseCharm;
            const CharmDef& d = CHARMS[c.cat];
            DrawRectangleRoundedLinesEx(res, 0.05f, 6, 3, RARITY_COLOR[d.rarity]);
            DrawTextCentered(TextFormat("Charm  |  %s", d.name), sw / 2, (int)res.y + 16, 28, RARITY_COLOR[d.rarity]);
            DrawCharmPreview(c.cat, {res.x + 160, res.y + 50, res.width - 320, 96});
            DrawTextCentered(RARITY_NAME[d.rarity], sw / 2, (int)res.y + 150, 20, WHITE);
            DrawTextCentered(TextFormat("Pattern #%d   Value %d coins", c.pattern, CharmSellValue(c)), sw / 2, (int)res.y + 178, 16, LIGHTGRAY);
        } else {
            const Skin& s = game.caseResult;
            const SkinDef& d = CATALOG[s.cat];
            DrawRectangleRoundedLinesEx(res, 0.05f, 6, 3, RARITY_COLOR[d.rarity]);
            DrawTextCentered(TextFormat("%s  |  %s", WEAPON_NAME[d.weapon], d.name), sw / 2, (int)res.y + 16, 28, RARITY_COLOR[d.rarity]);
            DrawSkinPreview(&s, d.weapon, {res.x + 60, res.y + 56, res.width - 120, 80});
            DrawTextCentered(TextFormat("%s  -  %s", RARITY_NAME[d.rarity], ConditionName(s.wear)), sw / 2, (int)res.y + 150, 20, WHITE);
            DrawTextCentered(TextFormat("Wear %.4f   Pattern #%d   Value %d coins", s.wear, s.pattern, SellValue(s)), sw / 2, (int)res.y + 178, 16, LIGHTGRAY);
        }
    }
}

// --- Inventory and the charm picker ---
// The rifle a charm can hang on, by name: a sniper skin, or the default rifle (-1).
static const char* RifleName(int skin) {
    return skin < 0 ? "Default Rifle" : CATALOG[profile.inv[skin].cat].name;
}

// The default rifle or knife, as a card in the inventory.
static void DrawDefaultCard(int weapon, Rectangle r, bool selected, bool equipped) {
    DrawRectangleRounded(r, 0.1f, 6, selected ? Color{60, 65, 95, 255} : Color{32, 35, 50, 255});
    DrawRectangle((int)r.x, (int)(r.y + r.height - 5), (int)r.width, 5, {90, 96, 110, 255});
    DrawSkinPreview(nullptr, weapon, {r.x + 10, r.y + 10, r.width - 20, 40});
    DrawText(weapon == W_SNIPER ? "Default Rifle" : "Default Knife", (int)r.x + 8, (int)r.y + 56, 16, WHITE);
    DrawText("No skin", (int)r.x + 8, (int)r.y + 75, 12, LIGHTGRAY);
    if (equipped) DrawText("EQUIPPED", (int)(r.x + r.width - 72), (int)r.y + 6, 12, GREEN);
    if (selected) DrawRectangleRoundedLinesEx(r, 0.1f, 6, 2, WHITE);
}

bool MenuCharmPickerOpen() { return game.menu == MENU_HUB_INV && game.charmPick != CHARM_PICK_CLOSED; }

// Choosing which charm hangs on a rifle (game.charmPick: the skin, or -1 for the default rifle).
static void MenuCharmPicker(int sw, int sh) {
    const int rifle = game.charmPick;
    if (rifle >= (int)profile.inv.size()) { game.charmPick = CHARM_PICK_CLOSED; return; }
    DrawText(TextFormat("Choose a charm for %s", RifleName(rifle)), 40, 84, 22, WHITE);
    const bool back = UiBack();
    if (Button({(float)sw - 200, 78, 160, 38}, "Cancel") || back) { game.charmPick = CHARM_PICK_CLOSED; return; }
    const int cols = std::max(1, (sw - 80) / 230);
    const Rectangle area{40, 130, (float)cols * 230, (float)sh - 150};
    static float scroll = 0;
    if (CheckCollisionPointRec(GetMousePosition(), area)) scroll -= GetMouseWheelMove() * 60;
    const int n = (int)profile.charms.size() + 1;   // "No charm" first
    scroll = Clamp(scroll, 0, std::max(0.f, ((n + cols - 1) / cols) * 110.f - area.height));
    const int current = rifle < 0 ? profile.defaultCharm : profile.inv[rifle].charm;
    BeginScissorMode((int)area.x, (int)area.y, (int)area.width, (int)area.height);
    for (int k = 0; k < n; k++) {
        const Rectangle r{area.x + (k % cols) * 230, area.y + (k / cols) * 110 - scroll, 220, 100};
        const int ci = k - 1;
        if (ci < 0) {
            DrawRectangleRounded(r, 0.1f, 6, current < 0 ? Color{60, 65, 95, 255} : Color{32, 35, 50, 255});
            DrawText("No charm", (int)r.x + 8, (int)r.y + 56, 16, WHITE);
            DrawText("Nothing hanging from it", (int)r.x + 8, (int)r.y + 75, 12, LIGHTGRAY);
            DrawCircleLines((int)(r.x + r.width / 2), (int)r.y + 30, 16, GRAY);
            DrawLine((int)(r.x + r.width / 2) - 11, (int)r.y + 41, (int)(r.x + r.width / 2) + 11, (int)r.y + 19, GRAY);
        } else {
            const int holder = CharmHolder(ci);
            const char* tag = ci == current ? "ON THIS RIFLE" : holder != -2 ? TextFormat("ON %s", RifleName(holder)) : nullptr;
            DrawCharmCard(profile.charms[ci], r, ci == current, tag);
        }
        if (UiFocused(r)) DrawRectangleRoundedLinesEx({r.x - 3, r.y - 3, r.width + 6, r.height + 6}, 0.1f, 6, 2, {255, 210, 90, 255});
        const bool visible = r.y + r.height > area.y && r.y < area.y + area.height;
        if (visible && UiPick(r) && (UiPadMode() || CheckCollisionPointRec(GetMousePosition(), area))) {
            AttachCharm(ci, rifle);
            SaveProfile();
            Toast(ci < 0 ? std::string("Charm taken off ") + RifleName(rifle)
                         : std::string(CHARMS[profile.charms[ci].cat].name) + " is on " + RifleName(rifle));
            game.charmPick = CHARM_PICK_CLOSED;
            EndScissorMode();
            return;
        }
    }
    EndScissorMode();
    if (n == 1) DrawText("No charms yet. Open a Charm Case to get some!", 40, 250, 20, GRAY);
}

void MenuInventory(int sw, int sh) {
    if (game.charmPick != CHARM_PICK_CLOSED) { MenuCharmPicker(sw, sh); return; }
    auto& inv = profile.inv;
    // Tabs: Snipers, Knives, Charms.
    int count[3] = {0, 0, (int)profile.charms.size()};
    for (const Skin& s : inv) count[CATALOG[s.cat].weapon]++;
    const char* TAB[3] = {"SNIPERS", "KNIVES", "CHARMS"};
    for (int k = 0; k < 3; k++) {
        if (Button({40.f + k * 190, 78, 180, 40}, TextFormat("%s (%d)", TAB[k], count[k]), true,
                   game.invCat == k ? Color{90, 70, 30, 255} : Color{45, 50, 70, 255}) && game.invCat != k) {
            game.invCat = k; game.invSel = INV_NONE; game.invScroll = 0;
        }
    }
    if (Button({(float)sw - 380, 80, 340, 36}, "Import trade code from clipboard")) {
        const char* clip = GetClipboardText();
        Skin s;
        if (clip && ParseTradeCode(clip, s)) { inv.push_back(s); SaveProfile(); Toast(std::string("Received: ") + CATALOG[s.cat].name); }
        else Toast("No valid trade code on clipboard");
    }

    // What's on this tab: the default weapon first, then its skins; or every charm.
    const bool charms = game.invCat == 2;
    const int weapon = charms ? W_SNIPER : game.invCat;
    std::vector<int> items;
    if (charms) {
        for (int i = 0; i < (int)profile.charms.size(); i++) items.push_back(i);
    } else {
        items.push_back(-1);
        for (int i = 0; i < (int)inv.size(); i++)
            if (CATALOG[inv[i].cat].weapon == weapon) items.push_back(i);
    }
    const int cols = std::max(1, (sw - 420) / 230);
    const float cardW = 220, cardH = 100;
    const Rectangle area{30, 130, (float)cols * 230, (float)sh - 150};
    const float wheel = GetMouseWheelMove();
    if (CheckCollisionPointRec(GetMousePosition(), area)) game.invScroll -= wheel * 60;
    const int rows = ((int)items.size() + cols - 1) / cols;
    game.invScroll = Clamp(game.invScroll, 0, std::max(0.f, rows * 110.f - area.height));
    BeginScissorMode((int)area.x, (int)area.y, (int)area.width, (int)area.height);
    for (int k = 0; k < (int)items.size(); k++) {
        const int i = items[k];
        const Rectangle r{area.x + (k % cols) * 230, area.y + (k / cols) * 110 - game.invScroll, cardW, cardH};
        if (charms) {
            const int holder = CharmHolder(i);
            DrawCharmCard(profile.charms[i], r, game.invSel == i, holder == -2 ? nullptr : "ON A RIFLE");
        } else if (i < 0) {
            DrawDefaultCard(weapon, r, game.invSel == -1, profile.equipped[weapon] < 0);
        } else {
            DrawSkinCard(inv[i], r, game.invSel == i, profile.equipped[weapon] == i);
            if (inv[i].charm >= 0 && inv[i].charm < (int)profile.charms.size())   // a little picture of its charm
                DrawCharmPreview(profile.charms[inv[i].charm].cat, {r.x + r.width - 34, r.y + 50, 28, 32});
        }
        if (!charms && i < 0 && profile.defaultCharm >= 0 && profile.defaultCharm < (int)profile.charms.size())
            DrawCharmPreview(profile.charms[profile.defaultCharm].cat, {r.x + r.width - 34, r.y + 50, 28, 32});
        if (UiFocused(r)) {
            DrawRectangleRoundedLinesEx({r.x - 3, r.y - 3, r.width + 6, r.height + 6}, 0.1f, 6, 2, {255, 210, 90, 255});
            // keep the highlighted card on screen
            if (r.y < area.y) game.invScroll -= area.y - r.y;
            if (r.y + r.height > area.y + area.height) game.invScroll += r.y + r.height - (area.y + area.height);
        }
        const bool visible = r.y + r.height > area.y && r.y < area.y + area.height;
        if (visible && UiPick(r) && (UiPadMode() || CheckCollisionPointRec(GetMousePosition(), area))) game.invSel = i;
    }
    EndScissorMode();
    if (charms && items.empty()) DrawText("No charms yet. Open a Charm Case to get some!", 40, 150, 20, GRAY);
    if (!charms && items.size() == 1) DrawText("No skins for this weapon yet. Win matches for coins and open cases!", 40, 250, 18, GRAY);

    // Right-hand panel with the selected item's details
    const Rectangle det{(float)sw - 370, 130, 340, (float)sh - 150};
    DrawRectangleRounded(det, 0.04f, 6, {28, 30, 45, 255});
    const int sel = game.invSel;
    const bool valid = charms ? (sel >= 0 && sel < (int)profile.charms.size())
                              : (sel == -1 || (sel >= 0 && sel < (int)inv.size() && CATALOG[inv[sel].cat].weapon == weapon));
    if (!valid) {
        DrawText(charms ? "Select a charm" : "Select a skin", (int)det.x + 16, (int)det.y + 16, 20, GRAY);
        return;
    }
    const int x = (int)det.x + 16;
    if (charms) {
        const Charm c = profile.charms[sel];
        const CharmDef& d = CHARMS[c.cat];
        DrawText(d.name, x, (int)det.y + 14, 26, RARITY_COLOR[d.rarity]);
        DrawCharmPreview(c.cat, {det.x + 16, det.y + 50, det.width - 32, 150});
        int y = (int)det.y + 210;
        const int holder = CharmHolder(sel);
        DrawText(TextFormat("Rarity:    %s", RARITY_NAME[d.rarity]), x, y, 18, RARITY_COLOR[d.rarity]); y += 26;
        DrawText(TextFormat("Pattern:   #%d", c.pattern), x, y, 18, WHITE); y += 26;
        DrawText(holder == -2 ? "Not on a rifle" : TextFormat("On:        %s", RifleName(holder)), x, y, 18, holder == -2 ? GRAY : GREEN); y += 36;
        const int rifle = profile.equipped[W_SNIPER];   // the rifle you're using (-1 = default)
        if (Button({det.x + 16, (float)y, det.width - 32, 40}, TextFormat("Put on %s", RifleName(rifle)), holder != rifle || holder == -2,
                   {40, 80, 130, 255})) {
            AttachCharm(sel, rifle); SaveProfile(); Toast(std::string(d.name) + " is on " + RifleName(rifle));
        }
        y += 50;
        if (Button({det.x + 16, (float)y, det.width - 32, 40}, "Take off", holder != -2)) {
            AttachCharm(-1, holder); SaveProfile();
        }
        y += 50;
        if (Button({det.x + 16, (float)y, det.width - 32, 40}, TextFormat("Sell (+%d coins)", CharmSellValue(c)), true, {120, 70, 30, 255})) {
            profile.coins += CharmSellValue(c); RemoveCharm(sel); game.invSel = INV_NONE; SaveProfile(); Toast("Sold!");
            return;
        }
        DrawText("To put it on another rifle, equip that rifle first,\nor use Choose charm on the rifle itself.", x, y + 52, 13, GRAY);
        return;
    }

    // A weapon: the default one, or a skin
    const bool isDefault = sel < 0;
    const Skin* s = isDefault ? nullptr : &inv[sel];
    const SkinDef* d = isDefault ? nullptr : &CATALOG[s->cat];
    DrawText(isDefault ? (weapon == W_SNIPER ? "Default Rifle" : "Default Knife") : d->name, x, (int)det.y + 14, 26,
             isDefault ? WHITE : RARITY_COLOR[d->rarity]);
    DrawSkinPreview(s, weapon, {det.x + 16, det.y + 54, det.width - 32, 70});
    int y = (int)det.y + 140;
    if (isDefault) {
        DrawText("The weapon you start with.", x, y, 18, LIGHTGRAY); y += 26 * 4 + 14;
    } else {
        DrawText(TextFormat("Rarity:    %s", RARITY_NAME[d->rarity]), x, y, 18, RARITY_COLOR[d->rarity]); y += 26;
        DrawText(TextFormat("Condition: %s", ConditionName(s->wear)), x, y, 18, WHITE); y += 26;
        DrawText(TextFormat("Wear:      %.4f", s->wear), x, y, 18, WHITE); y += 26;
        DrawText(TextFormat("Pattern:   #%d", s->pattern), x, y, 18, WHITE); y += 40;
    }
    const bool eq = profile.equipped[weapon] == sel;
    if (Button({det.x + 16, (float)y, det.width - 32, 40}, eq ? (isDefault ? "Equipped" : "Unequip") : "Equip", !(eq && isDefault),
               {40, 80, 130, 255})) {
        profile.equipped[weapon] = eq ? -1 : sel; SaveProfile();
    }
    y += 50;
    if (weapon == W_SNIPER) {   // its charm
        const int ci = isDefault ? profile.defaultCharm : s->charm;
        const bool has = ci >= 0 && ci < (int)profile.charms.size();
        if (has) DrawCharmPreview(profile.charms[ci].cat, {det.x + 16, (float)y, 36, 40});
        if (Button({det.x + 60, (float)y, det.width - 76, 40}, has ? TextFormat("Charm: %s", CHARMS[profile.charms[ci].cat].name) : "Add a charm",
                   true, {70, 60, 110, 255})) {
            game.charmPick = sel;
        }
        y += 50;
    }
    if (isDefault) return;
    if (Button({det.x + 16, (float)y, det.width - 32, 40}, TextFormat("Sell (+%d coins)", SellValue(*s)), true, {120, 70, 30, 255})) {
        profile.coins += SellValue(*s); RemoveSkin(sel); game.invSel = INV_NONE; SaveProfile(); Toast("Sold!");
        return;
    }
    y += 50;
    if (Button({det.x + 16, (float)y, det.width - 32, 40}, "Trade away (copy code)", true, {90, 40, 110, 255})) {
        const std::string code = MakeTradeCode(*s);
        SetClipboardText(code.c_str());
        RemoveSkin(sel); game.invSel = INV_NONE; SaveProfile();
        Toast("Code copied: " + code + "  - send it to your friend");
        return;
    }
    DrawText("Trading removes the skin and copies a code.\nYour friend imports it on their game.\nIts charm stays with you.", x, y + 52, 13, GRAY);
}

// --- Settings ---
// Both sticks as circles: the shaded ring is the deadzone, the dot is where the stick is right now.
// With the stick let go, a dot that sits off-centre is drift; raise the deadzone until it stays inside the ring.
// kai: made this because juno's controller drifts. juno says it doesn't. it does.
static void DrawStickDrift(int x, int y) {
    if (!IsGamepadAvailable(0)) {
        DrawText("Plug in a controller to see your sticks here and check for stick drift.", x, y + 8, 14, GRAY);
        return;
    }
    const float R = 34;
    for (int side = 0; side < 2; side++) {
        const Vector2 c{x + 40.f + side * 120.f, y + 44.f};
        const Vector2 raw = PadStickRaw(side == 1);
        const float len = sqrtf(raw.x * raw.x + raw.y * raw.y);
        const bool ignored = len <= profile.deadzone;
        DrawCircleV(c, R, {36, 40, 58, 255});
        DrawCircleV(c, R * profile.deadzone, {80, 70, 40, 255});
        DrawCircleLinesV(c, R * profile.deadzone, {255, 200, 60, 200});
        DrawCircleLinesV(c, R, {90, 100, 140, 255});
        DrawCircleV({c.x + Clamp(raw.x, -1.f, 1.f) * R, c.y + Clamp(raw.y, -1.f, 1.f) * R}, 5, ignored ? Color{255, 200, 60, 255} : Color{120, 230, 140, 255});
        DrawText(side ? "RIGHT" : "LEFT", (int)c.x - MeasureText(side ? "RIGHT" : "LEFT", 12) / 2, (int)(c.y + R + 6), 12, LIGHTGRAY);
        DrawText(TextFormat("%.2f", len), (int)c.x - 12, (int)(c.y - R - 16), 12, ignored ? Color{255, 200, 60, 255} : Color{120, 230, 140, 255});
    }
    DrawText("Let go of both sticks. If a dot sits\noutside the yellow ring, that's stick\ndrift: slide the deadzone up\nuntil it's inside.\nYellow = ignored, green = counts.",
             x + 250, y + 12, 14, GRAY);
}

void MenuSettings(int sw, bool inMatch) {
    int x = 60, y = 120;
    // Sliders save once you let go (not on every frame of a drag).
    static bool dirty = false;
    const float sliderX = x + 340.f, sliderW = std::max(160.f, sw / 2.f - 20 - sliderX);
    DrawText(TextFormat("Mouse sensitivity: %.2f", profile.sens * 1000), x, y, 24, WHITE);
    float sens = profile.sens * 1000;   // shown as 0.50 - 10.00
    if (Slider({sliderX, (float)y - 6, sliderW, 36}, sens, 0.5f, 10.f, 0.05f, 0.1f)) { profile.sens = sens / 1000; dirty = true; }
    y += 60;
    const char* dn[] = {"Easy", "Normal", "Hard", "Adaptive"};
    DrawText(profile.difficulty == 3 ? TextFormat("Bots: Adaptive (skill %d%%)", (int)roundf(profile.botSkill * 100))
                                  : TextFormat("Bots: %s", dn[profile.difficulty]), x, y, 24, WHITE);
    if (Button({(float)x + 380, (float)y - 6, 110, 36}, "Change")) profile.difficulty = (profile.difficulty + 1) % 4;
    if (profile.difficulty == 3)
        DrawText("Adaptive bots get tougher when you win and easier when you lose,\nand they learn your habits during each match.",
                 x, y + 34, 14, GRAY);
    y += 80;
    DrawText(TextFormat("Controller deadzone: %d%%", (int)roundf(profile.deadzone * 100)), x, y, 24, WHITE);
    float dz = profile.deadzone * 100;   // 0 - 40%
    if (Slider({sliderX, (float)y - 6, sliderW, 36}, dz, 0.f, 40.f, 1.f, 1.f)) { profile.deadzone = dz / 100; dirty = true; }
    if (dirty && !SliderDragging()) { SaveProfile(); dirty = false; }
    y += 36;
    DrawStickDrift(x, y);
    y += 104;
    DrawText(TextFormat("Record: %d wins / %d losses", profile.wins, profile.losses), x, y, 22, LIGHTGRAY);
    DrawText(TextFormat("Game version %s", VersionString().c_str()), x + 420, y + 6, 14, GRAY);
    y += 60;
    const char* help =
        "CONTROLS\n"
        "WASD move   SPACE jump   C / L-CTRL slide & crouch\n"
        "LMB fire / slash   RMB scope / heavy stab\n"
        "1 sniper   2 knife   Q or wheel swap   R reload   F inspect\n"
        "ESC pause   TAB (lobby) cases & inventory\n\n"
        "Gamepad: sticks move/look, RT fire, LT scope,\n"
        "A jump, B slide, Y swap, X reload, START pause";
    DrawText(help, x, y, 20, LIGHTGRAY);

    // Sensitivity coach panel
    const Rectangle box{sw / 2.f + 40, 110, sw / 2.f - 80, 400};
    DrawRectangleRounded(box, 0.05f, 6, {28, 30, 45, 255});
    const int bx = (int)box.x + 20, by2 = (int)box.y + 16;
    DrawText("SENSITIVITY COACH", bx, by2, 24, {170, 200, 255, 255});
    DrawText("Play matches normally. Each time you flick onto an enemy, the coach\n"
             "checks whether you overshot or undershot, then recommends a sensitivity.",
             bx, by2 + 34, 14, LIGHTGRAY);
    DrawText(TextFormat("Matches analyzed: %d / %d     Flicks measured: %d", std::min(profile.coachMatches, COACH_MATCHES),
                        COACH_MATCHES, (int)profile.sensSamples.size()),
             bx, by2 + 84, 18, WHITE);
    float rec;
    if (CoachResult(rec)) {
        const float diff = (profile.sens / rec - 1.f) * 100.f;  // + means you overshoot
        const char* verdict = fabsf(diff) < 5.f ? "Your sensitivity is already a great fit."
                              : diff > 0       ? TextFormat("You overshoot targets by about %.0f%%.", diff)
                                               : TextFormat("You undershoot targets by about %.0f%%.", -diff);
        DrawText(verdict, bx, by2 + 120, 18, fabsf(diff) < 5.f ? GREEN : GOLD);
        DrawText(TextFormat("Current %.2f   ->   Recommended %.2f", profile.sens * 1000, rec * 1000), bx, by2 + 150, 22, WHITE);
        if (Button({box.x + 20, (float)by2 + 190, 220, 40}, "Apply recommended", fabsf(diff) >= 1.f, {40, 90, 50, 255})) {
            profile.sens = rec;
            SaveProfile();
            Toast(TextFormat("Sensitivity set to %.2f", rec * 1000));
        }
    } else {
        DrawText(TextFormat("Play %d more match(es) with some flick shots to get a recommendation.",
                            std::max(1, COACH_MATCHES - profile.coachMatches)),
                 bx, by2 + 120, 16, GRAY);
    }
    if (!inMatch) {   // the range would end the match, so it's only offered from the lobby
        DrawText("Or test it right now in the shooting range: 20 targets, one flick each.", bx, by2 + 246, 14, LIGHTGRAY);
        if (Button({box.x + 20, (float)by2 + 270, 260, 40}, "Open shooting range", true, {40, 110, 100, 255})) {
            SaveProfile();
            StartRange();
        }
    } else {
        DrawText("The shooting range is in the lobby (it would end this match).", bx, by2 + 246, 14, GRAY);
    }
    if (Button({box.x + box.width - 160, (float)by2 + 190, 140, 40}, "Reset data", true, {110, 45, 45, 255})) {
        profile.sensSamples.clear();
        profile.coachMatches = 0;
        SaveProfile();
        Toast("Sensitivity coach data cleared");
    }
}

// --- Pause menus ---
// Settings from the pause menu during a match: the same page, on a dark backdrop, with a way back.
void MenuMatchSettings(int sw, int sh) {
    DrawRectangle(0, 0, sw, sh, {10, 12, 20, 235});
    DrawText("SETTINGS", 30, 22, 34, {255, 200, 60, 255});
    const bool online = NetIsHost() || NetIsClient();
    DrawText(online ? "The match keeps going while you're in here (online games can't pause)." : "The match is paused.",
             30, 64, 14, online ? Color{255, 170, 120, 255} : GRAY);
    if (Button({(float)sw - 200, 20, 170, 44}, "Back")) { SaveProfile(); game.menu = MENU_PAUSE; }
    DrawText(UiPadMode() ? "B to go back" : "ESC to go back", sw - 200, 70, 14, GRAY);
    MenuSettings(sw, true);
}

// Esc / Start in the lobby.
void MenuLobbyPause(int sw, int sh) {
    DrawRectangle(0, 0, sw, sh, {0, 0, 0, 170});
    const float cx = sw / 2.f, cy = sh / 2.f;
    TextC("PAUSED", cx, cy - 170, 50, WHITE);
    if (Button({cx - 140, cy - 90, 280, 50}, "Resume")) { game.menu = MENU_NONE; DisableCursor(); }
    if (Button({cx - 140, cy - 30, 280, 50}, "Cases & Inventory")) game.menu = MENU_HUB_CASES;
    if (Button({cx - 140, cy + 30, 280, 50}, "Multiplayer")) game.menu = MENU_HUB_MP;
    if (Button({cx - 140, cy + 90, 280, 50}, "Settings")) game.menu = MENU_HUB_SETTINGS;
    if (Button({cx - 140, cy + 150, 280, 50}, "Quit Game", true, {120, 40, 40, 255})) { SaveProfile(); game.quit = true; }
    TextC(UiPadMode() ? "A select   B resume" : "ESC to resume", cx, cy + 216, 14, GRAY);
}
