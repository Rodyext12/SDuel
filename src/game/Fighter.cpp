#include "Fighter.hpp"
#include "../core/Utils.hpp"
#include "../world/World.hpp"

Vector3 Forward(float yaw, float pitch) { return {cosf(pitch) * sinf(yaw), sinf(pitch), cosf(pitch) * cosf(yaw)}; }

Vector3 FlatForward(float yaw) { return {sinf(yaw), 0, cosf(yaw)}; }

Vector3 FlatRight(float yaw) { return {-cosf(yaw), 0, sinf(yaw)}; }

Vector3 EyePos(const Fighter& f) { return {f.pos.x, f.pos.y + f.eyeH - f.landDip, f.pos.z}; }

// How far the upper body leans (degrees, + = forward). Shared by the model and the head hitbox.
float PoseLean(const Fighter& p) {
    if (!p.alive) return 0.f;
    if (p.sliding) return -40.f;
    if (!p.grounded) return 5.f;
    const float horiz = sqrtf(p.vel.x * p.vel.x + p.vel.z * p.vel.z);
    const float crouch = Clamp((EYE_STAND - p.eyeH) / (EYE_STAND - EYE_CROUCH), 0, 1);
    return Lerp(4.f * Clamp(horiz / MOVE_SPEED, 0, 1), 18.f, crouch);
}

Vector3 HeadPos(const Fighter& p) {
    const float l = PoseLean(p) * DEG2RAD;
    const Vector3 f = FlatForward(p.yaw);
    return {p.pos.x + f.x * sinf(l) * 0.8f, p.pos.y + p.eyeH, p.pos.z + f.z * sinf(l) * 0.8f};
}

// Turn a flat direction toward another one, by at most maxAngle radians. Keeps the length.
static Vector3 TurnToward(Vector3 v, Vector3 target, float maxAngle) {
    const float len = sqrtf(v.x * v.x + v.z * v.z), tl = sqrtf(target.x * target.x + target.z * target.z);
    if (len < 1e-4f || tl < 1e-4f) return v;
    float a = atan2f(v.x, v.z), b = atan2f(target.x, target.z);
    const float d = WrapAngle(b - a);
    a += Clamp(d, -maxAngle, maxAngle);
    return {sinf(a) * len, v.y, cosf(a) * len};
}

void MoveFighter(Fighter& f, Vector3 wish, bool jump, bool crouch, float dt) {
    const bool wasGrounded = f.grounded;
    float horiz = sqrtf(f.vel.x * f.vel.x + f.vel.z * f.vel.z);
    f.slideCd = std::max(0.f, f.slideCd - dt);
    auto startSlide = [&]() {
        f.sliding = true;
        f.slideT = SLIDE_TIME;
        // Slide the way you're aiming: W slides where you look, A/D slide sideways.
        f.slideDir = Vector3Length(wish) > 0.1f ? Vector3Normalize(wish) : FlatForward(f.yaw);
        f.slideSpeed = Clamp(horiz + 5.f, 11.5f, 14.5f);
    };
    // Slide: press crouch while moving fast on the ground.
    if (crouch && !f.crouchHeld && !f.sliding && f.grounded && horiz > 5.f && f.slideCd <= 0) startSlide();
    f.crouchHeld = crouch;

    const float speed = MOVE_SPEED * (f.weapon == W_KNIFE ? 1.15f : 1.f) * (f.scopeT > 0.5f ? 0.55f : 1.f) *
                  (crouch && !f.sliding ? 0.5f : 1.f);
    if (f.sliding) {
        f.slideT -= dt;
        // Steer with the mouse: the slide turns toward where you're aiming (or where you look, with no keys held).
        const Vector3 aim = Vector3Length(wish) > 0.1f ? wish : FlatForward(f.yaw);
        f.slideDir = Vector3Normalize(TurnToward(f.slideDir, aim, SLIDE_TURN * dt));
        const float p = 1.f - f.slideT / SLIDE_TIME;
        const float sp = Lerp(f.slideSpeed, 4.f, p * p);
        if (f.grounded) { f.vel.x = f.slideDir.x * sp; f.vel.z = f.slideDir.z * sp; }
        const bool released = !crouch && (SLIDE_TIME - f.slideT) > 0.2f;
        if (f.slideT <= 0 || released || jump) { f.sliding = false; f.slideCd = 0.45f; }
    } else if (!f.grounded && horiz > speed) {
        // Fast in the air (after a slide-hop): keep the speed, but turn toward where you're aiming.
        const float drag = 1.f - 0.35f * dt;
        const Vector3 v = TurnToward({f.vel.x, 0, f.vel.z}, wish, AIR_TURN * dt);
        f.vel.x = v.x * drag;
        f.vel.z = v.z * drag;
    } else {
        const float accel = f.grounded ? 14.f : AIR_ACCEL;
        const Vector3 target = Vector3Scale(wish, speed);
        f.vel.x += (target.x - f.vel.x) * Clamp(accel * dt, 0, 1);
        f.vel.z += (target.z - f.vel.z) * Clamp(accel * dt, 0, 1);
    }
    if (jump && f.grounded) { f.vel.y = JUMP_V; f.grounded = false; }
    f.vel.y -= GRAVITY * dt;

    const float prevY = f.pos.y, fallSpeed = f.vel.y;
    f.pos.y += f.vel.y * dt;
    f.grounded = false;
    if (f.pos.y <= 0) { f.pos.y = 0; f.vel.y = 0; f.grounded = true; }
    // Land on top of boxes.
    for (auto& w : walls) {
        const bool overXZ = f.pos.x + RADIUS * 0.7f > w.bb.min.x && f.pos.x - RADIUS * 0.7f < w.bb.max.x &&
                      f.pos.z + RADIUS * 0.7f > w.bb.min.z && f.pos.z - RADIUS * 0.7f < w.bb.max.z;
        if (overXZ && prevY >= w.bb.max.y - 0.05f && f.pos.y < w.bb.max.y) {
            f.pos.y = w.bb.max.y; f.vel.y = 0; f.grounded = true;
        }
    }
    f.pos.x += f.vel.x * dt;
    f.pos.z += f.vel.z * dt;
    // Push out of walls horizontally (circle vs AABB).
    for (auto& w : walls) {
        if (f.pos.y >= w.bb.max.y - 0.05f || f.pos.y + 1.8f <= w.bb.min.y) continue;
        const float cx = Clamp(f.pos.x, w.bb.min.x, w.bb.max.x);
        const float cz = Clamp(f.pos.z, w.bb.min.z, w.bb.max.z);
        const float dx = f.pos.x - cx, dz = f.pos.z - cz;
        const float d2 = dx * dx + dz * dz;
        if (d2 < RADIUS * RADIUS) {
            if (d2 > 1e-6f) {
                const float d = sqrtf(d2), push = RADIUS - d;
                f.pos.x += dx / d * push; f.pos.z += dz / d * push;
            } else {  // somehow ended up inside the box, so pop out the shortest way
                const float px1 = f.pos.x - w.bb.min.x, px2 = w.bb.max.x - f.pos.x;
                const float pz1 = f.pos.z - w.bb.min.z, pz2 = w.bb.max.z - f.pos.z;
                const float m = std::min(std::min(px1, px2), std::min(pz1, pz2));
                if (m == px1) f.pos.x = w.bb.min.x - RADIUS; else if (m == px2) f.pos.x = w.bb.max.x + RADIUS;
                else if (m == pz1) f.pos.z = w.bb.min.z - RADIUS; else f.pos.z = w.bb.max.z + RADIUS;
            }
        }
    }
    // Landing: camera dip, and chain into another slide if crouch is held (slide-hop).
    if (f.grounded && !wasGrounded) {
        f.landDip = std::max(f.landDip, Clamp(-fallSpeed * 0.012f, 0.f, 0.12f));
        horiz = sqrtf(f.vel.x * f.vel.x + f.vel.z * f.vel.z);
        if (crouch && !f.sliding && horiz > 5.f && f.slideCd <= 0) startSlide();
    }
    f.landDip = std::max(0.f, f.landDip - dt * 0.4f);
    const float eyeTarget = f.sliding ? EYE_SLIDE : (crouch ? EYE_CROUCH : EYE_STAND);
    f.eyeH += (eyeTarget - f.eyeH) * Clamp(dt * 14.f, 0, 1);
    if (f.grounded && !f.sliding) f.walkPhase += sqrtf(f.vel.x * f.vel.x + f.vel.z * f.vel.z) * dt * 1.5f;
}
