// Your first-person gun and knife: their animations and how they're drawn.

#include "ViewModel.hpp"

#include "../core/Utils.hpp"
#include "Scene.hpp"
#include "WeaponModels.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"
#include "../world/World.hpp"

// raylib has no "clear only the depth buffer" call, so we borrow glClear for that one job:
// wiping depth right before the gun is drawn keeps it from poking through walls.
#if defined(_WIN32)
extern "C" void __stdcall glClear(unsigned int mask);
#else
extern "C" void glClear(unsigned int mask);
#endif

ViewAnim view;

// --- Animation ---
void UpdateViewAnim(const Fighter& p, float dt) {
    const Vector2 mouseDelta = GetMouseDelta();
    const Vector2 target{Clamp(-mouseDelta.x * 0.00035f, -0.04f, 0.04f), Clamp(mouseDelta.y * 0.00035f, -0.04f, 0.04f)};
    const Vector2 prevSway = view.sway;
    view.sway = Vector2Lerp(view.sway, target, Clamp(dt * 10.f, 0, 1));
    const float horiz = sqrtf(p.vel.x * p.vel.x + p.vel.z * p.vel.z);
    if (p.grounded && !p.sliding) {
        view.bobPhase += horiz * dt * 1.35f;
    }
    const float strafe = Vector3DotProduct(p.vel, FlatRight(p.yaw)) / MOVE_SPEED;
    //
    view.roll = Lerp(view.roll, p.sliding ? 16.f : -strafe * 3.5f, Clamp(dt * 8.f, 0, 1));
    view.camRoll = Lerp(view.camRoll, p.sliding ? -0.07f : -strafe * 0.012f, Clamp(dt * 7.f, 0, 1));
    //
    const float lift = p.grounded ? 0.f : Clamp(-p.vel.y * 0.004f, -0.03f, 0.03f);
    //
    view.airLift  = Lerp(view.airLift, lift, Clamp(dt * 10.f, 0, 1));
    view.muzzleT  = std::max(0.f, view.muzzleT - dt);
    view.inspectT = std::max(0.f, view.inspectT - dt);
    view.punch    = Lerp(view.punch, 0.f, Clamp(dt * 9.f, 0, 1));
    const float scope = p.weapon == W_SNIPER ? Smooth(p.scopeT) : 0.f;
    const float want  = Lerp(78.f + (p.sliding ? 8.f : 0.f), 64.f, scope);
    view.fov = scope > 0.001f ? want : Lerp(view.fov, want, Clamp(dt * 8.f, 0, 1));
    // Charm: a damped pendulum pushed around by the gun's movement.
    if (dt > 0) {
        const Vector2 swayVel = Vector2Scale(Vector2Subtract(view.sway, prevSway), 1.f / dt);
        const float strafeAcc = (strafe - view.prevStrafe) / dt;
        view.prevStrafe = strafe;
        const float walk = (p.grounded && !p.sliding) ? Clamp(horiz / MOVE_SPEED, 0, 1) : 0.f;
        const Vector2 acc{-55.f * view.charmAng.x - 2.5f * view.charmVel.x + swayVel.x * 60.f + strafeAcc * 0.6f + cosf(view.bobPhase) * walk * 8.f,
                    -55.f * view.charmAng.y - 2.5f * view.charmVel.y - swayVel.y * 60.f + (p.sliding ? 6.f : 0.f)};
        view.charmVel = Vector2Add(view.charmVel, Vector2Scale(acc, dt));
        view.charmAng = Vector2Add(view.charmAng, Vector2Scale(view.charmVel, dt));
        view.charmAng.x = Clamp(view.charmAng.x, -1.2f, 1.2f);
        view.charmAng.y = Clamp(view.charmAng.y, -1.2f, 1.2f);
    }
}

// --- Drawing helpers ---
// A box stretched from one point to another. The first-person arms are made of these.
static void DrawBeam(Vector3 a, Vector3 b, float w, float h, Color c) {
    const Vector3 d = Vector3Subtract(b, a);
    const float len = Vector3Length(d);
    if (len < 1e-4f) { return; }
    const float yaw = atan2f(d.x, d.z) * RAD2DEG, pitch = asinf(Clamp(d.y / len, -1, 1)) * RAD2DEG;
    rlPushMatrix();
    rlTranslatef(a.x, a.y, a.z);
    rlRotatef(yaw, 0, 1, 0);
    rlRotatef(-pitch, 1, 0, 0);
    DrawCubeS({0, 0, len / 2}, w, h, len, c);
    rlPopMatrix();
}

inline static void DrawArmVM(Vector3 shoulder, Vector3 hand) {
    DrawBeam(shoulder, hand, 0.11f, 0.11f, {224, 224, 230, 255});
}

static void DrawFlatDisc(Vector3 c, float r, Color col) {
    rlPushMatrix();
    rlTranslatef(c.x, c.y, c.z);
    rlScalef(1, 1, 0.08f);
    DrawSphere({0, 0, 0}, r, col);
    rlPopMatrix();
}

// The charm on your rifle (if you've put one on): a short chain from the sling loop, then the charm's model,
// swinging with the gun.
static bool showCharm = true;   // off when drawing someone else's gun

static void DrawCharm(Vector3 a) {
    const Charm* charm = showCharm ? EquippedCharm() : nullptr;
    if (!charm) return;
    const Vector3 d = Vector3Normalize({sinf(view.charmAng.x), -1.f, sinf(view.charmAng.y)});
    DrawSphere(a, 0.0065f, {150, 154, 162, 255});   // the eyelet it hangs from
    for (int i = 1; i <= 2; i++) {
        DrawSphere(Vector3Add(a, Vector3Scale(d, 0.015f * i)), 0.0045f, {200, 200, 208, 255});
    }
    const Vector3 h = Vector3Add(a, Vector3Scale(d, 0.036f));
    rlPushMatrix();
    rlTranslatef(h.x, h.y, h.z);
    rlScalef(1.5f, 1.5f, 1.5f);   // bigger than life, so you can make it out on the rifle
    rlRotatef(view.charmAng.x * 50.f, 0, 0, 1);
    rlRotatef(15.f + view.charmAng.y * 40.f, 0, 1, 0);   // its face (+z) looks back at you, turned a little
    DrawCharmModel(charm->cat);
    rlPopMatrix();
}

// Tanto-style knife drawn from boxes: blade along -z with an angled tip, cord-wrapped handle along +z.
// Only used when the Blender model files are missing.
static void DrawKnifeBlocks(const Skin* skin) {
    const int N = 16;
    const float L = 0.26f;
    for (int i = 0; i < N; i++) {
        const float u = i / float(N - 1);
        const float bottom = -0.027f + std::max(0.f, (u - 0.76f) / 0.24f) * 0.05f;  // the edge sweeps up into the tip
        const float top = 0.027f - std::max(0.f, (u - 0.94f) / 0.06f) * 0.006f;
        const float z = -0.09f - u * L;
        DrawCubeS({0, (top + bottom) / 2, z}, 0.011f, top - bottom, L / N + 0.002f, SkinColorAt(skin, 1, u, 0.5f));
        DrawCubeS({0, bottom + 0.004f, z}, 0.0075f, 0.008f, L / N + 0.002f, {214, 218, 226, 255});
    }
    DrawCylinderEx({0, 0, -0.085f}, {0, 0, -0.072f}, 0.05f, 0.05f, 12, {64, 66, 72, 255});           // round guard
    for (int k = 0; k < 8; k++) { // cord wrap
        DrawCubeS({0, 0, -0.055f + k * 0.019f}, 0.036f, 0.046f, 0.018f, k % 2 ? Color{40, 40, 44, 255} : Color{204, 120, 52, 255});
    }
    DrawCylinderEx({0, 0, 0.1f}, {0, 0, 0.12f}, 0.026f, 0.02f, 10, {64, 66, 72, 255});               // pommel
}

// --- The view model ---
// First-person weapon with arms, drawn with its own camera after clearing depth.
// mira: gun poking through a wall? it's the depth clear up top. if it's not that, I don't want to know.
void DrawViewModel(const Fighter& character, bool yours) {
    rlDrawRenderBatchActive();
    glClear(0x00000100);  // GL_DEPTH_BUFFER_BIT
    const Camera3D vc{{0, 0, 0}, {0, 0, -1}, {0, 1, 0}, 55, CAMERA_PERSPECTIVE};
    rlSetClipPlanes(0.01, 100.0);   // the gun sits right in front of the camera
    BeginMode3D(vc);
    const Skin* skin = yours ? EquippedSkin(character.weapon) : nullptr;
    showCharm = yours;
    const float inspectT = yours ? view.inspectT : 0.f;   // only your own gun does the inspect animation
    const float horiz = sqrtf(character.vel.x * character.vel.x + character.vel.z * character.vel.z);
    const float walk = (character.grounded && !character.sliding) ? Clamp(horiz / MOVE_SPEED, 0, 1) : 0.f;
    const float bobX = sinf(view.bobPhase) * 0.014f * walk;
    const float bobY = -fabsf(cosf(view.bobPhase)) * 0.016f * walk;
    const float equip = 1.f - Smooth(character.swapT / 0.35f);
    const float ads = character.weapon == W_SNIPER ? Smooth(character.scopeT) : 0.f;
    const float it = inspectT > 0 ? 1.f - inspectT / 2.2f : 0.f;
    const float ins = inspectT > 0 ? Smooth(it / 0.15f) * (1.f - Smooth((it - 0.85f) / 0.15f)) : 0.f;
    const float idle = sinf((float)GetTime() * 1.6f) * 0.004f;

    Vector3 pos = Vector3Lerp({0.27f, -0.27f, -0.02f}, {0.f, -0.085f, 0.1f}, ads);
    const float loose = 1.f - ads * 0.85f;
    pos.x += (bobX + view.sway.x) * loose;
    pos.y += (bobY + view.sway.y + idle - character.landDip * 0.5f + view.airLift) * loose - (1.f - equip) * 0.35f;
    if (character.sliding) { pos.x -= 0.04f; pos.y -= 0.03f; }

    rlPushMatrix();
    rlTranslatef(pos.x, pos.y, pos.z);
    rlRotatef(-(1.f - equip) * 35.f, 1, 0, 0);
    rlRotatef(view.roll * loose, 0, 0, 1);
    rlRotatef(-view.sway.x * 120.f * loose, 0, 1, 0);
    rlRotatef(view.sway.y * 80.f * loose, 1, 0, 0);
    const float sc = Lerp(0.95f, 0.85f, ads);
    rlScalef(sc, sc, sc);

    if (character.weapon == W_SNIPER) {
        rlRotatef(7.f * (1.f - ads), 0, 1, 0);  // angle the muzzle toward the middle of the screen
        const float rk = character.recoilT * character.recoilT;
        rlTranslatef(0, rk * 0.03f, rk * 0.16f);
        rlRotatef(rk * 12.f, 1, 0, 0);
        const float rp = character.reloadT > 0 ? 1.f - character.reloadT / RELOAD_TIME : 0.f;
        const float rTilt = character.reloadT > 0 ? Smooth(rp / 0.12f) * (1.f - Smooth((rp - 0.88f) / 0.12f)) : 0.f;
        float boltP = 0;
        if (character.reloadT > 0) {boltP = Clamp((rp - 0.74f) / 0.16f, 0, 1); }
        else if (character.fireCd > 0 && character.ammo > 0) {
            boltP = Clamp((BOLT_TIME - character.fireCd - 0.18f) / 0.6f, 0, 1);
        }
        const float boltArc = sinf(boltP * PI);
        rlRotatef(boltArc * 9.f + rTilt * 28.f + ins * 30.f, 0, 0, 1);
        rlRotatef(rTilt * 12.f, 1, 0, 0);
        rlTranslatef(-ins * 0.3f, ins * 0.24f - rTilt * 0.03f, -0.8f - ins * 0.25f);
        rlRotatef(ins * (62.f + sinf(it * PI * 2) * 12.f), 0, 1, 0);
        rlRotatef(ins * 12.f, 1, 0, 0);
        rlTranslatef(0, 0, 0.8f);

        const Color dark{24, 25, 28, 255}, metal{42, 44, 48, 255}, silver{172, 178, 186, 255};
        const Color tube{34, 35, 39, 255};  // the scope stays black; the skin is on the stock and magazine
        float magOff = 0;
        if (character.reloadT > 0) {
            magOff = rp < 0.45f ? Smooth((rp - 0.12f) / 0.2f) * 0.6f : (1.f - Smooth((rp - 0.45f) / 0.22f)) * 0.5f;
        }
        const Vector3 magPos{0, -0.085f - magOff, -0.86f};

        const Vector3 boltPos{0.05f, 0.025f + boltArc * 0.025f, -0.78f + boltArc * 0.11f};
        if (WeaponModelsLoaded()) {
            DrawSniperModel(skin, boltPos, magPos, tube);  // the Blender model (render/WeaponModels)
        } else {  // no model files: the rifle drawn from boxes
            DrawCylinderEx({0, 0, -1.12f}, {0, 0, -1.62f}, 0.017f, 0.014f, 10, dark);          // barrel
            DrawCylinderEx({0, 0, -1.6f}, {0, 0, -1.69f}, 0.025f, 0.025f, 10, dark);           // muzzle brake
            const int N = 12;
            for (int i = 0; i < N; i++) {                                                      // body, painted by skin
                const float u = i / float(N - 1);
                const float z = -1.12f + i * 0.06f;
                DrawCubeS({0, 0, z}, 0.085f, 0.1f, 0.061f, SkinColorAt(skin, 0, u, 0.5f));
                DrawCubeS({0, 0.045f, z}, 0.086f, 0.012f, 0.061f, Shade(SkinColorAt(skin, 0, u, 0.1f), 1.1f));
            }
            DrawCubeS({0, -0.025f, -0.36f}, 0.08f, 0.15f, 0.16f, SkinColorAt(skin, 0, 1.f, 0.8f));   // stock
            DrawCubeS({0, -0.11f, -0.31f}, 0.075f, 0.05f, 0.06f, SkinColorAt(skin, 0, 0.9f, 0.9f));
            DrawCubeS({0, -0.09f, -0.5f}, 0.05f, 0.09f, 0.05f, metal);                               // grip
            DrawCubeS({0, -0.075f, -0.6f}, 0.02f, 0.04f, 0.07f, dark);                               // trigger guard
            DrawCubeS(magPos, 0.055f, 0.1f, 0.085f, Shade(SkinColorAt(skin, 0, 0.5f, 0.2f), 0.8f));
            DrawCubeS({0, 0.065f, -0.95f}, 0.03f, 0.04f, 0.03f, dark);                               // scope mounts
            DrawCubeS({0, 0.065f, -0.76f}, 0.03f, 0.04f, 0.03f, dark);
            const float sy = 0.1f;                                                                   // scope
            DrawCylinderEx({0, sy, -1.08f}, {0, sy, -0.68f}, 0.034f, 0.034f, 16, tube);
            DrawCylinderEx({0, sy, -1.08f}, {0, sy, -1.18f}, 0.034f, 0.052f, 16, tube);
            DrawCylinderEx({0, sy, -1.18f}, {0, sy, -1.2f}, 0.054f, 0.054f, 16, silver);
            DrawFlatDisc({0, sy, -1.201f}, 0.047f, {18, 24, 40, 255});
            DrawCylinderEx({0, sy, -0.68f}, {0, sy, -0.6f}, 0.034f, 0.045f, 16, tube);
            DrawCylinderEx({0, sy, -0.6f}, {0, sy, -0.585f}, 0.047f, 0.047f, 16, silver);
            DrawFlatDisc({0, sy, -0.584f}, 0.04f, {14, 18, 30, 255});
            DrawSphere({-0.014f, sy + 0.016f, -0.583f}, 0.007f, {150, 170, 210, 255});              // lens glint
            DrawCylinderEx({0, sy + 0.03f, -0.88f}, {0, sy + 0.058f, -0.88f}, 0.018f, 0.018f, 10, silver);  // turrets
            DrawCylinderEx({0.03f, sy, -0.88f}, {0.058f, sy, -0.88f}, 0.018f, 0.018f, 10, silver);
            DrawCubeS(boltPos, 0.06f, 0.014f, 0.014f, {80, 80, 86, 255});
            DrawSphere({boltPos.x + 0.035f, boltPos.y, boltPos.z}, 0.018f, {55, 55, 60, 255});
            DrawCubeS({-0.05f, 0.02f, -0.97f}, 0.016f, 0.016f, 0.03f, {60, 60, 66, 255});  // sling loop
        }
        DrawCharm({-0.046f, 0.045f, -0.9f});   // from the left of the scope mount: clear of your arm, and in view
        const float boltHand = Smooth(boltP / 0.15f) * (1.f - Smooth((boltP - 0.85f) / 0.15f));
        const Vector3 rHand = Vector3Lerp({0.02f, -0.08f, -0.5f}, {boltPos.x + 0.05f, boltPos.y, boltPos.z}, boltHand);
        const float magHand = character.reloadT > 0 ? Smooth((rp - 0.08f) / 0.08f) * (1.f - Smooth((rp - 0.66f) / 0.08f)) : 0.f;
        const Vector3 lHand = Vector3Lerp({0, -0.075f, -1.02f}, {magPos.x, magPos.y - 0.06f, magPos.z}, magHand);
        DrawArmVM({0.3f, -0.58f, 0.25f}, rHand);
        DrawArmVM({-0.4f, -0.62f, -0.3f}, lHand);
        if (view.muzzleT > 0) {
            const float a = view.muzzleT / 0.06f;
            DrawSphere({0, 0.016f, -1.74f}, 0.02f + 0.035f * a, Fade({255, 240, 170, 255}, a));
            DrawCubeS({0, 0.016f, -1.76f}, 0.13f * a, 0.018f, 0.018f, Fade({255, 190, 60, 255}, a));
            DrawCubeS({0, 0.016f, -1.76f}, 0.018f, 0.13f * a, 0.018f, Fade({255, 190, 60, 255}, a));
        }
    } else {
        const float pr = character.swingT > 0 ? 1.f - character.swingT : 0.f;
        // Knife pose: idle (held low at the right, blade angled up toward the middle of the screen with the flat
        // side showing, like the Roblox game that inspired this one) blended toward the inspect pose (blade sideways in front of you).
        Vector3 kp = Vector3Lerp({-0.08f, 0.12f, -0.38f}, {-0.16f, 0.15f, -0.52f}, ins);  // both relative to the hip position
        float rx = Lerp(25.f, 8.f, ins), ry = Lerp(30.f, 80.f, ins), rz = Lerp(-10.f, 6.f, ins), roll = Lerp(-55.f, -8.f, ins);
        if (inspectT > 0) {
            const float flip = Smooth((it - 0.42f) / 0.2f);       // turn the blade over to show the other side
            roll += 180.f * flip;
            kp.y += sinf(flip * PI) * 0.05f;                // small toss while flipping
            ry += sinf(it * PI * 2.f) * 7.f * ins;          // slow hand drift
            rx += sinf(it * PI * 3.f) * 4.f * ins;
        }
        rlTranslatef(kp.x, kp.y, kp.z);
        if (character.swingT > 0 && !character.heavySwing) {  // light slash: sweep across the screen
            const float e = Smooth(pr), w = sinf(pr * PI), side = (float)character.swingSide;
            rlTranslatef(side * Lerp(0.12f, -0.36f, e) * w, Lerp(0.08f, -0.1f, e) * w, -0.06f * w);
            rlRotatef(side * Lerp(30.f, -70.f, e) * w, 0, 0, 1);  // the blade swings over as it crosses the screen
            rlRotatef(side * Lerp(-10.f, 20.f, e) * w, 0, 1, 0);
        } else if (character.swingT > 0) {  // heavy: wind up, then thrust
            const float wind = Smooth(pr / 0.35f), thr = Smooth((pr - 0.35f) / 0.15f), ret = Smooth((pr - 0.6f) / 0.4f);
            rlTranslatef(-0.12f * thr * (1 - ret), 0.05f * wind * (1 - ret), (0.12f * wind - 0.4f * thr) * (1 - ret));
            rlRotatef((25.f * wind - 55.f * thr) * (1 - ret), 1, 0, 0);
        }
        // The hand wraps the grip just behind the guard: turn that point the same way the knife is turned below.
        Vector3 grip = {0.f, -0.004f, -0.0105f};
        grip = Vector3RotateByAxisAngle(grip, {0, 0, 1}, (rz + roll) * DEG2RAD);
        grip = Vector3RotateByAxisAngle(grip, {0, 1, 0}, ry * DEG2RAD);
        grip = Vector3RotateByAxisAngle(grip, {1, 0, 0}, rx * DEG2RAD);
        DrawArmVM(Vector3Subtract({0.37f, -0.7f, -0.14f}, kp), grip);
        rlRotatef(rx, 1, 0, 0);
        rlRotatef(ry, 0, 1, 0);
        rlRotatef(rz, 0, 0, 1);
        rlRotatef(roll, 0, 0, 1);
        rlScalef(1.05f, 1.05f, 1.05f);
        if (WeaponModelsLoaded()) { DrawKnifeModelMesh(skin); }
        else { DrawKnifeBlocks(skin); }
    }
    rlPopMatrix();
    EndMode3D();
    rlSetClipPlanes(WORLD_NEAR, WORLD_FAR);
}
