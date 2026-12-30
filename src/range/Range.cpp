// The shooting range sensitivity test: targets, measuring your flicks, and the result screen.

#include "Range.hpp"

#include "../core/Utils.hpp"
#include "../game/Combat.hpp"
#include "../game/Fighter.hpp"
#include "../game/Game.hpp"
#include "../game/PlayerInput.hpp"
#include "../net/Multiplayer.hpp"
#include "../render/ViewModel.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"
#include "../ui/Widgets.hpp"
#include "../world/Maps.hpp"
#include "../world/World.hpp"

// 20 targets pop up one at a time at a random angle from where you're aiming. For each one we measure
// your first flick: how far you turned compared with how far you needed to turn. Turning too far means
// your sensitivity is too high; stopping short means it's too low.

// --- Setup ---
static const int RANGE_TARGETS = 20;

static const float RANGE_R = 26.f;

struct RangeState {
    int     kills     =  0;
    int     shots     =  0;
    int     heads     =  0;
    float   t         =  0;
    float   spawnT    =  0;
    float   nextT     =  0;
    float   countdown =  3.f;
    bool    waiting   =  false;
    bool    done      =  false;
    float   sensUsed  =  0.0025f;
    // Bookkeeping for measuring the flick toward the current target
    bool  measured    =  false;
    bool  flicking    =  false;
    float ft          =  0;
    float still       =  0;
    float y0          =  0;
    float p0          =  0;
    float restY       =  0;
    float restP       =  0;
    float prevY       =  0;
    float prevP       =  0;
    float scope0      =  0;
    std::vector<float>   ratios;
    std::vector<float>   times;
    std::string flash;   // "OVERSHOT 12%" etc, shown briefly after each flick
    float flashT = 0;
    Color flashCol = WHITE;
} rangeTest;

// --- Building the range ---
static void BuildRange() {
    SetCurrentMap(-1);
    SetTheme(0);
    walls.clear();
    ramps.clear();
    decor.clear();
    const float R = RANGE_R, H = 4.f;
    AddBox({0, H / 2, R + 0.5f}, {R * 2 + 2, H, 1}, MAT_WALL);
    AddBox({0, H / 2, -R - 0.5f}, {R * 2 + 2, H, 1}, MAT_WALL);
    AddBox({R + 0.5f, H / 2, 0}, {1, H, R * 2}, MAT_WALL);
    AddBox({-R - 0.5f, H / 2, 0}, {1, H, R * 2}, MAT_WALL);
    WallTrim(R, R);
    // A few crates around the edge for scenery (none between you and the targets).
    for (int k = 0; k < 10; k++) {
        const float a = k / 10.f * 2 * PI + 0.3f;
        const float x = sinf(a) * (R - 2.5f), z = cosf(a) * (R - 2.5f);
        AddBox({x, 1.2f, z}, {2.f, 2.4f, 2.f}, k % 3 == 0 ? MAT_BAND : MAT_LOCKER);
    }
    // Shooting platform in the middle.
    AddDecor({-1.6f, 0, -1.6f}, {1.6f, 0.02f, 1.6f}, MAT_BAND);
}

static void RangeSpawnTarget() {
    const Fighter& me = game.f[0];
    Fighter& t = game.f[1];
    // Somewhere you're not looking: 12-50 degrees left or right, a bit up or down (by distance).
    const float off = frand(12.f, 50.f) * DEG2RAD * (irand(0, 1) ? 1.f : -1.f);
    const float yaw = me.yaw + off, dist = frand(11.f, 21.f);
    const Vector3 fw = FlatForward(yaw);
    t = Fighter{};
    t.name = "Target";
    t.team = 1;
    t.pos = {fw.x * dist, 0, fw.z * dist};
    t.yaw = atan2f(-t.pos.x, -t.pos.z);   // face you
    t.grounded = true;
    t.alive = true;
    t.hp = 100;
    rangeTest.spawnT = rangeTest.t;
    rangeTest.measured = false;
    rangeTest.flicking = false;
    rangeTest.waiting = false;
    rangeTest.restY = me.yaw;
    rangeTest.restP = me.pitch;
    rangeTest.scope0 = me.scopeT;
}

// --- Running the test ---
void StartRange() {
    NetLeave();
    BuildRange();
    game.screen = SCR_RANGE;
    game.menu = MENU_NONE;
    game.ffa = false; game.perTeam = 1; game.numTeams = 2;
    game.score.assign(2, 0);
    game.feed.clear(); game.tracers.clear();
    game.phase = PH_LIVE;
    game.killPopT = 0; game.hitMarkerT = 0; game.damageFlash = 0; game.fadeInT = 0; game.deathCamT = 0;
    Fighter me;
    me.isPlayer = true;
    me.name = "You";
    me.team = 0;
    me.pos = {0, 0, 0};
    me.yaw = 0;
    me.grounded = true;
    game.f = {me, Fighter{}};
    game.f[1].alive = false;
    game.f[1].pos = {0, -100, 0};  // no target yet: keep the empty slot out of sight
    rangeTest = RangeState{};
    rangeTest.sensUsed = profile.sens;
    rangeTest.prevY = me.yaw;
    view = ViewAnim{};
    DisableCursor();
}

void RangeOnShot() { rangeTest.shots++; }

bool RangeFinished() { return rangeTest.done; }

static void RangeMeasure(const Fighter& me, float dt) {
    const float dy = WrapAngle(me.yaw - rangeTest.prevY), dp = me.pitch - rangeTest.prevP;
    rangeTest.prevY = me.yaw;
    rangeTest.prevP = me.pitch;
    if (rangeTest.measured || rangeTest.waiting || dt <= 0 || !game.f[1].alive) { return; }
    const float speed = sqrtf(dy * dy + dp * dp) / dt;
    if (!rangeTest.flicking) {
        if (speed < 0.6f) { rangeTest.restY = me.yaw; rangeTest.restP = me.pitch; rangeTest.scope0 = me.scopeT; }
        if (speed > 2.f) { rangeTest.flicking = true; rangeTest.ft = 0; rangeTest.still = 0; rangeTest.y0 = rangeTest.restY; rangeTest.p0 = rangeTest.restP; }
        return;
    }
    rangeTest.ft += dt;
    rangeTest.still = speed < 0.35f ? rangeTest.still + dt : 0.f;
    if (rangeTest.ft > 1.f) { rangeTest.flicking = false; return; }
    if (rangeTest.still < 0.06f) return;
    rangeTest.flicking = false;
    const Vector3 diff = Vector3Subtract(HeadPos(game.f[1]), EyePos(me));
    const float yawT = atan2f(diff.x, diff.z), pitchT = atan2f(diff.y, sqrtf(diff.x * diff.x + diff.z * diff.z));
    const float nx = WrapAngle(yawT - rangeTest.y0), ny = pitchT - rangeTest.p0;
    const float ax = WrapAngle(me.yaw - rangeTest.y0), ay = me.pitch - rangeTest.p0;
    const float need2 = nx * nx + ny * ny;
    if (need2 < 0.06f * 0.06f) { return; }  // just a small correction; wait for the real flick
    rangeTest.measured = true;
    const float ratio = (ax * nx + ay * ny) / need2;
    if (ratio < 0.4f || ratio > 2.f || fabsf(me.scopeT - rangeTest.scope0) > 0.2f) {
        rangeTest.flash = "FLICK NOT COUNTED"; rangeTest.flashCol = GRAY; rangeTest.flashT = 0.9f;
        return;
    }
    rangeTest.ratios.push_back(ratio);
    const float pct = (ratio - 1.f) * 100.f;
    if (fabsf(pct) < 6.f) { rangeTest.flash = "SPOT ON"; rangeTest.flashCol = {120, 230, 140, 255}; }
    else if (pct > 0) { rangeTest.flash = TextFormat("OVERSHOT %.0f%%", pct); rangeTest.flashCol = {250, 170, 70, 255}; }
    else { rangeTest.flash = TextFormat("UNDERSHOT %.0f%%", -pct); rangeTest.flashCol = {120, 190, 255, 255}; }
    rangeTest.flashT = 0.9f;
}

// Average of the middle half of the flicks (ignores a few odd ones). ratio > 1 means overshooting.
// mira: if it says your sensitivity is wrong, your sensitivity is wrong. don't argue with the range.
static bool RangeResult(float& rec, float& ratio) {
    if (rangeTest.ratios.size() < 8) return false;
    std::vector<float> v = rangeTest.ratios;
    std::sort(v.begin(), v.end());
    const size_t n = v.size();
    float sum = 0;
    for (size_t i = n / 4; i < n - n / 4; i++) { sum += v[i]; }
    ratio = sum / float(n - 2 * (n / 4));
    rec = Clamp(rangeTest.sensUsed / ratio, std::max(0.0005f, rangeTest.sensUsed * 0.5f), std::min(0.01f, rangeTest.sensUsed * 2.f));
    return true;
}

void UpdateRange(float dt) {
    if (rangeTest.done) { return; }  // results screen: buttons only
    if (IsKeyPressed(KEY_ESCAPE)) { GoToLobby(); return; }
    Fighter& me = game.f[0];
    game.killPopT = std::max(0.f, game.killPopT - dt);
    game.hitMarkerT = std::max(0.f, game.hitMarkerT - dt);
    for (auto& t : game.tracers) { t.t -= dt; }
    game.tracers.erase(std::remove_if(game.tracers.begin(), game.tracers.end(), [](const Tracer& t) { return t.t <= 0; }), game.tracers.end());
    game.feed.clear();
    rangeTest.flashT = std::max(0.f, rangeTest.flashT - dt);
    PlayerLook(me);
    UpdateWeaponTimers(me, dt);
    me.weapon = W_SNIPER;  // sniper only in the range
    if (rangeTest.countdown > 0) {
        rangeTest.countdown -= dt;
        if (rangeTest.countdown <= 0) { RangeSpawnTarget(); }
        UpdateViewAnim(me, dt);
        rangeTest.prevY = me.yaw; rangeTest.prevP = me.pitch;
        return;
    }
    rangeTest.t += dt;
    RangeMeasure(me, dt);
    PlayerCombat(me, false);
    me.weapon = W_SNIPER;  // sniper only in the range
    UpdateViewAnim(me, dt);
    if (!game.f[1].alive && !rangeTest.waiting) {   // target down
        rangeTest.kills++;
        if (game.killPopHead) rangeTest.heads++;
        rangeTest.times.push_back(rangeTest.t - rangeTest.spawnT);
        rangeTest.waiting = true;
        rangeTest.nextT = rangeTest.t + 0.45f;
    }
    if (rangeTest.waiting) {
        game.f[1].deathT += dt;
        if (rangeTest.t >= rangeTest.nextT) {
            if (rangeTest.kills >= RANGE_TARGETS) {
                rangeTest.done = true;
                EnableCursor();
            } else {
                RangeSpawnTarget();
            }
        }
    }
}

// --- Drawing ---
void DrawRangeMarker(const Camera3D& cam) {
    if (!game.f[1].alive) { return; }
    BeginMode3D(cam);
    const float pulse = 0.7f + 0.3f * sinf((float)GetTime() * 8.f);
    DrawCylinderWires({game.f[1].pos.x, 0.03f, game.f[1].pos.z}, 0.75f, 0.75f, 0.02f, 24, Fade({255, 220, 120, 255}, pulse));
    EndMode3D();
}

void DrawRangeHUD(int sw, int sh, float scopeA) {
    const float cx = sw / 2.f, cy = sh / 2.f;
    const Color panel{18, 20, 26, 210};
    // Top: progress
    const Rectangle bar{cx - 190, 12, 380, 52};
    DrawRectangleRounded(bar, 0.35f, 8, panel);
    TextC("SENSITIVITY TEST", cx, bar.y + 7, 14, {250, 200, 70, 255});
    TextC(TextFormat("TARGETS %d / %d      SENS %.2f", rangeTest.kills, RANGE_TARGETS, rangeTest.sensUsed * 1000), cx, bar.y + 25, 12, WHITE);
    DrawRectangleRounded({bar.x + 20, bar.y + 42, bar.width - 40, 5}, 1.f, 4, {50, 54, 64, 255});
    DrawRectangleRounded({bar.x + 20, bar.y + 42, (bar.width - 40) * rangeTest.kills / (float)RANGE_TARGETS, 5}, 1.f, 4, {250, 200, 70, 255});
    DrawText(TextFormat("%d FPS", GetFPS()), 10, 8, 10, Fade(WHITE, 0.6f));

    if (!rangeTest.done) {
        if (scopeA < 0.05f) {
            DrawCircle((int)cx, (int)cy, 3.2f, Fade(BLACK, 0.4f));
            DrawCircle((int)cx, (int)cy, 2.2f, WHITE);
        }
        if (rangeTest.countdown > 0) {
            DrawRectangleRounded({cx - 260, cy - 150, 520, 112}, 0.2f, 8, panel);
            TextC("FLICK ONTO EACH TARGET AND SHOOT", cx, cy - 136, 20, WHITE);
            TextC("Aim like you would in a match: one quick move, then shoot.", cx, cy - 108, 13, LIGHTGRAY);
            TextC("Flick first, then scope - or don't scope at all.", cx, cy - 90, 13, LIGHTGRAY);
            TextC(TextFormat("%d", (int)ceilf(rangeTest.countdown)), cx, cy - 70, 22, {250, 200, 70, 255});
        }
        if (rangeTest.flashT > 0) {
            TextC(rangeTest.flash.c_str(), cx, cy + 40, 18, Fade(rangeTest.flashCol, Clamp(rangeTest.flashT / 0.3f, 0, 1)));
        }
        if (game.killPopT > 1.6f && !rangeTest.times.empty()) {
            TextC(TextFormat("%.2fs", rangeTest.times.back()), cx, cy + 64, 14, Fade(WHITE, 0.8f));
        }
        if (game.hitMarkerT > 0) {
            const float o = 8, l = 7;
            const Color c{235, 84, 60, 255};
            DrawLineEx({cx - o, cy - o}, {cx - o - l, cy - o - l}, 2, c);
            DrawLineEx({cx + o, cy - o}, {cx + o + l, cy - o - l}, 2, c);
            DrawLineEx({cx - o, cy + o}, {cx - o - l, cy + o + l}, 2, c);
            DrawLineEx({cx + o, cy + o}, {cx + o + l, cy + o + l}, 2, c);
        }
        TextC("ESC  QUIT THE TEST", cx, sh - 30.f, 11, Fade(WHITE, 0.6f));
        return;
    }

    // Results screen
    DrawRectangle(0, 0, sw, sh, {12, 14, 18, 200});
    const Rectangle p{cx - 360, 80, 720, (float)sh - 150};
    DrawRectangleRounded(p, 0.04f, 8, {28, 30, 40, 255});
    TextC("YOUR RESULTS", cx, p.y + 20, 30, {250, 200, 70, 255});
    float avgT = 0;
    for (const float t : rangeTest.times) { avgT += t; }
    if (!rangeTest.times.empty()) { avgT /= rangeTest.times.size(); }
    const float acc = rangeTest.shots ? 100.f * rangeTest.kills / rangeTest.shots : 0.f;
    TextC(TextFormat("AVERAGE TIME %.2fs      ACCURACY %.0f%%      HEADSHOTS %d", avgT, acc, rangeTest.heads), cx, p.y + 62, 16, WHITE);

    // Flick chart: each dot is one flick. Above the line = turned too far, below = stopped short.
    const Rectangle ch{p.x + 50, p.y + 100, p.width - 100, 150};
    DrawRectangleRounded(ch, 0.05f, 6, {20, 22, 30, 255});
    const float mid = ch.y + ch.height / 2;
    DrawLineEx({ch.x + 10, mid}, {ch.x + ch.width - 10, mid}, 1.5f, {120, 230, 140, 255});
    DrawText("TOO FAR", (int)ch.x + 8, (int)ch.y + 6, 10, {250, 170, 70, 255});
    DrawText("TOO SHORT", (int)ch.x + 8, (int)(ch.y + ch.height - 16), 10, {120, 190, 255, 255});
    for (size_t i = 0; i < rangeTest.ratios.size(); i++) {
        const float x = ch.x + 70 + (ch.width - 100) * (rangeTest.ratios.size() > 1 ? i / float(rangeTest.ratios.size() - 1) : 0.5f);
        const float y = mid - Clamp(rangeTest.ratios[i] - 1.f, -0.6f, 0.6f) / 0.6f * (ch.height / 2 - 12);
        const Color c = fabsf(rangeTest.ratios[i] - 1.f) < 0.06f ? Color{120, 230, 140, 255} : rangeTest.ratios[i] > 1 ? Color{250, 170, 70, 255} : Color{120, 190, 255, 255};
        DrawCircle((int)x, (int)y, 5, c);
    }
    float rec, ratio;
    const float by = p.y + 280;
    if (RangeResult(rec, ratio)) {
        const float pct = (ratio - 1.f) * 100.f;
        const char* verdict = fabsf(pct) < 5.f ? "Your sensitivity is already a great fit."
                            : pct > 0 ? TextFormat("You overshoot by about %.0f%%: your sensitivity is a bit high.", pct)
                                        : TextFormat("You undershoot by about %.0f%%: your sensitivity is a bit low.", -pct);
        TextC(verdict, cx, by, 18, fabsf(pct) < 5.f ? Color{120, 230, 140, 255} : Color{250, 200, 70, 255});
        TextC(TextFormat("CURRENT %.2f   ->   RECOMMENDED %.2f", rangeTest.sensUsed * 1000, rec * 1000), cx, by + 34, 26, WHITE);
        TextC(TextFormat("Based on %d measured flicks.", (int)rangeTest.ratios.size()), cx, by + 68, 12, GRAY);
        if (Button({cx - 330, p.y + p.height - 76, 210, 50}, TextFormat("APPLY %.2f", rec * 1000), fabsf(rec - rangeTest.sensUsed) > 0.00001f, {40, 110, 100, 255})) {
            profile.sens = rec;
            for (const float r : rangeTest.ratios) { profile.sensSamples.push_back(rangeTest.sensUsed / r); }  // also helps the match coach
            while (profile.sensSamples.size() > 400) { profile.sensSamples.erase(profile.sensSamples.begin()); }
            SaveProfile();
            Toast(TextFormat("Sensitivity set to %.2f. Run the test again to check it!", rec * 1000));
            StartRange();
            return;
        }
    } else {
        TextC("Not enough clean flicks to measure. Try again, and flick in one quick move.", cx, by + 10, 16, {250, 200, 70, 255});
    }
    if (Button({cx - 105, p.y + p.height - 76, 210, 50}, "TRY AGAIN", true)) { StartRange(); return; }
    if (Button({cx + 120, p.y + p.height - 76, 210, 50}, "BACK TO LOBBY", true, {120, 40, 40, 255})) { GoToLobby(); }
}
