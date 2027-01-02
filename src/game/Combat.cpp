// Combat: hit detection, damage and kills, firing the sniper, knife attacks and weapon timers.

#include "Combat.hpp"

#include "../core/Utils.hpp"
#include "Game.hpp"
#include "KillCam.hpp"
#include "../net/Client.hpp"
#include "../net/Host.hpp"
#include "../net/Multiplayer.hpp"
#include "../range/Range.hpp"
#include "../render/ViewModel.hpp"
#include "../skins/Skins.hpp"
#include "../world/World.hpp"

// --- Hit detection ---
struct Hit {
    int     who  = -1;
    bool    head =  false;
    float   dist =  1e9f;
    Vector3 point{};
};

// mira: if a shot goes through a wall it's not this function. (it's probably this function.)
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

// --- Damage and kills ---
void Damage(int victim, int attacker, float dmg, bool head, const char* how) {
    Fighter& v = game.f[victim];
    if (!v.alive) return;
    if (NetIsClient()) {  // in an online match the host decides; just report the hit
        if (attacker == 0) {
            game.hitMarkerT = 0.25f;
            game.hitWasKill = dmg >= v.hp;
            NetClientHit(victim, dmg, head, how);
        }
        return;
    }
    v.hp -= dmg;
    if (victim == 0)   { game.damageFlash = 0.5f; }
    if (attacker == 0) { game.hitMarkerT = 0.25f; game.hitWasKill = v.hp <= 0; }
    if (v.hp <= 0) {
        v.alive = false; v.hp = 0; v.deaths++;
        const Vector3 away = Vector3Subtract(v.pos, game.f[attacker].pos);
        v.fallYaw = atan2f(away.x, away.z);  // fall away from the attacker
        v.deathT = 0;
        v.sliding = false;
        if (victim == 0) {
            game.deathCamT = DEATH_CAM_TIME;
            game.killerId = attacker;
            KillCamOnDeath(attacker, how[0] == 'S' ? W_SNIPER : W_KNIFE, head);   // replays after the death cam
        }
        KillCamKill(victim, attacker);   // online, the host sends its recording to a guest it killed
        Fighter& a = game.f[attacker];
        a.kills++;
        if (attacker == 0) { game.coinsEarned += 10; }
        game.feed.push_back({a.name, v.name, a.team, v.team, how[0] == 'S' ? W_SNIPER : W_KNIFE, head, 5.f});
        if (attacker == 0) {
            KillCamOnKill(victim, how[0] == 'S' ? W_SNIPER : W_KNIFE, head);   // replayed at the end of the round
            game.killPopT = 2.2f; game.killPopName = v.name; game.killPopHead = head;
            game.roundKills++;
            if (how[0] == 'S') { game.habit.sniperKills++; }
            else { game.habit.knifeKills++; }
            game.habit.spots.push_back(a.pos);  // bots will start watching the spots you get kills from
            if (game.habit.spots.size() > 6) { game.habit.spots.erase(game.habit.spots.begin()); }
        }
        if (game.feed.size() > 6) { game.feed.erase(game.feed.begin()); }
        NetOnKill(victim, attacker, how[0] == 'S' ? W_SNIPER : W_KNIFE, head);
    }
}

// --- Attacks ---
//Antoine change p for character to make it more verbose
void FireSniper(int id) {
    Fighter& character = game.f[id];
    if (character.fireCd > 0 || character.reloadT > 0 || character.ammo <= 0 || character.swapT > 0) return;
    if (id == 0) KillCamOwnAttack();
    Vector3 dir = Forward(character.yaw, character.pitch);
    const float horizSpeed = sqrtf(character.vel.x * character.vel.x + character.vel.z * character.vel.z);
    float spread = Lerp(0.09f, 0.0f, Clamp(character.scopeT, 0, 1)) + (character.grounded ? 0 : 0.035f) + (horizSpeed > 5 ? 0.006f : 0) + (character.sliding ? 0.015f : 0);
    if (!character.isPlayer) spread = character.aimNoise;
    if (game.screen == SCR_RANGE) spread = 0;  // the range measures your aim, not weapon spread
    const Vector3 jitter = {frand(-1, 1), frand(-1, 1), frand(-1, 1)};
    dir = Vector3Normalize(Vector3Add(dir, Vector3Scale(jitter, spread)));
    const Vector3 o = EyePos(character);
    const Hit h = Raycast(o, dir, id);
    const Vector3 muzzle = Vector3Add(o, Vector3Add(Vector3Scale(FlatRight(character.yaw), 0.25f), Vector3{0, -0.2f, 0}));
    game.tracers.push_back({muzzle, h.point, 0.35f, character.isPlayer ? Color{255, 240, 150, 255} : Color{255, 120, 90, 255}});
    KillCamShot(muzzle, h.point, game.tracers.back().c);
    NetOnTracer(id, muzzle, h.point, game.tracers.back().c);
    if (h.who >= 0 && game.f[h.who].team != character.team) Damage(h.who, id, 100, h.head, "SNIPER");
    game.audio.PlayAudio("pew.mp3");
    character.ammo--;
    character.fireCd = BOLT_TIME;
    character.recoilT = 1.f;
    character.wantScope = false;
    character.scopeT = 0;  // bolt action: you drop out of the scope after every shot
    if (character.isPlayer) {
        view.punch = 0.045f; view.muzzleT = 0.06f; view.inspectT = 0;
        view.charmVel.y += 7.f; view.charmVel.x += frand(-3.f, 3.f);
    }
    if (character.ammo == 0) character.reloadT = RELOAD_TIME;
    if (game.screen == SCR_RANGE && id == 0) { character.fireCd = 0.35f; character.ammo = MAG_SIZE; character.reloadT = 0; RangeOnShot(); }
}

// juno: knives are the best part of this game and I will not be taking questions.
void KnifeAttack(int id, bool heavy) {
    Fighter& character = game.f[id];
    if (character.knifeCd > 0 || character.swapT > 0) return;
    if (id == 0) KillCamOwnAttack();
    character.knifeCd = heavy ? 1.0f : 0.45f;
    character.swingT = 1.f;
    character.swingSide = -character.swingSide;
    character.heavySwing = heavy;
    if (character.isPlayer) view.inspectT = 0;
    const Vector3 fwd = FlatForward(character.yaw);
    int best = -1; float bestD = 2.4f;
    for (size_t i = 0; i < game.f.size(); i++) {
        const Fighter& target = game.f[i];
        if ((int)i == id || !target.alive || target.team == character.team) { continue; }
        Vector3 d = Vector3Subtract(target.pos, character.pos); d.y = 0;
        const float dist = Vector3Length(d);
        if (dist > bestD || fabsf(target.pos.y - character.pos.y) > 1.6f) { continue;}
        if (dist > 0.01f && Vector3DotProduct(Vector3Scale(d, 1 / dist), fwd) < 0.55f) { continue; }
        best = (int)i; bestD = dist;
    }
    if (best < 0) return;
    const Fighter& target = game.f[best];
    const bool backstab = Vector3DotProduct(FlatForward(target.yaw), fwd) > 0.5f;
    const float dmg = backstab ? 100 : (heavy ? 65 : 34);
    Damage(best, id, dmg, false, backstab ? "BACKSTAB" : "KNIFE");
}

// --- Weapons ---
void SwapWeapon(Fighter& character, int w) {
    if (character.weapon == w) { return; }
    character.weapon = w;
    character.swapT = 0.35f;
    if (character.isPlayer) { view.inspectT = 0; game.labelT = 2.5f; }
    character.scopeT = 0;
    character.wantScope = false;
}

void UpdateWeaponTimers(Fighter& character, float dt) {
    character.fireCd  = std::max(0.f, character.fireCd  - dt);
    character.knifeCd = std::max(0.f, character.knifeCd - dt);
    character.swapT   = std::max(0.f, character.swapT   - dt);
    character.swingT  = std::max(0.f, character.swingT  - dt * (character.heavySwing ? 1.7f : 3.5f));
    character.recoilT = std::max(0.f, character.recoilT - dt * 4.f);
    if (character.reloadT > 0) {
        character.reloadT -= dt;
        character.wantScope = false;
        if (character.reloadT <= 0) {
            character.reloadT = 0;
            character.ammo = MAG_SIZE;
        }
    }
    const bool canScope = character.weapon == W_SNIPER && character.wantScope && \
        character.fireCd <= BOLT_TIME - 0.35f && character.reloadT <= 0 && character.swapT <= 0;
    character.scopeT = Clamp(character.scopeT + (canScope ? dt : -dt * 2) / SCOPE_TIME, 0, 1);
}
