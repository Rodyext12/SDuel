// The blocky character models: legs, arms and the whole body with its poses.

#include "Characters.hpp"

#include "../core/Utils.hpp"
#include "../game/Game.hpp"
#include "WeaponModels.hpp"
#include "../skins/Skins.hpp"
#include "../world/World.hpp"

// --- Body parts ---
static void DrawBlock(Vector3 c, Vector3 s, Color col) {
    DrawCubeS(c, s.x, s.y, s.z, col);
    DrawCubeWiresV(c, s, Shade(col, 0.55f));
}

// Leg with a knee. Angles in degrees: negative hip swings the leg forward, positive knee bends it back.
static void DrawLeg(Vector3 hip, float hipA, float kneeA, Color pants, Color shoe) {
    rlPushMatrix();
    rlTranslatef(hip.x, hip.y, hip.z);
    rlRotatef(hipA, 1, 0, 0);
    DrawBlock({0, -0.2f, 0}, {0.22f, 0.4f, 0.24f}, pants);
    rlTranslatef(0, -0.4f, 0);
    rlRotatef(kneeA, 1, 0, 0);
    DrawBlock({0, -0.19f, 0}, {0.21f, 0.38f, 0.23f}, Shade(pants, 0.85f));
    DrawBlock({0, -0.4f, 0.05f}, {0.23f, 0.06f, 0.32f}, shoe);
    rlPopMatrix();
}

static void DrawArm(Vector3 shoulder, float yawIn, float len, Color sleeve, Color hand) {
    rlPushMatrix();
    rlTranslatef(shoulder.x, shoulder.y, shoulder.z);
    rlRotatef(yawIn, 0, 1, 0);
    DrawBlock({0, 0, len * 0.4f}, {0.19f, 0.19f, len * 0.8f}, sleeve);
    DrawBlock({0, 0, len * 0.9f}, {0.17f, 0.17f, len * 0.2f}, hand);
    rlPopMatrix();
}

// --- The whole character ---
// Blocky avatar with walk cycle, aiming arms, crouch/slide/jump poses and a death fall.
// juno: they're blocky on purpose. it's a style. the style is called style.
void DrawFighter(const Fighter& character) {
    Color tc = TeamColor(character.team);
    Color skin{235, 200, 170, 255}, pants{45, 50, 62, 255}, shoe{25, 25, 28, 255};
    if (!character.alive) { tc = Shade(tc, 0.7f); skin = Shade(skin, 0.8f); }
    const float horiz = sqrtf(character.vel.x * character.vel.x + character.vel.z * character.vel.z);
    const float lean = PoseLean(character);
    float hipL, hipR, kneeL, kneeR;
    if (character.alive && character.sliding) {
        hipL = -82; kneeL = 4; hipR = -74; kneeR = 18;
    } else if (character.alive && !character.grounded) {
        hipL = -32; kneeL = 60; hipR = -6; kneeR = 28;
    } else {
        const float walk = character.alive ? Clamp(horiz / MOVE_SPEED, 0, 1) : 0.f;
        const float sw = sinf(character.walkPhase) * 38.f * walk;
        hipL = -sw; hipR = sw;
        kneeL = 6 + 45 * walk * std::max(0.f, -sinf(character.walkPhase + 0.5f));
        kneeR = 6 + 45 * walk * std::max(0.f, sinf(character.walkPhase + 0.5f));
        const float crouch = Clamp((EYE_STAND - character.eyeH) / (EYE_STAND - EYE_CROUCH), 0, 1);
        hipL = Lerp(hipL, -65, crouch); hipR = Lerp(hipR, -55, crouch);
        kneeL = Lerp(kneeL, 105, crouch); kneeR = Lerp(kneeR, 95, crouch);
    }
    const float pelvisY = character.eyeH - 0.8f * cosf(lean * DEG2RAD);
    if (character.alive) {
        DrawCylinder({character.pos.x, character.pos.y + 0.012f, character.pos.z}, 0.42f, 0.42f, 0.004f, 16, Fade(BLACK, 0.28f));
    }
    rlPushMatrix();
    rlTranslatef(character.pos.x, character.pos.y, character.pos.z);
    if (!character.alive) {
        const float t = character.deathT;
        const float fall = Smooth(t / 0.45f);
        const float bounce = t > 0.45f ? sinf(Clamp((t - 0.45f) / 0.25f, 0, 1) * PI) * 6.f : 0.f;
        rlRotatef(character.fallYaw * RAD2DEG, 0, 1, 0);
        rlRotatef(fall * 86.f - bounce, 1, 0, 0);
        rlRotatef((character.yaw - character.fallYaw) * RAD2DEG, 0, 1, 0);
    } else {
        rlRotatef(character.yaw * RAD2DEG, 0, 1, 0);
    }
    DrawLeg({0.13f, pelvisY, 0}, hipL, kneeL, pants, shoe);
    DrawLeg({-0.13f, pelvisY, 0}, hipR, kneeR, pants, shoe);

    rlPushMatrix();
    rlTranslatef(0, pelvisY, 0);
    rlRotatef(lean, 1, 0, 0);
    DrawBlock({0, 0.3f, 0}, {0.56f, 0.6f, 0.3f}, tc);
    DrawBlock({0, 0.04f, 0}, {0.57f, 0.08f, 0.31f}, {30, 30, 35, 255});
    DrawBlock({0, 0.78f, 0}, {0.36f, 0.36f, 0.36f}, skin);
    DrawBlock({0, 0.95f, -0.01f}, {0.41f, 0.13f, 0.42f}, Shade(tc, 0.75f));        // helmet
    DrawCubeS({0, 0.82f, 0.186f}, 0.3f, 0.085f, 0.02f, character.alive ? Color{36, 52, 70, 255} : Color{70, 70, 75, 255});  // visor
    if (character.alive) {
        DrawCubeS({0.08f, 0.84f, 0.198f}, 0.07f, 0.016f, 0.006f, {150, 220, 235, 255});
    }

    if (character.alive) {
        // Arms aim where the fighter looks (+z in this frame = aim direction).
        const float swing = (character.weapon == W_KNIFE && character.swingT > 0) ? character.swingSide * sinf((1 - character.swingT) * PI) * 70.f : 0.f;
        rlPushMatrix();
        rlTranslatef(0, 0.52f, 0);
        rlRotatef(swing, 0, 1, 0);
        rlRotatef(-character.pitch * RAD2DEG - lean - character.recoilT * 14.f, 1, 0, 0);
        const Color sleeve = Shade(tc, 0.85f);
        if (character.weapon == W_SNIPER) {
            DrawArm({-0.37f, 0, 0}, 22, 0.58f, sleeve, skin);
            DrawArm({0.37f, 0, 0}, -38, 0.78f, sleeve, skin);
            if (WeaponModelsLoaded()) {
                DrawSniperThirdPerson();
            } else {  // no model files: a simple rifle from boxes
                const Color g{45, 45, 50, 255};
                DrawBlock({-0.12f, 0.02f, 0.55f}, {0.09f, 0.12f, 0.8f}, g);
                DrawCube({-0.12f, 0.04f, 1.2f}, 0.04f, 0.04f, 0.5f, {30, 30, 33, 255});
                DrawCylinderEx({-0.12f, 0.13f, 0.38f}, {-0.12f, 0.13f, 0.75f}, 0.045f, 0.045f, 8, {20, 20, 22, 255});
                DrawBlock({-0.12f, -0.03f, 0.1f}, {0.08f, 0.15f, 0.2f}, g);
            }
        } else {
            DrawArm({-0.37f, 0, 0}, 12, 0.6f, sleeve, skin);
            DrawArm({0.37f, -0.05f, 0}, -10, 0.45f, sleeve, skin);
            if (WeaponModelsLoaded()) {
                DrawKnifeThirdPerson();
            } else {
                DrawBlock({-0.25f, 0.0f, 0.56f}, {0.05f, 0.07f, 0.14f}, {60, 45, 35, 255});
                DrawCube({-0.25f, 0.0f, 0.78f}, 0.015f, 0.06f, 0.3f, {200, 205, 215, 255});
            }
        }
        rlPopMatrix();
    } else {
        DrawBlock({0.37f, 0.25f, 0}, {0.19f, 0.6f, 0.19f}, Shade(tc, 0.85f));
        DrawBlock({-0.37f, 0.25f, 0}, {0.19f, 0.6f, 0.19f}, Shade(tc, 0.85f));
    }
    rlPopMatrix();
    rlPopMatrix();
}
