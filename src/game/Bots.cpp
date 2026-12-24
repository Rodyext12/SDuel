#include "Bots.hpp"
#include "../core/Utils.hpp"
#include "Combat.hpp"
#include "Fighter.hpp"
#include "Game.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"
#include "../world/World.hpp"

// Bot skill from 0 to 1. Easy, Normal and Hard are fixed; Adaptive moves up and down with how you're doing.

static float BotSkill() {
    const float fixedSkill[] = {0.15f, 0.5f, 0.85f};
    return profile.difficulty < 3 ? fixedSkill[profile.difficulty] : profile.botSkill;
}

void UpdateBot(int id, float dt, bool frozen) {
    Fighter& b = game.f[id];
    UpdateWeaponTimers(b, dt);
    if (frozen) { MoveFighter(b, {0, 0, 0}, false, false, dt); return; }

    const float skill = BotSkill();
    const float reaction = Lerp(1.05f, 0.3f, skill), aimErr = Lerp(0.055f, 0.012f, skill), turnRate = Lerp(5.f, 9.5f, skill);
    // Habits picked up from the player this match (only used by bots fighting the player).
    const bool vsPlayer = b.team != game.f[0].team;
    const bool playerKnifes = vsPlayer && game.habit.knifeKills >= 2 && game.habit.knifeKills > game.habit.sniperKills;

    // Go for the closest enemy we can actually see. If nobody's in sight, head toward the closest one anyway.
    int vis = -1, any = -1; float bestVis = 1e9f, bestAny = 1e9f;
    for (size_t i = 0; i < game.f.size(); i++) {
        const Fighter& o = game.f[i];
        if ((int)i == id || !o.alive || o.team == b.team) { continue; }
        const float d = Vector3Distance(b.pos, o.pos);
        if (d < bestAny) { bestAny = d; any = (int)i; }
        if (d < bestVis && CanSee(b, o)) { bestVis = d; vis = (int)i; }
    }
    if (vis != b.target) { b.target = vis; b.reactT = reaction * frand(0.8f, 1.4f); }

    Vector3 wish{0, 0, 0};
    bool jump = false;
    const int focus = vis >= 0 ? vis : any;
    if (focus >= 0) {
        const Fighter& t = game.f[focus];
        Vector3 aimPoint = {t.pos.x, t.pos.y + (irand(0, 3) == 0 ? t.eyeH : t.eyeH * 0.68f), t.pos.z};
        // Pre-aim: with nobody in sight, watch the spot the player keeps getting kills from.
        if (vis < 0 && vsPlayer && skill > 0.3f) {
            float bestS = 40.f;
            for (auto& sp : game.habit.spots) {
                const float ds = Vector3Distance(b.pos, sp);
                if (ds < bestS && ds > 4.f) { bestS = ds; aimPoint = {sp.x, sp.y + 1.5f, sp.z}; }
            }
        }
        const Vector3 d = Vector3Subtract(aimPoint, EyePos(b));
        const float wantYaw = atan2f(d.x, d.z);
        const float wantPitch = atan2f(d.y, sqrtf(d.x * d.x + d.z * d.z));
        const float turn = (vis >= 0 ? turnRate : turnRate * 0.45f) * dt;
        float dy = wantYaw - b.yaw;
        while (dy > PI) dy -= 2 * PI;
        while (dy < -PI) dy += 2 * PI;
        b.yaw += Clamp(dy, -turn, turn);
        b.pitch += Clamp(wantPitch - b.pitch, -turn, turn);
        const float dist = Vector3Distance(b.pos, t.pos);
        const bool aimed = fabsf(dy) < 0.08f;

        if (vis >= 0) {
            b.reactT -= dt;
            // Close range: pull the knife and rush - unless the player has been winning knife fights,
            // in which case keep the distance and shoot instead.
            const bool rush = dist < 9.f && !(playerKnifes && t.isPlayer && dist > 3.f);
            if (rush) {
                SwapWeapon(b, W_KNIFE);
                wish = FlatForward(b.yaw);
                if (!b.sliding && b.slideCd <= 0 && dist > 3.5f && frand(0, 1) < dt * Lerp(0.8f, 3.5f, skill)) b.crouchHoldT = 0.7f;
                if (dist < 2.2f && aimed) KnifeAttack(id, irand(0, 2) == 0);
            } else {
                SwapWeapon(b, W_SNIPER);
                // Keep strafing while shooting so we're never a free kill.
                b.strafeT -= dt;
                if (b.strafeT <= 0) {
                    b.strafeDir = irand(0, 1) ? 1.f : -1.f;
                    b.strafeT = frand(0.35f, 1.1f);
                    if (frand(0, 1) < Lerp(0.05f, 0.35f, skill)) b.crouchHoldT = 0.6f;  // slide-strafe
                }
                wish = Vector3Scale(FlatRight(b.yaw), b.strafeDir);
                if (dist > 22) wish = Vector3Add(wish, Vector3Scale(FlatForward(b.yaw), 0.8f));
                if (dist < 9.f) wish = Vector3Add(wish, Vector3Scale(FlatForward(b.yaw), -0.9f));  // back away from a knifer
                b.jumpT -= dt;
                if (b.jumpT <= 0) { jump = irand(0, 4) == 0; b.jumpT = frand(0.8f, 2.f); }
                if (b.reactT <= 0 && b.fireCd <= 0 && b.reloadT <= 0) {
                    b.wantScope = true;  // quick-scope
                    if (b.scopeT >= 0.95f && aimed) {
                        const float tSpeed = sqrtf(t.vel.x * t.vel.x + t.vel.z * t.vel.z);
                        b.aimNoise = aimErr * (1.f + tSpeed / 8.f * Lerp(1.f, 0.4f, skill)) * frand(0.3f, 1.3f);
                        FireSniper(id);
                        b.reactT = frand(0.1f, 0.3f) * Lerp(1.4f, 0.7f, skill);
                    }
                }
            }
        } else {
            b.wantScope = false;
            SwapWeapon(b, dist < 12 && !(playerKnifes) ? W_KNIFE : W_SNIPER);
            Vector3 to = Vector3Subtract(t.pos, b.pos);
            to.y = 0;
            const float moveYaw = atan2f(to.x, to.z) + b.moveYawOffset;
            wish = FlatForward(moveYaw);
            // Cheap obstacle avoidance: if there's a wall right in front of us, sidestep for a moment.
            const Ray probe{{b.pos.x, b.pos.y + 0.5f, b.pos.z}, wish};
            if (RayWalls(probe, 1.6f) < 1.6f && b.avoidT <= 0) {
                b.moveYawOffset = (irand(0, 1) ? 1 : -1) * PI / 2;
                b.avoidT = frand(0.6f, 1.4f);
            }
            if (b.ammo < MAG_SIZE && b.reloadT <= 0 && b.weapon == W_SNIPER) b.reloadT = RELOAD_TIME;
        }
    }
    b.avoidT -= dt;
    if (b.avoidT <= 0) b.moveYawOffset = 0;
    // If we've barely moved for a while we're probably stuck on something: jump and try a random direction.
    b.stuckT += dt;
    if (b.stuckT > 0.8f) {
        if (Vector3Distance(b.pos, b.lastPos) < 0.6f && Vector3Length(wish) > 0.1f) {
            jump = true;
            b.moveYawOffset = frand(-PI, PI);
            b.avoidT = 1.f;
        }
        b.lastPos = b.pos;
        b.stuckT = 0;
    }
    if (Vector3Length(wish) > 1) wish = Vector3Normalize(wish);
    b.crouchHoldT -= dt;
    MoveFighter(b, wish, jump, b.crouchHoldT > 0, dt);
}
