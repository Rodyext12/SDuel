#include "KillCam.hpp"
#include "Game.hpp"
#include "../core/Utils.hpp"
#include "../net/Multiplayer.hpp"
#include <deque>

// What drawing needs of a player, recorded every frame.
struct Snap {
    Vector3 pos, vel;
    float yaw, pitch, scopeT, swingT, recoilT, eyeH, walkPhase, deathT, fallYaw, reloadT, swapT, landDip;
    int weapon, swingSide;
    bool alive, grounded, sliding, heavySwing;
};
struct Frame { float t; std::vector<Snap> f; };
struct Shot { float t; Vector3 a, b; Color c; };

static const float KEEP     = 20.0f;  // seconds of recording kept (a kill early in the round can still be replayed at its end)
static const float BEFORE   = 2.2f;   // how much of it the replay shows before the kill
static const float AFTER    = 0.7f;   // and after (you dropping)
static const float SLOW_IN  = 0.3f;   // slow motion from this long before the kill...
static const float SLOW_OUT = 0.25f;  // ...to this long after
static const float SLOW     = 0.3f;   // at this speed

static std::deque<Frame> frames;
static std::deque<Shot> shots;
static float clock_ = 0;          // recording time
static bool pending = false;      // you died: the replay starts when the death cam ends
static bool playing = false;
static float killT = 0, playT = 0, startT = 0;
static KillCamInfo info;
static KillCamInfo ownKill;       // your latest kill this round
static float ownKillT = -1;       // when it happened (-1: none)
static bool ownReplay = false;    // the replay playing is of your kill
static int lastPhase = -1;

// What KillCamApply swapped out
static std::vector<Fighter> saved;
static std::vector<Tracer> savedTracers;
static bool applied = false;

void KillCamReset() {
    frames.clear(); shots.clear();
    pending = playing = ownReplay = false;
    ownKillT = -1;
    clock_ = 0;
}

void KillCamShot(Vector3 a, Vector3 b, Color c) { shots.push_back({clock_, a, b, c}); }

static Snap Take(const Fighter& x) {
    return {x.pos, x.vel, x.yaw, x.pitch, x.scopeT, x.swingT, x.recoilT, x.eyeH, x.walkPhase, x.deathT, x.fallYaw,
            x.reloadT, x.swapT, x.landDip, x.weapon, x.swingSide, x.alive, x.grounded, x.sliding, x.heavySwing};
}

static void Put(Fighter& x, const Snap& s) {
    x.pos = s.pos; x.vel = s.vel; x.yaw = s.yaw; x.pitch = s.pitch; x.scopeT = s.scopeT; x.swingT = s.swingT;
    x.recoilT = s.recoilT; x.eyeH = s.eyeH; x.walkPhase = s.walkPhase; x.deathT = s.deathT; x.fallYaw = s.fallYaw;
    x.reloadT = s.reloadT; x.swapT = s.swapT; x.landDip = s.landDip; x.weapon = s.weapon; x.swingSide = s.swingSide;
    x.alive = s.alive; x.grounded = s.grounded; x.sliding = s.sliding; x.heavySwing = s.heavySwing;
}

static float LerpAngle(float a, float b, float t) {
    float d = fmodf(b - a + PI, 2 * PI);
    if (d < 0) d += 2 * PI;
    return a + (d - PI) * t;
}

// A player at time t, between the two recorded frames around it.
static Snap At(size_t who, float t) {
    size_t i = 0;
    while (i + 1 < frames.size() && frames[i + 1].t <= t) i++;
    const Frame& a = frames[i];
    const Frame& b = frames[std::min(i + 1, frames.size() - 1)];
    const Snap& sa = who < a.f.size() ? a.f[who] : b.f[who];
    if (who >= b.f.size()) return sa;
    const Snap& sb = b.f[who];
    const float k = b.t > a.t ? Clamp((t - a.t) / (b.t - a.t), 0.f, 1.f) : 0.f;
    Snap s = k < 0.5f ? sa : sb;   // flags and the like: the nearer frame
    s.pos = Vector3Lerp(sa.pos, sb.pos, k);
    s.vel = Vector3Lerp(sa.vel, sb.vel, k);
    s.yaw = LerpAngle(sa.yaw, sb.yaw, k);
    s.pitch = Lerp(sa.pitch, sb.pitch, k);
    s.scopeT = Lerp(sa.scopeT, sb.scopeT, k);
    s.eyeH = Lerp(sa.eyeH, sb.eyeH, k);
    s.deathT = Lerp(sa.deathT, sb.deathT, k);
    s.walkPhase = Lerp(sa.walkPhase, sb.walkPhase, k);
    s.swingT = Lerp(sa.swingT, sb.swingT, k);
    s.recoilT = Lerp(sa.recoilT, sb.recoilT, k);
    return s;
}

void KillCamOnDeath(int killer, int weapon, bool head) {
    if (killer < 0 || killer >= (int)game.f.size() || killer == 0 || frames.size() < 2) return;
    info.killer = killer; info.victim = 0; info.weapon = weapon; info.head = head;
    info.distance = Vector3Distance(game.f[killer].pos, game.f[0].pos);
    killT = clock_;
    pending = true;
    playing = ownReplay = false;
}

void KillCamOnKill(int victim, int weapon, bool head) {
    if (victim <= 0 || victim >= (int)game.f.size()) return;
    ownKill.killer = 0; ownKill.victim = victim; ownKill.weapon = weapon; ownKill.head = head;
    ownKill.distance = Vector3Distance(game.f[victim].pos, game.f[0].pos);
    ownKillT = clock_;
}

bool KillCamActive() { return playing; }
bool KillCamYours() { return playing && ownReplay; }
int KillCamKiller() { return info.killer; }
const KillCamInfo& KillCamDetails() { return info; }
// Offline the break between rounds was made long enough for the kill cam: once it's over (or skipped),
// cut the rest short. Online the host decides when the next round starts.
static void Finished() {
    if (!NetIsHost() && !NetIsClient() && game.phase == PH_ROUND_END) game.phaseT = std::min(game.phaseT, 1.6f);
}

void KillCamSkip() {
    if (playing) Finished();
    playing = pending = false;
}
bool KillCamSlowMo() { return playing && playT > killT - SLOW_IN && playT < killT + SLOW_OUT; }
float KillCamProgress() { return playing ? Clamp((playT - startT) / (killT + AFTER - startT), 0.f, 1.f) : 0.f; }

void KillCamTick(float dt) {
    const bool online = NetIsHost() || NetIsClient();
    if (!online && (game.menu == MENU_PAUSE || game.menu == MENU_HUB_SETTINGS)) return;   // paused offline

    // Record (keep going during the replay, so a second death later in the round still has its lead-up).
    clock_ += dt;
    Frame fr{clock_, {}};
    fr.f.reserve(game.f.size());
    for (const Fighter& x : game.f) fr.f.push_back(Take(x));
    frames.push_back(std::move(fr));
    while (!frames.empty() && frames.front().t < clock_ - KEEP) frames.pop_front();
    while (!shots.empty() && shots.front().t < clock_ - KEEP) shots.pop_front();

    // The replay starts once the death cam is done, and once there's a bit of "after" recorded.
    if (game.phase == PH_MATCH_END) { playing = pending = false; return; }   // the results screen takes over

    // The round just ended and you're still standing: replay your latest kill from this round, if there was one
    // and the break is long enough (the round ended on a kill).
    const bool roundJustEnded = game.phase == PH_ROUND_END && lastPhase != PH_ROUND_END;
    lastPhase = game.phase;
    if (roundJustEnded && game.f[0].alive && ownKillT >= 0 && !pending && !playing &&
        game.phaseT > 4.5f && ownKillT > clock_ - KEEP + BEFORE && ownKill.victim < (int)game.f.size()) {
        info = ownKill;
        killT = ownKillT;
        pending = true;
        ownReplay = true;
        game.deathCamT = 0.6f;   // a moment on the live view first
    }
    if (pending && game.deathCamT <= 0 && clock_ >= killT + 0.2f) {
        pending = false;
        playing = true;
        startT = std::max(frames.front().t, killT - BEFORE);
        playT = startT;
    }
    if (playing) {
        playT += dt * (KillCamSlowMo() ? SLOW : 1.f);
        // Stop at the end, or when the recording runs out (the "after" is still being recorded while it plays).
        if (playT >= killT + AFTER || info.killer >= (int)game.f.size()) { playing = false; Finished(); }
        playT = std::min(playT, frames.back().t);
    }
}

void KillCamApply() {
    if (!playing || applied || frames.empty()) return;
    saved = game.f;
    savedTracers = game.tracers;
    for (size_t i = 0; i < game.f.size(); i++) Put(game.f[i], At(i, playT));
    game.tracers.clear();   // the shots fired in the last 0.35 s of the replay, fading like the real ones
    for (const Shot& s : shots)
        if (s.t <= playT && s.t > playT - 0.35f) game.tracers.push_back({s.a, s.b, 0.35f - (playT - s.t), s.c});
    applied = true;
}

void KillCamRestore() {
    if (!applied) return;
    game.f = saved;
    game.tracers = savedTracers;
    applied = false;
}

const Fighter& KillCamKillerState() { return game.f[info.killer]; }

float KillCamScope() {
    if (!applied) return 0;
    const Fighter& k = game.f[info.killer];
    return k.weapon == W_SNIPER ? Smooth((k.scopeT - 0.55f) / 0.35f) : 0.f;
}

Camera3D KillCamCamera(float baseFov) {
    const Fighter& k = game.f[info.killer];   // call between Apply and Restore
    Camera3D cam{};
    cam.position = EyePos(k);
    cam.target = Vector3Add(cam.position, Forward(k.yaw, k.pitch));
    cam.up = {0, 1, 0};
    cam.fovy = baseFov;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}
