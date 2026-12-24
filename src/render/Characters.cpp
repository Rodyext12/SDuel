#include "Characters.hpp"
#include "../core/Utils.hpp"
#include "../game/Game.hpp"
#include "../skins/Skins.hpp"
#include "../world/World.hpp"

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

// Blocky avatar with walk cycle, aiming arms, crouch/slide/jump poses and a death fall.
void DrawFighter(const Fighter& p) {
    Color tc = TeamColor(p.team);
    Color skin{235, 200, 170, 255}, pants{45, 50, 62, 255}, shoe{25, 25, 28, 255};
    if (!p.alive) { tc = Shade(tc, 0.7f); skin = Shade(skin, 0.8f); }
    const float horiz = sqrtf(p.vel.x * p.vel.x + p.vel.z * p.vel.z);
    const float lean = PoseLean(p);
    float hipL, hipR, kneeL, kneeR;
    if (p.alive && p.sliding) {
        hipL = -82; kneeL = 4; hipR = -74; kneeR = 18;
    } else if (p.alive && !p.grounded) {
        hipL = -32; kneeL = 60; hipR = -6; kneeR = 28;
    } else {
        const float walk = p.alive ? Clamp(horiz / MOVE_SPEED, 0, 1) : 0.f;
        const float sw = sinf(p.walkPhase) * 38.f * walk;
        hipL = -sw; hipR = sw;
        kneeL = 6 + 45 * walk * std::max(0.f, -sinf(p.walkPhase + 0.5f));
        kneeR = 6 + 45 * walk * std::max(0.f, sinf(p.walkPhase + 0.5f));
        const float crouch = Clamp((EYE_STAND - p.eyeH) / (EYE_STAND - EYE_CROUCH), 0, 1);
        hipL = Lerp(hipL, -65, crouch); hipR = Lerp(hipR, -55, crouch);
        kneeL = Lerp(kneeL, 105, crouch); kneeR = Lerp(kneeR, 95, crouch);
    }
    const float pelvisY = p.eyeH - 0.8f * cosf(lean * DEG2RAD);
    if (p.alive) DrawCylinder({p.pos.x, p.pos.y + 0.012f, p.pos.z}, 0.42f, 0.42f, 0.004f, 16, Fade(BLACK, 0.28f));

    rlPushMatrix();
    rlTranslatef(p.pos.x, p.pos.y, p.pos.z);
    if (!p.alive) {
        const float t = p.deathT;
        const float fall = Smooth(t / 0.45f);
        const float bounce = t > 0.45f ? sinf(Clamp((t - 0.45f) / 0.25f, 0, 1) * PI) * 6.f : 0.f;
        rlRotatef(p.fallYaw * RAD2DEG, 0, 1, 0);
        rlRotatef(fall * 86.f - bounce, 1, 0, 0);
        rlRotatef((p.yaw - p.fallYaw) * RAD2DEG, 0, 1, 0);
    } else {
        rlRotatef(p.yaw * RAD2DEG, 0, 1, 0);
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
    DrawCubeS({0, 0.82f, 0.186f}, 0.3f, 0.085f, 0.02f, p.alive ? Color{36, 52, 70, 255} : Color{70, 70, 75, 255});  // visor
    if (p.alive) DrawCubeS({0.08f, 0.84f, 0.198f}, 0.07f, 0.016f, 0.006f, {150, 220, 235, 255});

    if (p.alive) {
        // Arms aim where the fighter looks (+z in this frame = aim direction).
        const float swing = (p.weapon == W_KNIFE && p.swingT > 0) ? p.swingSide * sinf((1 - p.swingT) * PI) * 70.f : 0.f;
        rlPushMatrix();
        rlTranslatef(0, 0.52f, 0);
        rlRotatef(swing, 0, 1, 0);
        rlRotatef(-p.pitch * RAD2DEG - lean - p.recoilT * 14.f, 1, 0, 0);
        const Color sleeve = Shade(tc, 0.85f);
        if (p.weapon == W_SNIPER) {
            DrawArm({-0.37f, 0, 0}, 22, 0.58f, sleeve, skin);
            DrawArm({0.37f, 0, 0}, -38, 0.78f, sleeve, skin);
            const Color g{45, 45, 50, 255};
            DrawBlock({-0.12f, 0.02f, 0.55f}, {0.09f, 0.12f, 0.8f}, g);
            DrawCube({-0.12f, 0.04f, 1.2f}, 0.04f, 0.04f, 0.5f, {30, 30, 33, 255});
            DrawCylinderEx({-0.12f, 0.13f, 0.38f}, {-0.12f, 0.13f, 0.75f}, 0.045f, 0.045f, 8, {20, 20, 22, 255});
            DrawBlock({-0.12f, -0.03f, 0.1f}, {0.08f, 0.15f, 0.2f}, g);
        } else {
            DrawArm({-0.37f, 0, 0}, 12, 0.6f, sleeve, skin);
            DrawArm({0.37f, -0.05f, 0}, -10, 0.45f, sleeve, skin);
            DrawBlock({-0.25f, 0.0f, 0.56f}, {0.05f, 0.07f, 0.14f}, {60, 45, 35, 255});
            DrawCube({-0.25f, 0.0f, 0.78f}, 0.015f, 0.06f, 0.3f, {200, 205, 215, 255});
        }
        rlPopMatrix();
    } else {
        DrawBlock({0.37f, 0.25f, 0}, {0.19f, 0.6f, 0.19f}, Shade(tc, 0.85f));
        DrawBlock({-0.37f, 0.25f, 0}, {0.19f, 0.6f, 0.19f}, Shade(tc, 0.85f));
    }
    rlPopMatrix();
    rlPopMatrix();
}
