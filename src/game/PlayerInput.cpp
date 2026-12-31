// Your input: mouse, keyboard and gamepad into looking, moving and attacking.

#include "PlayerInput.hpp"

#include "../core/Utils.hpp"
#include "Combat.hpp"
#include "Game.hpp"
#include "KillCam.hpp"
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

void PlayerLook(Fighter& character) {
    if (game.inputBlocked) return;
    const float zoom = game.screen == SCR_LOBBY ? 1.f : (character.weapon == W_SNIPER ? Lerp(view.fov / 78.f, 0.27f, Smooth(character.scopeT)) : view.fov / 78.f);
    const Vector2 md = GetMouseDelta();
    character.yaw -= md.x * profile.sens * zoom;
    character.pitch -= md.y * profile.sens * zoom;
    if (IsGamepadAvailable(0)) {
        const float dt = GetFrameTime();
        const Vector2 look = PadStick(true);
        character.yaw -= look.x * 3.2f * dt * zoom;
        character.pitch -= look.y * 2.4f * dt * zoom;
    }
    character.pitch = Clamp(character.pitch, -1.5f, 1.5f);
}

void PlayerMove(Fighter& character, float dt, bool frozen) {
    Vector3 wish{0, 0, 0};
    const Vector3 fw = FlatForward(character.yaw), rt = FlatRight(character.yaw);
    //printf("%f key w\n", game.inputManager.ReadAction(BB_MOVE_FORWARD));
    if (game.inputManager.ReadAction(BB_MOVE_FORWARD))  wish = Vector3Add(wish, fw);
    if (game.inputManager.ReadAction(BB_MOVE_BACKWARD)) wish = Vector3Subtract(wish, fw);
    if (game.inputManager.ReadAction(BB_MOVE_RIGHT))    wish = Vector3Add(wish, rt);
    if (game.inputManager.ReadAction(BB_MOVE_LEFT))     wish = Vector3Subtract(wish, rt);
    bool jump = game.inputManager.ReadAction(BB_MOVE_JUMP);
    bool crouch = game.inputManager.ReadAction(BB_MOVE_CROUCH);
    if (IsGamepadAvailable(0)) {
        const Vector2 move = PadStick(false);
        wish = Vector3Add(wish, Vector3Scale(rt, move.x));
        wish = Vector3Subtract(wish, Vector3Scale(fw, move.y));
        jump = jump || IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        crouch = crouch || IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    }
    if (Vector3Length(wish) > 1) wish = Vector3Normalize(wish);
    if (frozen || game.inputBlocked) { wish = {0, 0, 0}; jump = false; crouch = false; }
    MoveFighter(character, wish, jump, crouch, dt);
}

void PlayerCombat(Fighter& character, bool frozen) {
    if (game.inputBlocked) { character.wantScope = false; return; }
    const bool pad = IsGamepadAvailable(0);
    if (game.inputManager.ReadAction(BB_SWITCH_WEPON_1)) SwapWeapon(character, W_SNIPER);
    if (game.inputManager.ReadAction(BB_SWITCH_WEPON_2))  SwapWeapon(character, W_KNIFE);
    if (game.inputManager.ReadAction(BB_INSPECT_WEPON) && character.reloadT <= 0 && character.scopeT < 0.05f && character.swingT <= 0) view.inspectT = 2.2f;
    if (!KillCamActive() && (game.inputManager.ReadAction(BB_SWITCH_PREV_WEPON) || GetMouseWheelMove() != 0 || (pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP))))   // (Q skips a replay)
        SwapWeapon(character, character.weapon == W_SNIPER ? W_KNIFE : W_SNIPER);
    if ((game.inputManager.ReadAction(BB_RELOAD_WEPON)|| (pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT))) &&
        character.weapon == W_SNIPER && character.ammo < MAG_SIZE && character.reloadT <= 0)
        character.reloadT = RELOAD_TIME;
    const bool fire = game.inputManager.ReadAction(BB_SHOOT_WEPON) || (pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_TRIGGER_2));
    const bool alt = game.inputManager.ReadAction(BB_AIM_WEPON)  || (pad && IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_TRIGGER_2));
    const bool altPressed = game.inputManager.ReadAction(BB_AIM_WEPON) || (pad && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_2));
    if (character.weapon == W_SNIPER) {
        character.wantScope = alt;
        if (alt) view.inspectT = 0;
        if (fire && !frozen) FireSniper(0);
    } else {
        character.wantScope = false;
        if (!frozen) {
            if (fire) KnifeAttack(0, false);
            else if (altPressed) KnifeAttack(0, true);
        }
    }
}
