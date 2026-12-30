// The sensitivity coach: measures your flicks in real matches and suggests a sensitivity.

#include "Coach.hpp"

#include "../core/Utils.hpp"
#include "Combat.hpp"
#include "Game.hpp"
#include "PlayerInput.hpp"
#include "../save/Profile.hpp"

// Watches each fast mouse "flick". When the mouse settles, it finds the enemy head nearest the
// crosshair and compares how far you turned with how far you needed to turn.
// Turned too far = overshoot (sensitivity too high); not far enough = undershoot (too low).
void CoachUpdate(const Fighter& me, float dt) {
    auto& c = game.coach;
    const float dyaw = WrapAngle(me.yaw - c.prevYaw), dpitch = me.pitch - c.prevPitch;
    c.prevYaw = me.yaw;
    c.prevPitch = me.pitch;
    const Vector2 stick = PadStick(true);  // aiming with the stick isn't a mouse flick, so the coach ignores it
    const bool padLook = stick.x != 0 || stick.y != 0;
    if (dt <= 0 || game.phase != PH_LIVE || padLook) { c.flicking = false; c.restYaw = me.yaw; c.restPitch = me.pitch; return; }
    const float speed = sqrtf(dyaw * dyaw + dpitch * dpitch) / dt;  // radians per second
    if (!c.flicking) {
        if (speed < 0.6f) { c.restYaw = me.yaw; c.restPitch = me.pitch; c.scope0 = me.scopeT; }  // last calm aim point
        if (speed > 2.0f) {
            // Measure from where the aim was last at rest, so the slow start of the flick counts too.
            c.flicking = true; c.t = 0; c.still = 0;
            c.y0 = c.restYaw; c.p0 = c.restPitch;
        }
        return;
    }
    c.t += dt;
    c.still = speed < 0.35f ? c.still + dt : 0.f;
    if (c.t > 0.8f) { c.flicking = false; return; }  // too slow to be a flick
    if (c.still < 0.06f) return;                      // still moving
    c.flicking = false;
    if (fabsf(me.scopeT - c.scope0) > 0.2f) return;   // scoped in/out mid-flick: zoom changed, skip
    const Vector3 eye = EyePos(me);
    float best = 0.21f, ty = 0, tp = 0;               // target must be within ~12 degrees of where you stopped
    bool found = false;
    for (auto& o : game.f) {
        if (!o.alive || o.team == me.team || !CanSee(me, o)) continue;
        const Vector3 d = Vector3Subtract(HeadPos(o), eye);
        const float yawT = atan2f(d.x, d.z), pitchT = atan2f(d.y, sqrtf(d.x * d.x + d.z * d.z));
        const float err = hypotf(WrapAngle(yawT - me.yaw), pitchT - me.pitch);
        if (err < best) { best = err; ty = yawT; tp = pitchT; found = true; }
    }
    if (!found) { return; }
    const float nx = WrapAngle(ty - c.y0), ny = tp - c.p0;          // turn needed
    const float ax = WrapAngle(me.yaw - c.y0), ay = me.pitch - c.p0; // turn made
    const float need2 = nx * nx + ny * ny;
    if (need2 < 0.07f * 0.07f || need2 > 1.2f * 1.2f) return; // ignore tiny adjustments and huge spins
    const float ratio = (ax * nx + ay * ny) / need2;
    if (ratio < 0.5f || ratio > 1.8f) return;                  // probably aiming at something else
    profile.sensSamples.push_back(profile.sens / ratio);
    if (profile.sensSamples.size() > 400) profile.sensSamples.erase(profile.sensSamples.begin());
    game.coachFlicks++;
}
