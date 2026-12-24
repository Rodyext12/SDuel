#include "Menus.hpp"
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
    Menu ids[] = {MENU_HUB_CASES, MENU_HUB_INV, MENU_HUB_MP, MENU_HUB_SETTINGS};
    for (int i = 0; i < 4; i++) {
        Rectangle r{340.f + i * 170, 20, 160, 44};
        if (Button(r, tabs[i], true, game.menu == ids[i] ? Color{90, 70, 30, 255} : Color{45, 50, 70, 255})) game.menu = ids[i];
    }
    DrawText("TAB / ESC to close", sw - 220, 62, 14, GRAY);
}

void MenuCases(int sw, int sh) {
    const int COST = 150;
    for (int w = 0; w < 2; w++) {
        Rectangle box{60.f + w * (sw / 2.f - 30), 110, sw / 2.f - 90, 250};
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
    Rectangle res{sw / 2.f - 260, 390, 520, (float)sh - 420};
    if (game.caseRollT >= 0) {
        game.caseRollT += GetFrameTime();
        // Flicker through random skins, slowing down, then reveal.
        float dur = 2.2f;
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
    float cardW = 220, cardH = 100;
    Rectangle area{30, 130, (float)cols * 230, (float)sh - 150};
    float wheel = GetMouseWheelMove();
    if (CheckCollisionPointRec(GetMousePosition(), area)) game.invScroll -= wheel * 60;
    int rows = ((int)inv.size() + cols - 1) / cols;
    game.invScroll = Clamp(game.invScroll, 0, std::max(0.f, rows * 110.f - area.height));
    BeginScissorMode((int)area.x, (int)area.y, (int)area.width, (int)area.height);
    for (int i = 0; i < (int)inv.size(); i++) {
        Rectangle r{area.x + (i % cols) * 230, area.y + (i / cols) * 110 - game.invScroll, cardW, cardH};
        bool eq = profile.equipped[CATALOG[inv[i].cat].weapon] == i;
        DrawSkinCard(inv[i], r, game.invSel == i, eq);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), r) &&
            CheckCollisionPointRec(GetMousePosition(), area))
            game.invSel = i;
    }
    EndScissorMode();
    if (inv.empty()) DrawText("No skins yet. Win matches for coins and open cases!", 40, 150, 20, GRAY);

    // Right-hand panel with the selected skin's details
    Rectangle det{(float)sw - 370, 130, 340, (float)sh - 150};
    DrawRectangleRounded(det, 0.04f, 6, {28, 30, 45, 255});
    if (game.invSel >= 0 && game.invSel < (int)inv.size()) {
        Skin s = inv[game.invSel];
        const SkinDef& d = CATALOG[s.cat];
        int w = d.weapon;
        DrawText(d.name, (int)det.x + 16, (int)det.y + 14, 26, RARITY_COLOR[d.rarity]);
        DrawSkinPreview(&s, w, {det.x + 16, det.y + 54, det.width - 32, 70});
        int y = (int)det.y + 140;
        DrawText(TextFormat("Weapon:    %s", WEAPON_NAME[w]), (int)det.x + 16, y, 18, WHITE); y += 26;
        DrawText(TextFormat("Rarity:    %s", RARITY_NAME[d.rarity]), (int)det.x + 16, y, 18, RARITY_COLOR[d.rarity]); y += 26;
        DrawText(TextFormat("Condition: %s", ConditionName(s.wear)), (int)det.x + 16, y, 18, WHITE); y += 26;
        DrawText(TextFormat("Wear:      %.4f", s.wear), (int)det.x + 16, y, 18, WHITE); y += 26;
        DrawText(TextFormat("Pattern:   #%d", s.pattern), (int)det.x + 16, y, 18, WHITE); y += 40;
        bool eq = profile.equipped[w] == game.invSel;
        if (Button({det.x + 16, (float)y, det.width - 32, 40}, eq ? "Unequip" : "Equip", true, {40, 80, 130, 255})) {
            profile.equipped[w] = eq ? -1 : game.invSel; SaveProfile();
        }
        y += 50;
        auto removeSel = [&]() {
            int idx = game.invSel;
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
            std::string code = MakeTradeCode(s);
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
    DrawText(TextFormat("Record: %d wins / %d losses", profile.wins, profile.losses), x, y, 22, LIGHTGRAY);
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
    Rectangle box{sw / 2.f + 40, 110, sw / 2.f - 80, 400};
    DrawRectangleRounded(box, 0.05f, 6, {28, 30, 45, 255});
    int bx = (int)box.x + 20, by2 = (int)box.y + 16;
    DrawText("SENSITIVITY COACH", bx, by2, 24, {170, 200, 255, 255});
    DrawText("Play matches normally. Each time you flick onto an enemy, the coach\n"
             "checks whether you overshot or undershot, then recommends a sensitivity.",
             bx, by2 + 34, 14, LIGHTGRAY);
    DrawText(TextFormat("Matches analyzed: %d / %d     Flicks measured: %d", std::min(profile.coachMatches, COACH_MATCHES),
                        COACH_MATCHES, (int)profile.sensSamples.size()),
             bx, by2 + 84, 18, WHITE);
    float rec;
    if (CoachResult(rec)) {
        float diff = (profile.sens / rec - 1.f) * 100.f;  // + means you overshoot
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
