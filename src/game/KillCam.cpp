// Kill cam: records the match, then replays a death (or your own kill) from the killer's eyes.

#include "KillCam.hpp"

#include "../core/Utils.hpp"
#include "Game.hpp"
#include "../net/Multiplayer.hpp"

#include <deque>

// History (from git, because nobody writes these by hand anymore):
//   12/25/26  kill cam kinda fire tho
//   12/25/26  kill cam fix yay
// mira: "kinda fire" is not a commit message.

// --- What gets recorded ---
// What drawing needs of a player, recorded every frame.
struct Snap {
    Vector3 pos, vel;
    float yaw, pitch, scopeT, swingT, recoilT, eyeH, walkPhase, deathT, fallYaw, reloadT, swapT, landDip;
    int weapon, swingSide;
    bool alive, grounded, sliding, heavySwing;
};
struct Frame { float t; std::vector<Snap> f; };
struct Shot { float t; Vector3 a, b; Color c; };

// --- Timing and state ---
static const float KEEP     = 20.0f;  // seconds of recording kept (a kill early in the round can still be replayed at its end)
static const float BEFORE   = 2.2f;   // how much of it the replay shows before the kill
static const float AFTER    = 0.7f;   // and after (you dropping)
// mira: these took forever to get right. do not touch them. I will find out.
static const float SLOW_IN  = 0.3f;   // slow motion from this long before the kill...
static const float SLOW_OUT = 0.25f;  // ...to this long after
static const float SLOW     = 0.3f;   // at this speed

static std::deque<Frame> frames;
static std::deque<Shot> shots;

// Online, a death is replayed from the killer's own recording, sent over by the killer's game (or by the host
// for bots and the host's own kills). Your own recording has you ahead of where they saw you, because
// everyone sees other players a little in the past.
static std::deque<Frame> clipFrames;
static std::deque<Shot> clipShots;
static bool expectClip = false, haveClip = false;
static const std::deque<Frame>* src = &frames;   // what the replay plays: your recording, or the killer's
static const std::deque<Shot>* srcShots = &shots;
struct Outgoing { int killerHost, victimHost; float killT, sendAt; };
static std::vector<Outgoing> outgoing;           // clips to send once the "after" part is recorded
static float lastOwnAttackT = -100;              // when you last fired or swung (the real moment of your kills)
// kai: long enough for a bad connection, short enough that you don't notice. mostly.
static const float CLIP_WAIT = 2.5f;             // how long after a death to wait for the killer's clip
static const float SKIP_HOLD = 0.6f;             // hold Q (or A on a controller) this long to skip the replay
static float skipHold = 0;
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

// --- Recording ---
void KillCamReset() {
    frames.clear(); shots.clear();
    clipFrames.clear(); clipShots.clear();
    outgoing.clear();
    expectClip = haveClip = false;
    src = &frames; srcShots = &shots;
    lastOwnAttackT = -100;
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

// juno: angles wrap around at 360. learn from our pain.
static float LerpAngle(float a, float b, float t) {
    float d = fmodf(b - a + PI, 2 * PI);
    if (d < 0) d += 2 * PI;
    return a + (d - PI) * t;
}

// A player at time t, between the two recorded frames around it.
static Snap At(size_t who, float t) {
    const std::deque<Frame>& frames = *src;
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

// --- Deaths and kills: what to replay ---
void KillCamOnDeath(int killer, int weapon, bool head) {
    if (killer < 0 || killer >= (int)game.f.size() || killer == 0 || frames.size() < 2) return;
    info.killer = killer; info.victim = 0; info.weapon = weapon; info.head = head;
    info.distance = Vector3Distance(game.f[killer].pos, game.f[0].pos);
    killT = clock_;
    pending = true;
    playing = ownReplay = false;
    // Online, wait for the killer's own recording, unless this game is the one that saw the kill (the host,
    // killed by a bot or... nobody else: a host player killed by a guest gets the guest's clip).
    const bool online = NetIsHost() || NetIsClient();
    expectClip = online && (NetIsClient() || game.f[killer].remote >= 0);
    haveClip = false;
    clipFrames.clear(); clipShots.clear();
}

void KillCamOwnAttack() { lastOwnAttackT = clock_; }

// The moment of your kill: your shot or swing (online the confirmation comes a little later).
static float OwnKillMoment() { return clock_ - lastOwnAttackT < 1.5f ? lastOwnAttackT : clock_; }

static void QueueClip(int killerHost, int victimHost, float kT) {
    outgoing.push_back({killerHost, victimHost, kT, kT + AFTER + 0.05f});
}

void KillCamKill(int victim, int attacker) {
    // The host sends its recording to a guest killed by a bot or by the host's own player.
    if (NetIsHost() && victim >= 0 && attacker >= 0 && victim < (int)game.f.size() && attacker < (int)game.f.size() &&
        game.f[victim].remote >= 0 && game.f[attacker].remote < 0)
        QueueClip(attacker, victim, attacker == 0 ? OwnKillMoment() : clock_);
}

void KillCamOnKill(int victim, int weapon, bool head) {
    if (victim <= 0 || victim >= (int)game.f.size()) return;
    ownKill.killer = 0; ownKill.victim = victim; ownKill.weapon = weapon; ownKill.head = head;
    ownKill.distance = Vector3Distance(game.f[victim].pos, game.f[0].pos);
    ownKillT = OwnKillMoment();
    // A guest sends its recording of the kill to the host (who uses it, or passes it on to the victim).
    if (NetIsClient()) QueueClip(MapIdx(0), MapIdx(victim), ownKillT);
}

// --- Clips over the network ---
// Players are listed in the host's order; times are relative to the kill.
static void WriteSnap(Wr& w, const Snap& s) {
    w.v3(s.pos); w.v3(s.vel); w.f32(s.yaw); w.f32(s.pitch); w.f32(s.scopeT); w.f32(s.swingT); w.f32(s.recoilT);
    w.f32(s.eyeH); w.f32(s.walkPhase); w.f32(s.deathT); w.f32(s.fallYaw); w.f32(s.reloadT); w.f32(s.swapT);
    w.f32(s.landDip); w.u8(s.weapon); w.u8(s.swingSide + 1);
    w.u8((s.alive ? 1 : 0) | (s.grounded ? 2 : 0) | (s.sliding ? 4 : 0) | (s.heavySwing ? 8 : 0));
}

static Snap ReadSnap(Rd& r) {
    Snap s{};
    s.pos = r.v3(); s.vel = r.v3(); s.yaw = r.f32(); s.pitch = r.f32(); s.scopeT = r.f32(); s.swingT = r.f32();
    s.recoilT = r.f32(); s.eyeH = r.f32(); s.walkPhase = r.f32(); s.deathT = r.f32(); s.fallYaw = r.f32();
    s.reloadT = r.f32(); s.swapT = r.f32(); s.landDip = r.f32(); s.weapon = r.u8(); s.swingSide = r.u8() - 1;
    const int f = r.u8();
    s.alive = f & 1; s.grounded = f & 2; s.sliding = f & 4; s.heavySwing = f & 8;
    return s;
}

static void SendClip(const Outgoing& o) {
    Wr w(NetIsHost() ? S_KILLCLIP : C_KILLCLIP);
    w.u8(o.killerHost); w.u8(o.victimHost);
    const int n = (int)game.f.size();
    w.u8(n);
    std::vector<const Frame*> pick;   // about 30 frames a second is plenty (the replay blends between them)
    float last = -1e9f;
    for (const Frame& f : frames)
        if (f.t >= o.killT - BEFORE - 0.1f && f.t <= o.killT + AFTER + 0.05f && f.t - last >= 1.f / 32 && (int)f.f.size() == n) {
            pick.push_back(&f); last = f.t;
        }
    w.u32((uint32_t)pick.size());
    for (const Frame* f : pick) {
        w.f32(f->t - o.killT);
        for (int h = 0; h < n; h++) WriteSnap(w, f->f[NetIsClient() ? MapIdx(h) : h]);   // into the host's order
    }
    std::vector<const Shot*> sh;
    for (const Shot& s : shots)
        if (s.t >= o.killT - BEFORE - 0.5f && s.t <= o.killT + AFTER + 0.05f) sh.push_back(&s);
    w.u32((uint32_t)sh.size());
    for (const Shot* s : sh) { w.f32(s->t - o.killT); w.v3(s->a); w.v3(s->b); w.u8(s->c.r); w.u8(s->c.g); w.u8(s->c.b); }
    NetSendKillClip(w, o.victimHost);
}

void KillCamReceiveClip(Rd& r) {
    const int killerHost = r.u8(), victimHost = r.u8(), n = r.u8();
    if (!r.ok || n != (int)game.f.size()) return;
    const int killer = NetIsClient() ? MapIdx(killerHost) : killerHost;
    const int victim = NetIsClient() ? MapIdx(victimHost) : victimHost;
    if (victim != 0 || killer != info.killer || !expectClip || ownReplay) return;   // not the death we're waiting on
    const uint32_t nf = r.u32();
    if (!r.ok || nf > 2000) return;
    std::deque<Frame> fr;
    for (uint32_t k = 0; k < nf && r.ok; k++) {
        Frame f{killT + r.f32(), std::vector<Snap>(n)};
        for (int h = 0; h < n; h++) f.f[NetIsClient() ? MapIdx(h) : h] = ReadSnap(r);   // back into our order
        fr.push_back(std::move(f));
    }
    const uint32_t ns = r.u32();
    std::deque<Shot> sh;
    for (uint32_t k = 0; k < ns && k < 500 && r.ok; k++) {
        Shot s{};
        s.t = killT + r.f32(); s.a = r.v3(); s.b = r.v3();
        s.c.r = (unsigned char)r.u8(); s.c.g = (unsigned char)r.u8(); s.c.b = (unsigned char)r.u8(); s.c.a = 255;
        sh.push_back(s);
    }
    if (!r.ok || fr.size() < 2) return;
    clipFrames = std::move(fr);
    clipShots = std::move(sh);
    haveClip = true;
}

// --- Playback ---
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
    skipHold = 0;
}

float KillCamSkipProgress() { return playing ? Clamp(skipHold / SKIP_HOLD, 0.f, 1.f) : 0.f; }
bool KillCamSlowMo() { return playing && playT > killT - SLOW_IN && playT < killT + SLOW_OUT; }
float KillCamProgress() { return playing ? Clamp((playT - startT) / (killT + AFTER - startT), 0.f, 1.f) : 0.f; }

void KillCamTick(float dt) {
    const bool online = NetIsHost() || NetIsClient();
    if (!online && (game.menu == MENU_PAUSE || game.menu == MENU_HUB_SETTINGS)) return;   // paused offline

    // Record (keep going during the replay, so a second death later in the round still has its lead-up).
    clock_ += dt;
    for (size_t k = 0; k < outgoing.size();) {   // clips whose "after" part is now recorded
        if (clock_ >= outgoing[k].sendAt) { SendClip(outgoing[k]); outgoing.erase(outgoing.begin() + k); }
        else k++;
    }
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
        expectClip = false;
        game.deathCamT = 0.6f;   // a moment on the live view first
    }
    if (pending && game.deathCamT <= 0 && clock_ >= killT + 0.2f && (!expectClip || haveClip || clock_ > killT + CLIP_WAIT)) {
        pending = false;
        playing = true;
        // The killer's clip if it came (online), otherwise what this game recorded.
        const bool clip = expectClip && haveClip && !ownReplay;
        src = clip ? &clipFrames : &frames;
        srcShots = clip ? &clipShots : &shots;
        startT = std::max(src->front().t, killT - BEFORE);
        playT = startT;
    }
    if (playing) {
        // Hold Q (or A) to skip. A hold rather than a press, so you don't skip it by accident.
        const bool held = !game.inputBlocked && (IsKeyDown(KEY_Q) || (IsGamepadAvailable(0) && IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)));
        skipHold = held ? skipHold + dt : 0.f;
        if (skipHold >= SKIP_HOLD) { KillCamSkip(); return; }
        playT += dt * (KillCamSlowMo() ? SLOW : 1.f);
        // Stop at the end, or when the recording runs out (the "after" is still being recorded while it plays).
        if (playT >= killT + AFTER || info.killer >= (int)game.f.size()) { playing = false; Finished(); }
        playT = std::min(playT, src->back().t);
    }
}

// --- Drawing the replay ---
// mira: yes, we swap the whole game out, draw the replay, then swap it back. it's fine. it's FINE.
void KillCamApply() {
    if (!playing || applied || src->empty()) return;
    saved = game.f;
    savedTracers = game.tracers;
    for (size_t i = 0; i < game.f.size(); i++) Put(game.f[i], At(i, playT));
    game.tracers.clear();   // the shots fired in the last 0.35 s of the replay, fading like the real ones
    for (const Shot& s : *srcShots)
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
