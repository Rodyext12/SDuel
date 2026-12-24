#include "Menus.hpp"
#include "../core/Version.hpp"
#include "../game/PlayerInput.hpp"
#include "../game/Game.hpp"
#include "../range/Range.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"
#include "Widgets.hpp"

void DrawHubTabs(int sw) {
    DrawRectangle(0, 0, sw, GetScreenHeight(), {10, 12, 20, 235});
    DrawText("SNIPER DUELS", 30, 22, 34, {255, 200, 60, 255});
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

void MenuCases(int sw, int sh) {
    const int COST = 150;
    for (int w = 0; w < 2; w++) {
        const Rectangle box{60.f + w * (sw / 2.f - 30), 110, sw / 2.f - 90, 250};
        DrawRectangleRounded(box, 0.06f, 6, {28, 30, 45, 255});
        DrawText(w == 0 ? "SNIPER CASE" : "KNIFE CASE", (int)box.x + 20, (int)box.y + 16, 28, WHITE);
        int y = (int)box.y + 60;
        for (int r = 0; r < 4; r++) {
            const char* odds[] = {"70%", "22%", "7%", "1%"};
            DrawText(TextFormat("%-10s %s", RARITY_NAME[r], odds[r]), (int)box.x + 24, y, 18, RARITY_COLOR[r]);
            y += 26;
        }
        DrawText("Random pattern #0-999 + random wear", (int)box.x + 24, y + 8, 14, GRAY);
        if (Button({box.x + 20, box.y + box.height - 64, box.width - 40, 46}, TextFormat("OPEN (%d coins)", COST),
                   profile.coins >= COST && game.caseRollT < 0, {40, 90, 50, 255})) {
            profile.coins -= COST;
            game.caseWeapon = w;
            game.caseResult = RollSkin(w);
            game.caseRollT = 0;
            game.caseHasResult = false;
            SaveProfile();
        }
    }
    const Rectangle res{sw / 2.f - 260, 390, 520, (float)sh - 420};
    if (game.caseRollT >= 0) {
        game.caseRollT += GetFrameTime();
        // Flicker through random skins, slowing down, then reveal.
        const float dur = 2.2f;
        if (game.caseRollT < dur) {
            static Skin flick{}; static float next = 0;
            if (game.caseRollT >= next) { flick = RollSkin(game.caseWeapon); next = game.caseRollT + 0.04f + game.caseRollT * game.caseRollT * 0.05f; }
            DrawSkinCard(flick, {res.x + 110, res.y + 20, 300, 100}, false, false);
            DrawTextCentered("Rolling...", sw / 2, (int)res.y + 140, 22, LIGHTGRAY);
        } else {
            profile.inv.push_back(game.caseResult);
            SaveProfile();
            game.caseRollT = -1;
            game.caseHasResult = true;
        }
    }
    if (game.caseHasResult) {
        const Skin& s = game.caseResult;
        const SkinDef& d = CATALOG[s.cat];
        DrawRectangleRounded(res, 0.05f, 6, {28, 30, 45, 255});
        DrawRectangleRoundedLinesEx(res, 0.05f, 6, 3, RARITY_COLOR[d.rarity]);
        DrawTextCentered(TextFormat("%s  |  %s", WEAPON_NAME[d.weapon], d.name), sw / 2, (int)res.y + 16, 28, RARITY_COLOR[d.rarity]);
        DrawSkinPreview(&s, d.weapon, {res.x + 60, res.y + 56, res.width - 120, 80});
        DrawTextCentered(TextFormat("%s  -  %s", RARITY_NAME[d.rarity], ConditionName(s.wear)), sw / 2, (int)res.y + 150, 20, WHITE);
        DrawTextCentered(TextFormat("Wear %.4f   Pattern #%d   Value %d coins", s.wear, s.pattern, SellValue(s)), sw / 2, (int)res.y + 178, 16, LIGHTGRAY);
    }
}

void MenuInventory(int sw, int sh) {
    auto& inv = profile.inv;
    DrawText(TextFormat("%d skins", (int)inv.size()), 40, 84, 18, LIGHTGRAY);
    if (Button({(float)sw - 380, 80, 340, 36}, "Import trade code from clipboard")) {
        const char* clip = GetClipboardText();
        Skin s;
        if (clip && ParseTradeCode(clip, s)) { inv.push_back(s); SaveProfile(); Toast(std::string("Received: ") + CATALOG[s.cat].name); }
        else Toast("No valid trade code on clipboard");
    }
    const int cols = std::max(1, (sw - 420) / 230);
    const float cardW = 220, cardH = 100;
    const Rectangle area{30, 130, (float)cols * 230, (float)sh - 150};
    const float wheel = GetMouseWheelMove();
    if (CheckCollisionPointRec(GetMousePosition(), area)) game.invScroll -= wheel * 60;
    const int rows = ((int)inv.size() + cols - 1) / cols;
    game.invScroll = Clamp(game.invScroll, 0, std::max(0.f, rows * 110.f - area.height));
    BeginScissorMode((int)area.x, (int)area.y, (int)area.width, (int)area.height);
    for (int i = 0; i < (int)inv.size(); i++) {
        const Rectangle r{area.x + (i % cols) * 230, area.y + (i / cols) * 110 - game.invScroll, cardW, cardH};
        const bool eq = profile.equipped[CATALOG[inv[i].cat].weapon] == i;
        DrawSkinCard(inv[i], r, game.invSel == i, eq);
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
    if (inv.empty()) DrawText("No skins yet. Win matches for coins and open cases!", 40, 150, 20, GRAY);

    // Right-hand panel with the selected skin's details
    const Rectangle det{(float)sw - 370, 130, 340, (float)sh - 150};
    DrawRectangleRounded(det, 0.04f, 6, {28, 30, 45, 255});
    if (game.invSel >= 0 && game.invSel < (int)inv.size()) {
        const Skin s = inv[game.invSel];
        const SkinDef& d = CATALOG[s.cat];
        const int w = d.weapon;
        DrawText(d.name, (int)det.x + 16, (int)det.y + 14, 26, RARITY_COLOR[d.rarity]);
        DrawSkinPreview(&s, w, {det.x + 16, det.y + 54, det.width - 32, 70});
        int y = (int)det.y + 140;
        DrawText(TextFormat("Weapon:    %s", WEAPON_NAME[w]), (int)det.x + 16, y, 18, WHITE); y += 26;
        DrawText(TextFormat("Rarity:    %s", RARITY_NAME[d.rarity]), (int)det.x + 16, y, 18, RARITY_COLOR[d.rarity]); y += 26;
        DrawText(TextFormat("Condition: %s", ConditionName(s.wear)), (int)det.x + 16, y, 18, WHITE); y += 26;
        DrawText(TextFormat("Wear:      %.4f", s.wear), (int)det.x + 16, y, 18, WHITE); y += 26;
        DrawText(TextFormat("Pattern:   #%d", s.pattern), (int)det.x + 16, y, 18, WHITE); y += 40;
        const bool eq = profile.equipped[w] == game.invSel;
        if (Button({det.x + 16, (float)y, det.width - 32, 40}, eq ? "Unequip" : "Equip", true, {40, 80, 130, 255})) {
            profile.equipped[w] = eq ? -1 : game.invSel; SaveProfile();
        }
        y += 50;
        auto removeSel = [&]() {
            const int idx = game.invSel;
            inv.erase(inv.begin() + idx);
            for (int k = 0; k < 2; k++) {
                if (profile.equipped[k] == idx) profile.equipped[k] = -1;
                else if (profile.equipped[k] > idx) profile.equipped[k]--;
            }
            game.invSel = -1;
            SaveProfile();
        };
        if (Button({det.x + 16, (float)y, det.width - 32, 40}, TextFormat("Sell (+%d coins)", SellValue(s)), true, {120, 70, 30, 255})) {
            profile.coins += SellValue(s); removeSel(); Toast("Sold!");
            return;
        }
        y += 50;
        if (Button({det.x + 16, (float)y, det.width - 32, 40}, "Trade away (copy code)", true, {90, 40, 110, 255})) {
            const std::string code = MakeTradeCode(s);
            SetClipboardText(code.c_str());
            removeSel();
            Toast("Code copied: " + code + "  - send it to your friend");
            return;
        }
        DrawText("Trading removes the skin and copies a code.\nYour friend imports it on their game.", (int)det.x + 16, y + 52, 13, GRAY);
    } else {
        DrawText("Select a skin", (int)det.x + 16, (int)det.y + 16, 20, GRAY);
    }
}

// Both sticks as circles: the shaded ring is the deadzone, the dot is where the stick is right now.
// With the stick let go, a dot that sits off-centre is drift; raise the deadzone until it stays inside the ring.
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
    DrawText("Let go of both sticks. If a dot sits\noutside the yellow ring, that's stick\ndrift: press + until it's inside.\nYellow = ignored, green = counts.",
             x + 250, y + 12, 14, GRAY);
}

void MenuSettings(int sw) {
    int x = 60, y = 120;
    DrawText(TextFormat("Mouse sensitivity: %.2f", profile.sens * 1000), x, y, 24, WHITE);
    if (Button({(float)x + 380, (float)y - 6, 50, 36}, "-")) profile.sens = std::max(0.0005f, profile.sens - 0.00025f);
    if (Button({(float)x + 440, (float)y - 6, 50, 36}, "+")) profile.sens = std::min(0.01f, profile.sens + 0.00025f);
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
    if (Button({(float)x + 380, (float)y - 6, 50, 36}, "-")) { profile.deadzone = std::max(0.f, profile.deadzone - 0.05f); SaveProfile(); }
    if (Button({(float)x + 440, (float)y - 6, 50, 36}, "+")) { profile.deadzone = std::min(0.4f, profile.deadzone + 0.05f); SaveProfile(); }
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
    DrawText("Or test it right now in the shooting range: 20 targets, one flick each.", bx, by2 + 246, 14, LIGHTGRAY);
    if (Button({box.x + 20, (float)by2 + 270, 260, 40}, "Open shooting range", true, {40, 110, 100, 255})) {
        SaveProfile();
        StartRange();
    }
    if (Button({box.x + box.width - 160, (float)by2 + 190, 140, 40}, "Reset data", true, {110, 45, 45, 255})) {
        profile.sensSamples.clear();
        profile.coachMatches = 0;
        SaveProfile();
        Toast("Sensitivity coach data cleared");
    }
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
