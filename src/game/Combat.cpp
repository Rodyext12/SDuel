#include "Combat.hpp"
#include "../core/Utils.hpp"
#include "Game.hpp"
#include "../net/Client.hpp"
#include "../net/Host.hpp"
#include "../net/Multiplayer.hpp"
#include "../range/Range.hpp"
#include "../render/ViewModel.hpp"
#include "../skins/Skins.hpp"
#include "../world/World.hpp"

struct Hit { int who = -1; bool head = false; float dist = 1e9f; Vector3 point{}; };

static Hit Raycast(Vector3 origin, Vector3 dir, int ignore, float maxDist = 300.f) {
    const Ray r{origin, dir};
    Hit h;
    h.dist = RayWalls(r, maxDist);
    for (size_t i = 0; i < game.f.size(); i++) {
        const Fighter& o = game.f[i];
        if ((int)i == ignore || !o.alive) continue;
        const RayCollision hc = GetRayCollisionSphere(r, HeadPos(o), 0.26f);
        if (hc.hit && hc.distance < h.dist) { h.dist = hc.distance; h.who = (int)i; h.head = true; }
        const BoundingBox body{{o.pos.x - 0.32f, o.pos.y, o.pos.z - 0.32f}, {o.pos.x + 0.32f, o.pos.y + o.eyeH - 0.18f, o.pos.z + 0.32f}};
        const RayCollision bc = GetRayCollisionBox(r, body);
        if (bc.hit && bc.distance < h.dist) { h.dist = bc.distance; h.who = (int)i; h.head = false; }
    }
    if (h.dist > maxDist) h.dist = maxDist;
    h.point = Vector3Add(origin, Vector3Scale(dir, h.dist));
    return h;
}

bool CanSee(const Fighter& a, const Fighter& b) {
    const Vector3 from = EyePos(a), to = {b.pos.x, b.pos.y + b.eyeH * 0.75f, b.pos.z};
    const Vector3 d = Vector3Subtract(to, from);
    const float dist = Vector3Length(d);
    if (dist > 90) return false;
    return RayWalls({from, Vector3Scale(d, 1 / dist)}, dist) >= dist;
}

void Damage(int victim, int attacker, float dmg, bool head, const char* how) {
    Fighter& v = game.f[victim];
    if (!v.alive) return;
    if (NetIsClient()) {  // in an online match the host decides; just report the hit
        if (attacker == 0) { game.hitMarkerT = 0.25f; game.hitWasKill = dmg >= v.hp; NetClientHit(victim, dmg, head, how); }
        return;
    }
    v.hp -= dmg;
    if (victim == 0) game.damageFlash = 0.5f;
    if (attacker == 0) { game.hitMarkerT = 0.25f; game.hitWasKill = v.hp <= 0; }
    if (v.hp <= 0) {
        v.alive = false; v.hp = 0; v.deaths++;
        const Vector3 away = Vector3Subtract(v.pos, game.f[attacker].pos);
        v.fallYaw = atan2f(away.x, away.z);  // fall away from the attacker
        v.deathT = 0;
        v.sliding = false;
        if (victim == 0) { game.deathCamT = 2.2f; game.killerId = attacker; }
        Fighter& a = game.f[attacker];
        a.kills++;
        if (attacker == 0) game.coinsEarned += 10;
        game.feed.push_back({a.name, v.name, a.team, v.team, how[0] == 'S' ? W_SNIPER : W_KNIFE, head, 5.f});
        if (attacker == 0) {
            game.killPopT = 2.2f; game.killPopName = v.name; game.killPopHead = head;
            game.roundKills++;
            if (how[0] == 'S') game.habit.sniperKills++; else game.habit.knifeKills++;
            game.habit.spots.push_back(a.pos);  // bots will start watching the spots you get kills from
            if (game.habit.spots.size() > 6) game.habit.spots.erase(game.habit.spots.begin());
        }
        if (game.feed.size() > 6) game.feed.erase(game.feed.begin());
        NetOnKill(victim, attacker, how[0] == 'S' ? W_SNIPER : W_KNIFE, head);
    }
}

void FireSniper(int id) {
    Fighter& p = game.f[id];
    if (p.fireCd > 0 || p.reloadT > 0 || p.ammo <= 0 || p.swapT > 0) return;
    Vector3 dir = Forward(p.yaw, p.pitch);
    const float horizSpeed = sqrtf(p.vel.x * p.vel.x + p.vel.z * p.vel.z);
    float spread = Lerp(0.09f, 0.0f, Clamp(p.scopeT, 0, 1)) + (p.grounded ? 0 : 0.035f) + (horizSpeed > 5 ? 0.006f : 0) + (p.sliding ? 0.015f : 0);
    if (!p.isPlayer) spread = p.aimNoise;
    if (game.screen == SCR_RANGE) spread = 0;  // the range measures your aim, not weapon spread
    const Vector3 jitter = {frand(-1, 1), frand(-1, 1), frand(-1, 1)};
    dir = Vector3Normalize(Vector3Add(dir, Vector3Scale(jitter, spread)));
    const Vector3 o = EyePos(p);
    const Hit h = Raycast(o, dir, id);
    const Vector3 muzzle = Vector3Add(o, Vector3Add(Vector3Scale(FlatRight(p.yaw), 0.25f), Vector3{0, -0.2f, 0}));
    game.tracers.push_back({muzzle, h.point, 0.35f, p.isPlayer ? Color{255, 240, 150, 255} : Color{255, 120, 90, 255}});
    NetOnTracer(id, muzzle, h.point, game.tracers.back().c);
    if (h.who >= 0 && game.f[h.who].team != p.team) Damage(h.who, id, 100, h.head, "SNIPER");
    p.ammo--;
    p.fireCd = BOLT_TIME;
    p.recoilT = 1.f;
    p.wantScope = false;
    p.scopeT = 0;  // bolt action: you drop out of the scope after every shot
    if (p.isPlayer) {
        view.punch = 0.045f; view.muzzleT = 0.06f; view.inspectT = 0;
        view.charmVel.y += 7.f; view.charmVel.x += frand(-3.f, 3.f);
    }
    if (p.ammo == 0) p.reloadT = RELOAD_TIME;
    if (game.screen == SCR_RANGE && id == 0) { p.fireCd = 0.35f; p.ammo = MAG_SIZE; p.reloadT = 0; RangeOnShot(); }
}

void KnifeAttack(int id, bool heavy) {
    Fighter& p = game.f[id];
    if (p.knifeCd > 0 || p.swapT > 0) return;
    p.knifeCd = heavy ? 1.0f : 0.45f;
    p.swingT = 1.f;
    p.swingSide = -p.swingSide;
    p.heavySwing = heavy;
    if (p.isPlayer) view.inspectT = 0;
    const Vector3 fwd = FlatForward(p.yaw);
    int best = -1; float bestD = 2.4f;
    for (size_t i = 0; i < game.f.size(); i++) {
        const Fighter& o = game.f[i];
        if ((int)i == id || !o.alive || o.team == p.team) continue;
        Vector3 d = Vector3Subtract(o.pos, p.pos); d.y = 0;
        const float dist = Vector3Length(d);
        if (dist > bestD || fabsf(o.pos.y - p.pos.y) > 1.6f) continue;
        if (dist > 0.01f && Vector3DotProduct(Vector3Scale(d, 1 / dist), fwd) < 0.55f) continue;
        best = (int)i; bestD = dist;
    }
    if (best < 0) return;
    const Fighter& o = game.f[best];
    const bool backstab = Vector3DotProduct(FlatForward(o.yaw), fwd) > 0.5f;
    const float dmg = backstab ? 100 : (heavy ? 65 : 34);
    Damage(best, id, dmg, false, backstab ? "BACKSTAB" : "KNIFE");
}

void SwapWeapon(Fighter& p, int w) {
    if (p.weapon == w) return;
    p.weapon = w;
    p.swapT = 0.35f;
    if (p.isPlayer) { view.inspectT = 0; game.labelT = 2.5f; }
    p.scopeT = 0; p.wantScope = false;
}

void UpdateWeaponTimers(Fighter& p, float dt) {
    p.fireCd = std::max(0.f, p.fireCd - dt);
    p.knifeCd = std::max(0.f, p.knifeCd - dt);
    p.swapT = std::max(0.f, p.swapT - dt);
    p.swingT = std::max(0.f, p.swingT - dt * (p.heavySwing ? 1.7f : 3.5f));
    p.recoilT = std::max(0.f, p.recoilT - dt * 4.f);
    if (p.reloadT > 0) {
        p.reloadT -= dt;
        p.wantScope = false;
        if (p.reloadT <= 0) { p.reloadT = 0; p.ammo = MAG_SIZE; }
    }
    const bool canScope = p.weapon == W_SNIPER && p.wantScope && p.fireCd <= BOLT_TIME - 0.35f && p.reloadT <= 0 && p.swapT <= 0;
    p.scopeT = Clamp(p.scopeT + (canScope ? dt : -dt * 2) / SCOPE_TIME, 0, 1);
}
