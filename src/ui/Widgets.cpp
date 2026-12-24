#include "Widgets.hpp"
#include "../core/Utils.hpp"

void DrawSkinPreview(const Skin* s, int weapon, Rectangle r) {
    const int CX = 48, CY = 8;
    const float cw = r.width / CX, ch = r.height / CY;
    for (int x = 0; x < CX; x++)
        for (int y = 0; y < CY; y++) {
            const float u = x / float(CX - 1), v = y / float(CY - 1);
            // Is this cell part of the weapon's outline?
            bool on;
            if (weapon == W_SNIPER) {
                on = (y >= 3 && y <= 5 && x >= 8 && x <= 40) ||       // body
                     (y == 4 && x < 8) ||                              // barrel
                     (y >= 1 && y <= 2 && x >= 18 && x <= 30) ||       // scope
                     (y >= 3 && y <= 7 && x >= 38) ||                  // stock
                     (y >= 6 && x >= 22 && x <= 25);                    // mag
            } else {
                const float bladeTop = 2 + (1 - u) * 0;
                on = (x < 30 && y >= (int)bladeTop + (x < 6 ? (6 - x) / 2 : 0) && y <= 5) || (x >= 30 && x <= 31 && y >= 1 && y <= 6) ||
                     (x > 31 && y >= 3 && y <= 5);
            }
            if (!on) continue;
            const Color c = (weapon == W_SNIPER && ((y == 4 && x < 8) || (y >= 1 && y <= 2 && x >= 18 && x <= 30)))
                          ? Color{30, 30, 34, 255}
                      : (weapon == W_KNIFE && x > 31) ? Color{60, 45, 35, 255}
                      : SkinColorAt(s, weapon, 1 - u, v);
            DrawRectangle((int)(r.x + x * cw), (int)(r.y + y * ch), (int)ceilf(cw), (int)ceilf(ch), c);
        }
}

// --- Controller support for menus ---
static std::vector<Rectangle> uiLast, uiNow;  // clickable areas drawn last frame / this frame
static Rectangle uiFocus{};
static bool uiHasFocus = false, uiPad = false, uiActivate = false, uiCursorWasHidden = false;
static int uiStickDir = -1;
static float uiRepeatT = 0;

static Vector2 Center(Rectangle r) { return {r.x + r.width / 2, r.y + r.height / 2}; }
static bool SameRect(Rectangle a, Rectangle b) { return fabsf(a.x - b.x) < 1 && fabsf(a.y - b.y) < 1 && fabsf(a.width - b.width) < 1; }
static bool PadPressed(int b) { return IsGamepadAvailable(0) && IsGamepadButtonPressed(0, b); }

// The nearest clickable area in a direction (0 up, 1 down, 2 left, 3 right).
static bool UiStep(int dir) {
    const Vector2 c = Center(uiFocus);
    float best = 1e9f;
    int pick = -1;
    for (int i = 0; i < (int)uiLast.size(); i++) {
        if (SameRect(uiLast[i], uiFocus)) continue;
        const Vector2 o = Center(uiLast[i]);
        const float dx = o.x - c.x, dy = o.y - c.y;
        const float along = dir == 0 ? -dy : dir == 1 ? dy : dir == 2 ? -dx : dx;
        const float side = (dir < 2) ? fabsf(dx) : fabsf(dy);
        if (along <= 4) continue;           // not in that direction
        const float score = along + side * 2.5f;  // prefer things straight ahead over things off to the side
        if (score < best) { best = score; pick = i; }
    }
    if (pick < 0) return false;
    uiFocus = uiLast[pick];
    return true;
}

void UiBeginFrame() {
    uiLast = uiNow;
    uiNow.clear();
    uiActivate = false;
    // Which input was used last?
    const bool cursorHidden = IsCursorHidden();
    const Vector2 md = GetMouseDelta();
    if (!cursorHidden && cursorHidden == uiCursorWasHidden && (fabsf(md.x) + fabsf(md.y) > 3 || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))) uiPad = false;
    uiCursorWasHidden = cursorHidden;
    if (!IsGamepadAvailable(0)) { uiPad = false; return; }

    int dir = -1;
    if (PadPressed(GAMEPAD_BUTTON_LEFT_FACE_UP)) dir = 0;
    else if (PadPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN)) dir = 1;
    else if (PadPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT)) dir = 2;
    else if (PadPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) dir = 3;
    // Left stick: one step when pushed, then repeats while held.
    const float sx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X), sy = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
    const int sdir = fabsf(sx) < 0.6f && fabsf(sy) < 0.6f ? -1 : fabsf(sy) > fabsf(sx) ? (sy < 0 ? 0 : 1) : (sx < 0 ? 2 : 3);
    uiRepeatT -= GetFrameTime();
    if (sdir < 0) uiStickDir = -1;
    else if (sdir != uiStickDir) { dir = sdir; uiStickDir = sdir; uiRepeatT = 0.35f; }
    else if (uiRepeatT <= 0) { dir = sdir; uiRepeatT = 0.12f; }

    const bool any = dir >= 0 || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) ||
               PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT) || PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1) || PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1);
    if (any) uiPad = true;
    if (!uiPad || uiLast.empty()) return;

    // Keep the highlight on something that's actually on screen. Start on the first thing below the tab bar.
    bool found = false;
    for (auto& r : uiLast) if (SameRect(r, uiFocus)) found = true;
    if (!uiHasFocus || !found) {
        uiFocus = uiLast[0];
        for (auto& r : uiLast) if (r.y > 80) { uiFocus = r; break; }
        uiHasFocus = true;
        if (dir >= 0) dir = -1;  // the first press just shows where you are
    }
    if (dir >= 0) UiStep(dir);
    uiActivate = PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
}

bool UiPadMode() { return uiPad; }
bool UiBack() { return IsKeyPressed(KEY_ESCAPE) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT); }
bool UiTabLeft() { return PadPressed(GAMEPAD_BUTTON_LEFT_TRIGGER_1); }
bool UiTabRight() { return PadPressed(GAMEPAD_BUTTON_RIGHT_TRIGGER_1); }
bool UiFocused(Rectangle r) { return uiPad && uiHasFocus && SameRect(r, uiFocus); }

bool UiPick(Rectangle r) {
    uiNow.push_back(r);
    const bool mouse = !uiPad && CheckCollisionPointRec(GetMousePosition(), r) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    return mouse || (UiFocused(r) && uiActivate);
}

bool Button(Rectangle r, const char* text, bool enabled, Color base) {
    const Vector2 m = GetMousePosition();
    if (enabled) uiNow.push_back(r);
    const bool focused = enabled && UiFocused(r);
    const bool hover = enabled && ((!uiPad && CheckCollisionPointRec(m, r)) || focused);
    const Color c = !enabled ? Color{40, 40, 45, 255} : hover ? Shade(base, 1.4f) : base;
    DrawRectangleRounded(r, 0.25f, 6, c);
    DrawRectangleRoundedLinesEx(r, 0.25f, 6, 2, hover ? WHITE : Shade(base, 1.8f));
    const int fs = 20;
    const int tw = MeasureText(text, fs);
    DrawText(text, (int)(r.x + (r.width - tw) / 2), (int)(r.y + (r.height - fs) / 2), fs, enabled ? WHITE : GRAY);
    if (focused) DrawRectangleRoundedLinesEx({r.x - 3, r.y - 3, r.width + 6, r.height + 6}, 0.25f, 6, 2, {255, 210, 90, 255});
    return (enabled && !uiPad && CheckCollisionPointRec(m, r) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || (focused && uiActivate);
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
    const Font f = GetFontDefault();
    const Vector2 m = MeasureTextEx(f, t, (float)fs, spacing);
    const Color sh = Fade(BLACK, 0.55f * c.a / 255.f);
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
    const bool focus = tbFocus == id;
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
