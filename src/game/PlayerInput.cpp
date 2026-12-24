#include "PlayerInput.hpp"
#include "../core/Utils.hpp"
#include "Combat.hpp"
#include "Game.hpp"
#include "../render/ViewModel.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"

Vector2 PadStickRaw(bool right) {
    if (!IsGamepadAvailable(0)) return {0, 0};
    return {GetGamepadAxisMovement(0, right ? GAMEPAD_AXIS_RIGHT_X : GAMEPAD_AXIS_LEFT_X),
            GetGamepadAxisMovement(0, right ? GAMEPAD_AXIS_RIGHT_Y : GAMEPAD_AXIS_LEFT_Y)};
}

Vector2 PadStick(bool right) {
    const Vector2 v = PadStickRaw(right);
    const float len = sqrtf(v.x * v.x + v.y * v.y), dz = profile.deadzone;
    if (len <= dz || len < 1e-4f) return {0, 0};
    // Round (radial) deadzone, so diagonals aren't cut off, rescaled so it starts from 0 at the edge.
    const float scaled = std::min((len - dz) / (1.f - dz), 1.f);
    return {v.x / len * scaled, v.y / len * scaled};
}

void PlayerLook(Fighter& p) {
    if (game.inputBlocked) return;
    const float zoom = game.screen == SCR_LOBBY ? 1.f : (p.weapon == W_SNIPER ? Lerp(view.fov / 78.f, 0.27f, Smooth(p.scopeT)) : view.fov / 78.f);
    const Vector2 md = GetMouseDelta();
    p.yaw -= md.x * profile.sens * zoom;
    p.pitch -= md.y * profile.sens * zoom;
    if (IsGamepadAvailable(0)) {
        const float dt = GetFrameTime();
        const Vector2 look = PadStick(true);
        p.yaw -= look.x * 3.2f * dt * zoom;
        p.pitch -= look.y * 2.4f * dt * zoom;
    }
    p.pitch = Clamp(p.pitch, -1.5f, 1.5f);
}

void PlayerMove(Fighter& p, float dt, bool frozen) {
    Vector3 wish{0, 0, 0};
    const Vector3 fw = FlatForward(p.yaw), rt = FlatRight(p.yaw);
    if (IsKeyDown(KEY_W)) wish = Vector3Add(wish, fw);
    if (IsKeyDown(KEY_S)) wish = Vector3Subtract(wish, fw);
    if (IsKeyDown(KEY_D)) wish = Vector3Add(wish, rt);
    if (IsKeyDown(KEY_A)) wish = Vector3Subtract(wish, rt);
    bool jump = IsKeyDown(KEY_SPACE);
    bool crouch = IsKeyDown(KEY_C) || IsKeyDown(KEY_LEFT_CONTROL);
    if (IsGamepadAvailable(0)) {
        const Vector2 move = PadStick(false);
        wish = Vector3Add(wish, Vector3Scale(rt, move.x));
        wish = Vector3Subtract(wish, Vector3Scale(fw, move.y));
        jump = jump || IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        crouch = crouch || IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    }
    if (Vector3Length(wish) > 1) wish = Vector3Normalize(wish);
    if (frozen || game.inputBlocked) { wish = {0, 0, 0}; jump = false; crouch = false; }
    MoveFighter(p, wish, jump, crouch, dt);
}

void PlayerCombat(Fighter& p, bool frozen) {
    if (game.inputBlocked) { p.wantScope = false; return; }
    const bool pad = IsGamepadAvailable(0);
    if (IsKeyPressed(KEY_ONE)) SwapWeapon(p, W_SNIPER);
    if (IsKeyPressed(KEY_TWO)) SwapWeapon(p, W_KNIFE);
    if (IsKeyPressed(KEY_F) && p.reloadT <= 0 && p.scopeT < 0.05f && p.swingT <= 0) view.inspectT = 2.2f;
    if (IsKeyPressed(KEY_Q) || GetMouseWheelMove() != 0 || (pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP)))
        SwapWeapon(p, p.weapon == W_SNIPER ? W_KNIFE : W_SNIPER);
    if ((IsKeyPressed(KEY_R) || (pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT))) &&
        p.weapon == W_SNIPER && p.ammo < MAG_SIZE && p.reloadT <= 0)
        p.reloadT = RELOAD_TIME;
    const bool fire = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || (pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_2));
    const bool alt = IsMouseButtonDown(MOUSE_BUTTON_RIGHT) || (pad && IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_TRIGGER_2));
    const bool altPressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || (pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_2));
    if (p.weapon == W_SNIPER) {
        p.wantScope = alt;
        if (alt) view.inspectT = 0;
        if (fire && !frozen) FireSniper(0);
    } else {
        p.wantScope = false;
        if (!frozen) {
            if (fire) KnifeAttack(0, false);
            else if (altPressed) KnifeAttack(0, true);
        }
    }
}
