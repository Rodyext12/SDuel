#include "Lobby.hpp"
#include "../core/Utils.hpp"
#include "../game/Fighter.hpp"
#include "../game/Game.hpp"
#include "../game/PlayerInput.hpp"
#include "../range/Range.hpp"
#include "../render/Scene.hpp"
#include "../save/Profile.hpp"
#include "../ui/MultiplayerMenu.hpp"
#include "../ui/Widgets.hpp"
#include "../world/World.hpp"

void UpdateLobby(float dt) {
    if (game.menu == MENU_ROOM) { return; }
    const bool pad = IsGamepadAvailable(0);
    const bool start = pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT);
    const bool select = pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_LEFT);
    if (game.menu == MENU_PAUSE) {  // the lobby's pause menu: Esc, Start or B closes it
        if (UiBack() || start) { game.menu = MENU_NONE; DisableCursor(); }
        return;
    }
    if (game.menu != MENU_NONE) {   // Cases / Inventory / Multiplayer / Settings
        if (MenuMultiplayerPopupOpen()) { return; }  // Esc/B closes the popup first
        if (IsKeyPressed(KEY_TAB) || UiBack() || start || select) {
            game.menu = MENU_NONE;
            DisableCursor();
            SaveProfile();
        }
        return;
    }
    if (IsKeyPressed(KEY_ESCAPE) || start) {
        game.menu = MENU_PAUSE;
        EnableCursor();
        return;
    }
    if (IsKeyPressed(KEY_TAB) || select) {
        game.menu = MENU_HUB_CASES;
        EnableCursor();
        return;
    }
    Fighter& me = game.f[0];
    PlayerLook(me);
    PlayerMove(me, dt, false);
    int on = -1;
    for (size_t i = 0; i < pads.size(); i++)
        if (Vector2Distance({me.pos.x, me.pos.z}, {pads[i].pos.x, pads[i].pos.z}) < 1.15f && me.pos.y < 0.5f)  {on = (int)i; }
    if (on != game.padIndex) { game.padIndex = on; game.padT = 2.f; }
    if (on >= 0) {
        game.padT -= dt;
        if (game.padT <= 0) {
            if (pads[on].perTeam == 0) { StartRange(); }
            else { StartMatch(pads[on].perTeam, pads[on].ffa); }
        }
    }
}

void DrawLobby3D(Camera3D& cam) {
    BeginMode3D(cam);
    DrawWorld();
    const float t = (float)GetTime();
    for (size_t i = 0; i < pads.size(); i++) {
        const Pad& p = pads[i];
        const bool active = (int)i == game.padIndex;
        DrawCylinder(p.pos, 1.3f, 1.3f, 0.05f, 40, {52, 58, 78, 255});
        const float glow = active ? 1.f : 0.72f + 0.08f * sinf(t * 2.f + i);
        DrawCylinder({p.pos.x, 0.05f, p.pos.z}, 1.1f, 1.1f, 0.04f, 40, Shade(p.col, glow));
        DrawCubeS({p.pos.x, 3.62f, LOBBY_R - 0.12f}, 2.6f, 0.12f, 0.18f, p.col);   // color strip on the sign
        if (active) {
            DrawCylinder({p.pos.x, 0.09f, p.pos.z}, 1.1f, 1.1f, 0.1f + 2.4f * (1.f - game.padT / 2.f), 40, Fade(p.col, 0.2f));
        }
    }
    EndMode3D();
}

void DrawLobbyHUD(Camera3D& cam, int sw, int sh) {
    for (size_t i = 0; i < pads.size(); i++) {
        const Pad& pd = pads[i];
        const Vector3 lp = {pd.pos.x, 2.95f, LOBBY_R - 0.3f};
        if (Vector3DotProduct(Vector3Subtract(lp, cam.position), Vector3Subtract(cam.target, cam.position)) <= 0) { continue; }
        const Vector2 s = GetWorldToScreen(lp, cam);
        TextC(pd.label, s.x, s.y - 16, 24, WHITE);
        TextC(pd.ffa ? "6 PLAYERS" : pd.perTeam == 0 ? "SENS TEST" : TextFormat("%d VS %d", pd.perTeam, pd.perTeam), s.x, s.y + 12, 11, pd.col);
    }
    TextC("SNIPER DUELS", 120, 18, 28, {255, 200, 60, 255});
    DrawRectangleRounded({(float)sw - 190, 16, 170, 36}, 0.5f, 8, {20, 22, 30, 200});
    TextC(TextFormat("%d COINS", profile.coins), sw - 105.f, 26, 18, GOLD);
    const char* hint = IsGamepadAvailable(0) ?    "WALK ONTO A PAD TO QUEUE     START  PAUSE     SELECT  MENU"
                                                : "WALK ONTO A PAD TO QUEUE     ESC  PAUSE     TAB  CASES / INVENTORY / SETTINGS";
    const float hw = (float)MeasureText(hint, 14) + 40;
    DrawRectangleRounded({sw / 2.f - hw / 2, sh - 52.f, hw, 32}, 0.5f, 8, {20, 22, 30, 190});
    TextC(hint, sw / 2.f, sh - 43.f, 14, WHITE);
    if (game.padIndex >= 0) {
        const Pad& pd = pads[game.padIndex];
        DrawRectangleRounded({sw / 2.f - 150, sh / 2.f + 50, 300, 62}, 0.3f, 8, {20, 22, 30, 210});
        TextC(TextFormat("JOINING %s", pd.label), sw / 2.f, sh / 2.f + 60, 22, WHITE);
        DrawRectangleRounded({sw / 2.f - 120, sh / 2.f + 92, 240, 8}, 1.f, 6, {60, 64, 80, 255});
        DrawRectangleRounded({sw / 2.f - 120, sh / 2.f + 92, 240 * (1.f - game.padT / 2.f), 8}, 1.f, 6, pd.col);
    }
    DrawCircle(sw / 2, sh / 2, 3.2f, Fade(BLACK, 0.4f));
    DrawCircle(sw / 2, sh / 2, 2.2f, WHITE);
}
