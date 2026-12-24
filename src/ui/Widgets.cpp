#include "Widgets.hpp"
#include "../core/Utils.hpp"

void DrawSkinPreview(const Skin* s, int weapon, Rectangle r) {
    const int CX = 48, CY = 8;
    float cw = r.width / CX, ch = r.height / CY;
    for (int x = 0; x < CX; x++)
        for (int y = 0; y < CY; y++) {
            float u = x / float(CX - 1), v = y / float(CY - 1);
            // Is this cell part of the weapon's outline?
            bool on;
            if (weapon == W_SNIPER) {
                on = (y >= 3 && y <= 5 && x >= 8 && x <= 40) ||       // body
                     (y == 4 && x < 8) ||                              // barrel
                     (y >= 1 && y <= 2 && x >= 18 && x <= 30) ||       // scope
                     (y >= 3 && y <= 7 && x >= 38) ||                  // stock
                     (y >= 6 && x >= 22 && x <= 25);                    // mag
            } else {
                float bladeTop = 2 + (1 - u) * 0;
                on = (x < 30 && y >= (int)bladeTop + (x < 6 ? (6 - x) / 2 : 0) && y <= 5) || (x >= 30 && x <= 31 && y >= 1 && y <= 6) ||
                     (x > 31 && y >= 3 && y <= 5);
            }
            if (!on) continue;
            Color c = (weapon == W_SNIPER && ((y == 4 && x < 8) || (y >= 1 && y <= 2 && x >= 18 && x <= 30)))
                          ? Color{30, 30, 34, 255}
                      : (weapon == W_KNIFE && x > 31) ? Color{60, 45, 35, 255}
                      : SkinColorAt(s, weapon, 1 - u, v);
            DrawRectangle((int)(r.x + x * cw), (int)(r.y + y * ch), (int)ceilf(cw), (int)ceilf(ch), c);
        }
}

bool Button(Rectangle r, const char* text, bool enabled, Color base) {
    Vector2 m = GetMousePosition();
    bool hover = enabled && CheckCollisionPointRec(m, r);
    Color c = !enabled ? Color{40, 40, 45, 255} : hover ? Shade(base, 1.4f) : base;
    DrawRectangleRounded(r, 0.25f, 6, c);
    DrawRectangleRoundedLinesEx(r, 0.25f, 6, 2, hover ? WHITE : Shade(base, 1.8f));
    int fs = 20;
    int tw = MeasureText(text, fs);
    DrawText(text, (int)(r.x + (r.width - tw) / 2), (int)(r.y + (r.height - fs) / 2), fs, enabled ? WHITE : GRAY);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

void DrawTextCentered(const char* t, int cx, int y, int fs, Color c) {
    DrawText(t, cx - MeasureText(t, fs) / 2, y, fs, c);
}

void DrawSkinCard(const Skin& s, Rectangle r, bool selected, bool equipped) {
    const SkinDef& d = CATALOG[s.cat];
    DrawRectangleRounded(r, 0.1f, 6, selected ? Color{60, 65, 95, 255} : Color{32, 35, 50, 255});
    DrawRectangle((int)r.x, (int)(r.y + r.height - 5), (int)r.width, 5, RARITY_COLOR[d.rarity]);
    DrawSkinPreview(&s, d.weapon, {r.x + 10, r.y + 10, r.width - 20, 40});
    DrawText(d.name, (int)r.x + 8, (int)r.y + 56, 16, WHITE);
    DrawText(TextFormat("%s | %s", WEAPON_NAME[d.weapon], ConditionName(s.wear)), (int)r.x + 8, (int)r.y + 75, 12, LIGHTGRAY);
    if (equipped) DrawText("EQUIPPED", (int)(r.x + r.width - 72), (int)r.y + 6, 12, GREEN);
    if (selected) DrawRectangleRoundedLinesEx(r, 0.1f, 6, 2, WHITE);
}

void TextC(const char* t, float cx, float y, int fs, Color c, float spacing) {
    if (spacing < 0) spacing = fs / 10.f;
    Font f = GetFontDefault();
    Vector2 m = MeasureTextEx(f, t, (float)fs, spacing);
    Color sh = Fade(BLACK, 0.55f * c.a / 255.f);
    for (int k = 0; k < 4; k++)
        DrawTextEx(f, t, {cx - m.x / 2 + (k == 0 ? 1.f : k == 1 ? -1.f : 0.f), y + (k == 2 ? 1.f : k == 3 ? -1.f : 0.f)}, (float)fs, spacing, sh);
    DrawTextEx(f, t, {cx - m.x / 2 + 1.5f, y + 2}, (float)fs, spacing, sh);
    DrawTextEx(f, t, {cx - m.x / 2, y}, (float)fs, spacing, c);
}

int tbFocus = 0;

bool TextBox(Rectangle r, std::string& s, int maxLen, int id, bool codeChars) {
    auto allowed = [&](int c) { return c < 128 && (isalnum(c) || c == '_' || (codeChars && (c == '-' || c == '.' || c == ':'))); };
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (CheckCollisionPointRec(GetMousePosition(), r)) tbFocus = id;
        else if (tbFocus == id) tbFocus = 0;
    }
    bool focus = tbFocus == id;
    if (focus) {
        int c;
        while ((c = GetCharPressed()) > 0) if ((int)s.size() < maxLen && allowed(c)) s += (char)c;
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !s.empty()) s.pop_back();
        if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V)) {
            const char* clip = GetClipboardText();
            if (clip) for (const char* p = clip; *p && (int)s.size() < maxLen; p++) if (allowed((unsigned char)*p)) s += *p;
        }
    }
    DrawRectangleRounded(r, 0.2f, 6, focus ? Color{50, 56, 80, 255} : Color{36, 40, 58, 255});
    DrawRectangleRoundedLinesEx(r, 0.2f, 6, 2, focus ? Color{120, 160, 255, 255} : Color{70, 76, 100, 255});
    DrawText(s.c_str(), (int)r.x + 12, (int)(r.y + (r.height - 20) / 2), 20, WHITE);
    if (focus && fmodf((float)GetTime(), 1.f) < 0.5f)
        DrawRectangle((int)r.x + 14 + MeasureText(s.c_str(), 20), (int)(r.y + (r.height - 22) / 2), 2, 22, WHITE);
    return focus && IsKeyPressed(KEY_ENTER);
}
