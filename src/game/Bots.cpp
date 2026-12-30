// Bot AI: where each bot walks (lanes, high spots, the nearest enemy) and how it aims, shoots and knifes.

#include "Bots.hpp"

#include "../core/Utils.hpp"
#include "Combat.hpp"
#include "Fighter.hpp"
#include "Game.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"
#include "../world/Nav.hpp"
#include "../world/World.hpp"

// --- Getting around the map ---
// Where each bot is walking: an opening spot picked at the start of the round (a lane or a high point),
// then the nearest enemy. Paths come from the navigation grid (world/Nav.cpp).
struct BotNav {
    int     round  = -1;
    Vector3 seenAt{};          // where the bot was last frame (a big jump means it respawned)
    NavPath path;
    size_t  idx    = 0;        // the point we're walking to
    Vector3 goal{};            // what the path was planned to
    float   replanT = 0;
    int     phase  = 0;        // 0: going to the opening spot, 1: hunting
    float   phaseT = 0;
    int     stuck  = 0;
};
static std::vector<BotNav> navs;

static float FlatDist(Vector3 a, Vector3 b) { return sqrtf((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }

// Start of a round: pick somewhere to go first, so the bots spread out over the map instead of all
// running the same line.
// mira: before this, every bot ran the same line and they died in a conga line. it was beautiful. it was awful.
static void PickOpening(const Fighter& b, BotNav& nv, float skill) {
    const float fwd = b.pos.z < 0 ? 1.f : -1.f;   // toward the other half
    Vector3 spot;
    if (frand(0, 1) < Lerp(0.15f, 0.4f, skill)) {   // a high spot: platform, catwalk, tower, shed roof
        spot = NavRandomPoint(-arenaX, fwd * -arenaZ * 0.55f, arenaX, fwd * arenaZ * 0.1f, 1.5f);
    } else {                                        // a lane: left, middle or right
        const float lx = (irand(0, 2) - 1) * arenaX * 0.6f;
        const float lz = fwd * frand(-0.2f, 0.25f) * arenaZ;
        spot = NavRandomPoint(lx - 3, lz - 3, lx + 3, lz + 3);
    }
    nv.phase = FindPath(b.pos, spot, nv.path) ? 0 : 1;
    nv.goal = spot; nv.idx = 0; nv.phaseT = 0; nv.replanT = 0; nv.stuck = 0;
}

// Walk along the path: returns the direction to go, and whether to jump up the next ledge.
static Vector3 FollowPath(const Fighter& b, BotNav& nv, bool& jump) {
    const std::vector<Vector3>& pts = nv.path.points;
    if (pts.empty()) return {0, 0, 0};
    while (nv.idx + 1 < pts.size() && FlatDist(b.pos, pts[nv.idx]) < 0.6f && fabsf(b.pos.y - pts[nv.idx].y) < 1.2f) nv.idx++;
    const Vector3 p = pts[nv.idx];
    const float d = FlatDist(b.pos, p);
    if (nv.idx + 1 == pts.size() && d < 0.6f) return {0, 0, 0};   // arrived
    if (nv.path.jump[nv.idx] && d < 1.4f && b.grounded && p.y - b.pos.y > 0.4f) jump = true;
    return {(p.x - b.pos.x) / std::max(d, 0.01f), 0, (p.z - b.pos.z) / std::max(d, 0.01f)};
}

// Bot skill from 0 to 1. Easy, Normal and Hard are fixed; Adaptive moves up and down with how you're doing.

// --- Each bot, every frame ---
// juno: the bots aren't cheating. they're just better than you. (not better than me.)
static float BotSkill() {
    const float fixedSkill[] = {0.15f, 0.5f, 0.85f};
    return profile.difficulty < 3 ? fixedSkill[profile.difficulty] : profile.botSkill;
}

void UpdateBot(int id, float dt, bool frozen) {
    Fighter& b = game.f[id];
    UpdateWeaponTimers(b, dt);
    if (frozen) { MoveFighter(b, {0, 0, 0}, false, false, dt); return; }

    const float skill = BotSkill();
    if (navs.size() < game.f.size()) navs.resize(game.f.size());
    BotNav& nv = navs[id];
    if (nv.round != game.round || Vector3Distance(nv.seenAt, b.pos) > 4.f) { nv.round = game.round; PickOpening(b, nv, skill); }
    nv.seenAt = b.pos;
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
    // Nobody in sight: walk the path (to the opening spot, then toward the nearest enemy).
    Vector3 pathWish{0, 0, 0};
    if (focus >= 0 && vis < 0 && NavReady()) {
        nv.phaseT += dt;
        nv.replanT -= dt;
        if (nv.phase == 0 && (nv.phaseT > 14.f || (nv.path.points.size() > 0 && nv.idx + 1 >= nv.path.points.size() &&
                                                   FlatDist(b.pos, nv.path.points.back()) < 1.5f))) {
            nv.phase = 1; nv.replanT = 0;
        }
        if (nv.phase == 1) {
            const Vector3 enemy = game.f[focus].pos;
            if (nv.replanT <= 0 || FlatDist(enemy, nv.goal) > 3.f) {
                NavPath fresh;
                if (FindPath(b.pos, enemy, fresh)) {
                    // Keep going the way we're going unless the new route is clearly shorter: otherwise a bot
                    // with two equal ways round (like the two ends of a spawn shelter) keeps turning back.
                    const std::vector<Vector3>& pts = nv.path.points;
                    bool take = pts.empty() || nv.idx + 1 >= pts.size() || nv.stuck > 0;
                    if (!take) {
                        float left = FlatDist(b.pos, pts[nv.idx]);
                        for (size_t k = nv.idx + 1; k < pts.size(); k++) left += Vector3Distance(pts[k - 1], pts[k]);
                        left += FlatDist(pts.back(), enemy);
                        const bool sameWay = fresh.points.size() > 1 && FlatDist(fresh.points[1], pts[nv.idx]) < 3.f;
                        take = sameWay || fresh.length < left * 0.8f;
                    }
                    if (take) { nv.path = fresh; nv.idx = 0; }
                } else if (nv.path.points.empty() || nv.idx + 1 >= nv.path.points.size()) {
                    nv.path.points.clear();
                }
                nv.goal = enemy;
                nv.replanT = frand(0.9f, 1.5f);
            }
        }
        pathWish = FollowPath(b, nv, jump);
    }
    if (focus >= 0) {
        const Fighter& t = game.f[focus];
        Vector3 aimPoint = {t.pos.x, t.pos.y + (irand(0, 3) == 0 ? t.eyeH : t.eyeH * 0.68f), t.pos.z};
        // Walking with nobody in sight: look where we're going (a little ahead along the path).
        if (vis < 0 && !nv.path.points.empty()) {
            const Vector3 ahead = nv.path.points[std::min(nv.idx + 1, nv.path.points.size() - 1)];
            if (FlatDist(ahead, b.pos) > 1.f) aimPoint = {ahead.x, ahead.y + b.eyeH, ahead.z};
            else aimPoint = {b.pos.x + pathWish.x * 8, b.pos.y + b.eyeH, b.pos.z + pathWish.z * 8};
        }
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
            if (!nv.path.points.empty()) {
                // Follow the path; after getting stuck, veer off it for a moment.
                const float yaw = atan2f(pathWish.x, pathWish.z) + b.moveYawOffset;
                wish = Vector3Length(pathWish) > 0.1f ? FlatForward(yaw) : Vector3{0, 0, 0};
            } else {
                // No path (no map grid, or nowhere to go): head straight for them and sidestep walls.
                Vector3 to = Vector3Subtract(t.pos, b.pos);
                to.y = 0;
                const float moveYaw = atan2f(to.x, to.z) + b.moveYawOffset;
                wish = FlatForward(moveYaw);
                const Ray probe{{b.pos.x, b.pos.y + 0.5f, b.pos.z}, wish};
                if (RayWalls(probe, 1.6f) < 1.6f && b.avoidT <= 0) {
                    b.moveYawOffset = (irand(0, 1) ? 1 : -1) * PI / 2;
                    b.avoidT = frand(0.6f, 1.4f);
                }
            }
            if (b.ammo < MAG_SIZE && b.reloadT <= 0 && b.weapon == W_SNIPER) b.reloadT = RELOAD_TIME;
        }
    }
    b.avoidT -= dt;
    if (b.avoidT <= 0) b.moveYawOffset = 0;
    // If we've barely moved for a while we're stuck on something: plan a fresh path from here, and if that
    // doesn't help, jump and veer off in a random direction for a moment.
    b.stuckT += dt;
    if (b.stuckT > 0.8f) {
        if (Vector3Distance(b.pos, b.lastPos) < 0.6f && Vector3Length(wish) > 0.1f) {
            nv.stuck++;
            nv.replanT = 0;
            if (nv.phase == 0) FindPath(b.pos, nv.goal, nv.path), nv.idx = 0;
            if (nv.stuck >= 2) {
                jump = true;
                b.moveYawOffset = frand(-PI / 2, PI / 2);
                b.avoidT = 0.6f;
            }
        } else {
            nv.stuck = 0;
        }
        b.lastPos = b.pos;
        b.stuckT = 0;
    }
    if (Vector3Length(wish) > 1) wish = Vector3Normalize(wish);
    b.crouchHoldT -= dt;
    MoveFighter(b, wish, jump, b.crouchHoldT > 0, dt);
}
