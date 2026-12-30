// Fighters: aim directions, head and eye positions, and movement (walking, jumping, sliding, ramps).

#include "Fighter.hpp"

#include "../core/Utils.hpp"
#include "../world/World.hpp"

// --- Directions and body positions ---
Vector3 Forward(float yaw, float pitch) { return {cosf(pitch) * sinf(yaw), sinf(pitch), cosf(pitch) * cosf(yaw)}; }

Vector3 FlatForward(float yaw) { return {sinf(yaw), 0, cosf(yaw)}; }

Vector3 FlatRight(float yaw) { return {-cosf(yaw), 0, sinf(yaw)}; }

Vector3 EyePos(const Fighter& f) { return {f.pos.x, f.pos.y + f.eyeH - f.landDip, f.pos.z}; }

// How far the upper body leans (degrees, + = forward). Shared by the model and the head hitbox.
float PoseLean(const Fighter& character) {
    if (!character.alive)    { return  0.f;  }
    if (character.sliding)   { return -40.f; }
    if (!character.grounded) { return  5.f;  }
    const float horiz = sqrtf(character.vel.x * character.vel.x + character.vel.z * character.vel.z);
    const float crouch = Clamp((EYE_STAND - character.eyeH) / (EYE_STAND - EYE_CROUCH), 0, 1);
    return Lerp(4.f * Clamp(horiz / MOVE_SPEED, 0, 1), 18.f, crouch);
}

Vector3 HeadPos(const Fighter& character) {
    const float   lean = PoseLean(character) * DEG2RAD;
    const Vector3 forward  = FlatForward(character.yaw);
    return {character.pos.x + forward.x * sinf(lean) * 0.8f, character.pos.y + character.eyeH, character.pos.z + forward.z * sinf(lean) * 0.8f};
}

// --- Movement ---
// Turn a flat direction toward another one, by at most maxAngle radians. Keeps the length.
static Vector3 TurnToward(Vector3 v, Vector3 target, float maxAngle) {
    const float len = sqrtf(v.x * v.x + v.z * v.z), tl = sqrtf(target.x * target.x + target.z * target.z);
    if (len < 1e-4f || tl < 1e-4f) return v;
    float a = atan2f(v.x, v.z), b = atan2f(target.x, target.z);
    const float d = WrapAngle(b - a);
    a += Clamp(d, -maxAngle, maxAngle);
    return {sinf(a) * len, v.y, cosf(a) * len};
}

// kai: any higher and crates turn into stairs. any lower and ramps feel sticky. leave it.
static const float STEP_UP = 0.5f;   // tallest step you can walk up without jumping

void MoveFighter(Fighter& character, Vector3 wish, bool jump, bool crouch, float dt) {
    const bool wasGrounded = character.grounded;
    float horiz = sqrtf(character.vel.x * character.vel.x + character.vel.z * character.vel.z);
    character.slideCd = std::max(0.f, character.slideCd - dt);
    auto startSlide = [&]() {
        character.sliding = true;
        character.slideT = SLIDE_TIME;
        // Slide the way you're aiming: W slides where you look, A/D slide sideways.
        character.slideDir = Vector3Length(wish) > 0.1f ? Vector3Normalize(wish) : FlatForward(character.yaw);
        character.slideSpeed = Clamp(horiz + 5.f, 11.5f, 14.5f);
    };
    // Slide: press crouch while moving fast on the ground.
    if (crouch && !character.crouchHeld && !character.sliding && character.grounded && horiz > 5.f && character.slideCd <= 0) {
        startSlide();
    }
    character.crouchHeld = crouch;

    const float speed = MOVE_SPEED * (character.weapon == W_KNIFE ? 1.15f : 1.f) * (character.scopeT > 0.5f ? 0.55f : 1.f) *
                    (crouch && !character.sliding ? 0.5f : 1.f);
    if (character.sliding) {
        character.slideT -= dt;
        // Steer with the mouse: the slide turns toward where you're aiming (or where you look, with no keys held).
        const Vector3 aim = Vector3Length(wish) > 0.1f ? wish : FlatForward(character.yaw);
        character.slideDir = Vector3Normalize(TurnToward(character.slideDir, aim, SLIDE_TURN * dt));
        const float p = 1.f - character.slideT / SLIDE_TIME;
        const float sp = Lerp(character.slideSpeed, 4.f, p * p);
        if (character.grounded) {
            character.vel.x = character.slideDir.x * sp; character.vel.z = character.slideDir.z * sp;
        }
        const bool released = !crouch && (SLIDE_TIME - character.slideT) > 0.2f;
        if (character.slideT <= 0 || released || jump) {
            character.sliding = false; character.slideCd = 0.45f;
        }
    } else if (!character.grounded && horiz > speed) {
        // Fast in the air (after a slide-hop): keep the speed, but turn toward where you're aiming.
        const float drag = 1.f - 0.35f * dt;
        const Vector3 v = TurnToward({character.vel.x, 0, character.vel.z}, wish, AIR_TURN * dt);
        character.vel.x = v.x * drag;
        character.vel.z = v.z * drag;
    } else {
        const float accel = character.grounded ? 14.f : AIR_ACCEL;
        const Vector3 target = Vector3Scale(wish, speed);
        character.vel.x += (target.x - character.vel.x) * Clamp(accel * dt, 0, 1);
        character.vel.z += (target.z - character.vel.z) * Clamp(accel * dt, 0, 1);
    }
    if (jump && character.grounded) { character.vel.y = JUMP_V; character.grounded = false; }
    character.vel.y -= GRAVITY * dt;

    const float prevY = character.pos.y, fallSpeed = character.vel.y;
    character.pos.y += character.vel.y * dt;
    character.grounded = false;
    if (character.pos.y <= 0) { character.pos.y = 0; character.vel.y = 0; character.grounded = true; }
    // Land on top of boxes.
    for (auto& w : walls) {
        const bool overXZ = character.pos.x + RADIUS * 0.7f > w.bb.min.x && character.pos.x - RADIUS * 0.7f < w.bb.max.x &&
                      character.pos.z + RADIUS * 0.7f > w.bb.min.z && character.pos.z - RADIUS * 0.7f < w.bb.max.z;
        if (overXZ && prevY >= w.bb.max.y - 0.05f && character.pos.y < w.bb.max.y) {
            character.pos.y = w.bb.max.y; character.vel.y = 0; character.grounded = true;
        }
    }
    character.pos.x += character.vel.x * dt;
    character.pos.z += character.vel.z * dt;
    // Ramps: stand on the slope. Walking down, stay stuck to it instead of skipping off the top in little hops.
    for (const Ramp& r : ramps) {
        if (character.pos.x < r.bb.min.x || character.pos.x > r.bb.max.x || character.pos.z < r.bb.min.z || character.pos.z > r.bb.max.z) continue;
        const float h = RampHeight(r, character.pos.x, character.pos.z);
        const float above = (wasGrounded && character.vel.y <= 0) ? 0.35f : 0.f;   // how far down it pulls you on
        if (character.vel.y <= 0 && character.pos.y <= h + above && character.pos.y >= h - STEP_UP) {
            character.pos.y = h; character.vel.y = 0; character.grounded = true;
        }
    }
    // Push out of walls horizontally (circle vs AABB).
    for (auto& w : walls) {
        if (character.pos.y >= w.bb.max.y - 0.05f || character.pos.y + 1.8f <= w.bb.min.y) continue;
        const float cx = Clamp(character.pos.x, w.bb.min.x, w.bb.max.x);
        const float cz = Clamp(character.pos.z, w.bb.min.z, w.bb.max.z);
        const float dx = character.pos.x - cx, dz = character.pos.z - cz;
        const float d2 = dx * dx + dz * dz;
        // Low ledges (stairs, kerbs): step up onto them instead of being stopped.
        if (d2 < RADIUS * RADIUS && character.grounded && w.bb.max.y - character.pos.y <= STEP_UP) {
            character.pos.y = w.bb.max.y;
            continue;
        }
        if (d2 < RADIUS * RADIUS) {
            if (d2 > 1e-6f) {
                const float d = sqrtf(d2), push = RADIUS - d;
                character.pos.x += dx / d * push; character.pos.z += dz / d * push;
            } else {  // somehow ended up inside the box, so pop out the shortest way
                const float px1 = character.pos.x - w.bb.min.x, px2 = w.bb.max.x - character.pos.x;
                const float pz1 = character.pos.z - w.bb.min.z, pz2 = w.bb.max.z - character.pos.z;
                const float m = std::min(std::min(px1, px2), std::min(pz1, pz2));
                if (m == px1) { character.pos.x = w.bb.min.x - RADIUS; }
                else if (m == px2) { character.pos.x = w.bb.max.x + RADIUS; }
                else if (m == pz1) { character.pos.z = w.bb.min.z - RADIUS; }
                else { character.pos.z = w.bb.max.z + RADIUS; }
            }
        }
    }
    // The sides and high end of a ramp are solid where the slope is too high to step onto.
    for (const Ramp& r : ramps) {
        if (character.pos.y + 1.8f <= r.bb.min.y || character.pos.y >= r.bb.max.y - 0.05f) continue;
        const float cx = Clamp(character.pos.x, r.bb.min.x, r.bb.max.x);
        const float cz = Clamp(character.pos.z, r.bb.min.z, r.bb.max.z);
        const float dx = character.pos.x - cx, dz = character.pos.z - cz;
        const float d2 = dx * dx + dz * dz;
        if (d2 >= RADIUS * RADIUS || d2 < 1e-6f) continue;   // not touching, or standing on it (handled above)
        if (character.pos.y >= RampHeight(r, cx, cz) - STEP_UP) continue;   // low enough to walk onto
        const float d = sqrtf(d2), push = RADIUS - d;
        character.pos.x += dx / d * push; character.pos.z += dz / d * push;
    }
    // Landing: camera dip, and chain into another slide if crouch is held (slide-hop).
    if (character.grounded && !wasGrounded) {
        character.landDip = std::max(character.landDip, Clamp(-fallSpeed * 0.012f, 0.f, 0.12f));
        horiz = sqrtf(character.vel.x * character.vel.x + character.vel.z * character.vel.z);
        if (crouch && !character.sliding && horiz > 5.f && character.slideCd <= 0) {
            startSlide();
        }
    }
    character.landDip = std::max(0.f, character.landDip - dt * 0.4f);
    const float eyeTarget = character.sliding ? EYE_SLIDE : (crouch ? EYE_CROUCH : EYE_STAND);
    character.eyeH += (eyeTarget - character.eyeH) * Clamp(dt * 14.f, 0, 1);
    if (character.grounded && !character.sliding) {
        character.walkPhase += sqrtf(character.vel.x * character.vel.x + character.vel.z * character.vel.z) * dt * 1.5f;
    }
}
