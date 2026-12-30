// The in-match HUD: the scope, the death wipe and kill cam overlay, and the match HUD itself.

#include "Hud.hpp"

#include "../core/Utils.hpp"
#include "../game/Fighter.hpp"
#include "../game/Game.hpp"
#include "../game/KillCam.hpp"
#include "../net/Host.hpp"
#include "../net/Multiplayer.hpp"
#include "../save/Profile.hpp"
#include "../skins/Skins.hpp"
#include "Menus.hpp"
#include "Widgets.hpp"

RenderTexture2D scopeRT{};

// --- Scope ---
// Zoomed view inside the lens; the normal view stays visible (dimmed) around it.
void DrawScopeOverlay(int sw, int sh, float a) {
    const float R = sh * 0.31f * Lerp(0.9f, 1.f, a);
    const Vector2 c{sw / 2.f, sh / 2.f};
    DrawRing(c, R, sqrtf((float)sw * sw + (float)sh * sh), 0, 360, 96, Fade({8, 10, 14, 255}, 0.55f * a));
    rlDisableBackfaceCulling();
    rlSetTexture(scopeRT.texture.id);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(255, 255, 255, (unsigned char)(255 * a));
    const int N = 72;
    for (int i = 0; i < N; i++) {
        const float a0 = i * 2 * PI / N, a1 = (i + 1) * 2 * PI / N;
        Vector2 pts[3] = {c, {c.x + cosf(a0) * R, c.y + sinf(a0) * R}, {c.x + cosf(a1) * R, c.y + sinf(a1) * R}};
        for (auto& q : pts) { rlTexCoord2f(q.x / sw, 1.f - q.y / sh); rlVertex2f(q.x, q.y); }
    }
    rlEnd();
    rlSetTexture(0);
    rlEnableBackfaceCulling();
    for (int k = 0; k < 8; k++)
        DrawRing(c, R - (k + 1) * 3.f, R - k * 3.f, 0, 360, 96, Fade({6, 30, 40, 255}, 0.3f * (1.f - k / 8.f) * a));
    DrawRing(c, R, R + 6, 0, 360, 96, Fade({20, 22, 28, 255}, a));
    DrawRing(c, R - 2, R, 0, 360, 96, Fade({90, 200, 210, 255}, 0.6f * a));
    // Reticle: thin crosshair with a gap, a red chevron at the aim point, and range ticks below it.
    const Color rc = Fade({10, 10, 12, 255}, a);
    const float gap = 14;
    DrawLineEx({c.x - R, c.y}, {c.x - gap, c.y}, 1.5f, rc);
    DrawLineEx({c.x + gap, c.y}, {c.x + R, c.y}, 1.5f, rc);
    DrawLineEx({c.x, c.y - R}, {c.x, c.y - gap}, 1.5f, rc);
    DrawLineEx({c.x, c.y + gap}, {c.x, c.y + R}, 1.5f, rc);
    const Color ch = Fade({235, 84, 60, 255}, a);
    DrawLineEx({c.x, c.y}, {c.x - 9, c.y + 10}, 2.f, ch);
    DrawLineEx({c.x, c.y}, {c.x + 9, c.y + 10}, 2.f, ch);
    for (int k = 1; k <= 3; k++) {
        const float y = c.y + gap + 16.f * k, w = 11.f - k * 2.f;
        DrawLineEx({c.x - w, y}, {c.x + w, y}, 1.5f, rc);
    }
}

// --- Death wipe and kill cam overlay ---
// Slides two dark panels in from the sides (t = 0 open, 1 closed): the transition between rounds.
static void DrawWipe(int sw, int sh, float t) {
    if (t <= 0) return;
    const int w = (int)(sw / 2.f * t) + 1;
    DrawRectangle(0, 0, w, sh, {14, 16, 20, 255});
    DrawRectangle(sw - w, 0, w, sh, {14, 16, 20, 255});
}

// The kill cam: a tag up top, who got you and how at the bottom, and how far through the replay it is.
// mira: HOLD Q. hold it. tapping does nothing. that's on purpose.
static void DrawKillCamOverlay(int sw, int sh, Color enemy) {
    const KillCamInfo& k = KillCamDetails();
    if (k.killer < 0 || k.killer >= (int)game.f.size() || k.victim < 0 || k.victim >= (int)game.f.size()) return;
    const bool yours = KillCamYours();   // replaying your kill rather than your death
    const float cx = sw / 2.f;
    // A dark band along the bottom, like a film strip
    DrawRectangleGradientV(0, sh - 190, sw, 190, Fade(BLACK, 0.f), Fade(BLACK, 0.75f));
    // KILL CAM, with a blinking "recording" dot
    DrawRectangleRounded({24, 34, yours ? 168.f : 150.f, 34}, 0.3f, 6, Fade(BLACK, 0.6f));
    if (fmodf((float)GetTime(), 1.f) < 0.6f) DrawCircle(44, 51, 7, {235, 60, 50, 255});
    DrawText(yours ? "YOUR KILL" : "KILL CAM", 60, 42, 20, WHITE);
    if (KillCamSlowMo()) DrawText("SLOW MOTION", 24, 76, 14, {255, 210, 90, 255});
    // Who got you, and how
    const Fighter& killer = game.f[k.killer];
    if (yours) TextC(TextFormat("YOU TOOK OUT %s", game.f[k.victim].name.c_str()), cx, sh - 150.f, 28, enemy);
    else TextC(TextFormat("TAKEN OUT BY %s", killer.name.c_str()), cx, sh - 150.f, 28, enemy);
    const char* how = TextFormat("%s   |   %.0f M%s", k.weapon == W_SNIPER ? "SNIPER" : "KNIFE", k.distance, k.head ? "   |   HEADSHOT" : "");
    TextC(how, cx, sh - 112.f, 16, k.head ? Color{255, 210, 90, 255} : Color{220, 224, 232, 255});
    // Progress through the replay, and how to skip it
    const float w = 360;
    DrawRectangleRounded({cx - w / 2, sh - 82.f, w, 6}, 1.f, 4, Fade(WHITE, 0.18f));
    DrawRectangleRounded({cx - w / 2, sh - 82.f, w * KillCamProgress(), 6}, 1.f, 4, enemy);
    // Hold Q to skip: the key, with a ring filling up as you hold it
    const float hold = KillCamSkipProgress();
    const Vector2 key{cx - 52, sh - 52.f};
    DrawRing(key, 13, 16, 0, 360, 32, Fade(WHITE, 0.15f));
    if (hold > 0) DrawRing(key, 13, 16, -90, -90 + 360 * hold, 32, enemy);
    DrawRectangleRounded({key.x - 10, key.y - 10, 20, 20}, 0.3f, 4, Fade(WHITE, 0.85f));
    TextC(UiPadMode() ? "A" : "Q", key.x, key.y - 7, 14, BLACK);
    DrawText("HOLD TO SKIP", (int)(key.x + 24), (int)(key.y - 6), 12, Fade(WHITE, 0.75f));
}

// --- Match HUD ---
void DrawMatchHUD(int sw, int sh, float scopeA) {
    const Fighter& me = game.f[0];
    const float cx = sw / 2.f, cy = sh / 2.f;
    const int ally = me.team;
    const Color ac = Shade(TeamColor(ally), 1.1f);
    const Color ec = game.ffa ? Color{235, 110, 90, 255} : Shade(TeamColor(1 - ally), 1.1f);
    const Color panel{18, 20, 26, 200};
    int myScore = game.score[ally], theirScore = 0;
    for (int t = 0; t < game.numTeams; t++) if (t != ally) theirScore = std::max(theirScore, game.score[t]);
    int allyAlive = 0, enemyAlive = 0;
    for (auto& f : game.f) if (f.alive) (f.team == ally ? allyAlive : enemyAlive)++;

    // Top: score bar, round pips, players left
    const Rectangle bar{cx - 170, 12, 340, 44};
    DrawRectangleRounded(bar, 0.4f, 8, panel);
    DrawRectangleRounded({bar.x, bar.y, 92, bar.height}, 0.4f, 8, Fade(ac, 0.9f));
    DrawRectangleRounded({bar.x + bar.width - 92, bar.y, 92, bar.height}, 0.4f, 8, Fade(ec, 0.9f));
    TextC(TextFormat("%d", myScore), bar.x + 46, bar.y + 7, 30, WHITE);
    TextC(TextFormat("%d", theirScore), bar.x + bar.width - 46, bar.y + 7, 30, WHITE);
    const float clock = std::max(0.f, game.roundClock);
    TextC(TextFormat("%d:%02d", (int)clock / 60, (int)clock % 60), cx, bar.y + 5, 22, WHITE);
    TextC(TextFormat("ROUND %d  -  FIRST TO 6", game.round), cx, bar.y + 30, 10, {200, 204, 214, 255});
    for (int k = 0; k < TEAM_TARGET_SCORE; k++) {
        DrawRectangleRounded({bar.x + 80 - k * 14.f, bar.y + 52, 10, 5}, 1.f, 4, k < myScore ? ac : Fade(WHITE, 0.25f));
        DrawRectangleRounded({bar.x + bar.width - 90 + k * 14.f, bar.y + 52, 10, 5}, 1.f, 4, k < theirScore ? ec : Fade(WHITE, 0.25f));
    }
    TextC(TextFormat("%d LEFT", allyAlive), bar.x + 46, bar.y + 62, 10, ac);
    TextC(TextFormat("%d LEFT", enemyAlive), bar.x + bar.width - 46, bar.y + 62, 10, ec);

    // Round start: countdown ring, then GO!
    if (game.phase == PH_FREEZE) {
        const float t = std::max(0.f, game.phaseT), frac = t - floorf(t);
        const int n = std::max(1, (int)ceilf(t));
        const float r = 40 + 16 * frac;
        DrawRing({cx, cy - 120}, r - 4, r, 0, 360 * frac, 64, Fade(WHITE, 0.85f));
        TextC(TextFormat("%d", n), cx, cy - 140, 40, WHITE);
        TextC("GET READY", cx, cy - 66, 14, {220, 224, 232, 255});
    } else if (game.bannerT > 1.4f) {
        const float t = 2.2f - game.bannerT;
        const float sc = 1.f + (1.f - Smooth(t / 0.15f)) * 0.6f, a = 1.f - Smooth((t - 0.5f) / 0.3f);
        TextC("GO!", cx, cy - 150, (int)(56 * sc), Fade(ac, a));
    }

    // Kill feed, top right
    for (size_t i = 0; i < game.feed.size(); i++) {
        const FeedItem& fi = game.feed[i];
        const float a = Clamp(fi.t / 0.4f, 0, 1);
        const int kw = MeasureText(fi.killer.c_str(), 14), vw = MeasureText(fi.victim.c_str(), 14);
        const float w = kw + vw + 62.f, x = sw - 16 - w, y = 70 + i * 28.f;
        const bool mine = fi.killer == me.name || fi.victim == me.name;
        DrawRectangleRounded({x, y, w, 24}, 0.3f, 6, Fade({18, 20, 26, 255}, 0.72f * a));
        if (mine) DrawRectangleRoundedLinesEx({x, y, w, 24}, 0.3f, 6, 1.5f, Fade(WHITE, 0.6f * a));
        DrawText(fi.killer.c_str(), (int)x + 10, (int)y + 5, 14, Fade(Shade(TeamColor(fi.kTeam), 1.25f), a));
        DrawSkinPreview(nullptr, fi.weapon, {x + 17 + kw, y + 7, 26, 10});
        if (fi.head) DrawCircle((int)(x + 46 + kw), (int)y + 6, 3, {235, 84, 60, 255});
        DrawText(fi.victim.c_str(), (int)(x + w - vw - 10), (int)y + 5, 14, Fade(Shade(TeamColor(fi.vTeam), 1.25f), a));
    }

    // "ELIMINATED" when you get a kill
    if (game.killPopT > 0 && !KillCamActive()) {   // (not over a replay)
        const float t = 2.2f - game.killPopT, a = Clamp(game.killPopT / 0.4f, 0, 1);
        const float sc = 1.f + 0.3f * (1.f - Smooth(t / 0.12f));
        std::string vn = game.killPopName;
        for (auto& ch : vn) ch = (char)toupper((unsigned char)ch);
        TextC("ELIMINATED", cx, cy + 66, (int)(22 * sc), Fade(WHITE, a));
        TextC(vn.c_str(), cx, cy + 94, 14, Fade(ec, a));
        DrawRectangleRounded({cx - 40, cy + 114, 80, 20}, 0.5f, 6, Fade({250, 200, 70, 255}, 0.9f * a));
        TextC(game.killPopHead ? "+10  HEAD" : "+10", cx, cy + 118, 12, Fade(BLACK, a));
    }

    DrawText(TextFormat("%d FPS", GetFPS()), 10, 8, 10, Fade(WHITE, 0.6f));
    if (KillCamActive()) {   // a replay (of your death, or of your kill) takes over from the usual HUD
        DrawKillCamOverlay(sw, sh, KillCamYours() ? ac : ec);
    } else if (me.alive) {
        if (scopeA < 0.05f) { DrawCircle((int)cx, (int)cy, 3.2f, Fade(BLACK, 0.4f)); DrawCircle((int)cx, (int)cy, 2.2f, WHITE); }
        if (me.weapon == W_SNIPER && me.ammo <= 2 && me.reloadT <= 0) TextC("PRESS R TO RELOAD", cx, cy + 34, 12, Fade(WHITE, 0.85f));
        // Bottom left: your name and health
        std::string nm = profile.name.empty() ? "PLAYER" : profile.name;
        for (auto& ch : nm) ch = (char)toupper((unsigned char)ch);
        const float hx = 24, hy = sh - 84.f;
        DrawText(nm.c_str(), (int)hx + 2, (int)hy - 18, 12, {210, 214, 222, 255});
        DrawRectangleRounded({hx, hy, 236, 58}, 0.25f, 8, panel);
        const Color hc = me.hp > 35 ? WHITE : ec;
        DrawText(TextFormat("%d", (int)me.hp), (int)hx + 14, (int)hy + 11, 36, hc);
        DrawText("HP", (int)hx + 84, (int)hy + 30, 12, LIGHTGRAY);
        DrawRectangleRounded({hx + 110, hy + 25, 110, 9}, 1.f, 6, {50, 54, 64, 255});
        if (me.hp > 0) DrawRectangleRounded({hx + 110, hy + 25, 110 * me.hp / 100.f, 9}, 1.f, 6, me.hp > 35 ? ac : ec);
        // Bottom right: weapon, skin and ammo
        const float wx = sw - 260.f, wy = sh - 84.f;
        const Skin* sk = EquippedSkin(me.weapon);
        DrawText("[1] SNIPER   [2] KNIFE", (int)wx + 2, (int)wy - 18, 12, {210, 214, 222, 255});
        DrawRectangleRounded({wx, wy, 236, 58}, 0.25f, 8, panel);
        DrawText(me.weapon == W_SNIPER ? "SNIPER" : "KNIFE", (int)wx + 14, (int)wy + 9, 20, WHITE);
        DrawText(sk ? CATALOG[sk->cat].name : "Default", (int)wx + 14, (int)wy + 34, 12, sk ? RARITY_COLOR[CATALOG[sk->cat].rarity] : GRAY);
        if (me.weapon == W_SNIPER) {
            if (me.reloadT > 0) {
                DrawText("RELOADING", (int)wx + 128, (int)wy + 14, 14, WHITE);
                DrawRectangleRounded({wx + 128, wy + 36, 92, 6}, 1.f, 4, {50, 54, 64, 255});
                DrawRectangleRounded({wx + 128, wy + 36, 92 * (1.f - me.reloadT / RELOAD_TIME), 6}, 1.f, 4, ac);
            } else {
                for (int k = 0; k < MAG_SIZE; k++)
                    DrawRectangleRounded({wx + 140 + k * 16.f, wy + 13, 9, 32}, 0.4f, 4, k < me.ammo ? Color{250, 200, 70, 255} : Fade(WHITE, 0.18f));
            }
        } else {
            DrawSkinPreview(sk, W_KNIFE, {wx + 128, wy + 18, 92, 22});
        }
    } else {
        const int s = game.spectate;
        if (game.deathCamT > 0 && game.killerId >= 0)
            TextC(TextFormat("TAKEN OUT BY %s", game.f[game.killerId].name.c_str()), cx, sh - 120.f, 22, ec);
        else
            TextC(s >= 0 ? TextFormat("WATCHING %s  (CLICK TO SWITCH)", game.f[s].name.c_str()) : "YOU'RE OUT THIS ROUND", cx, sh - 120.f, 18, WHITE);
    }

    // Hit marker
    if (game.hitMarkerT > 0) {
        const Color c = game.hitWasKill ? Color{235, 84, 60, 255} : WHITE;
        const float o = 8, l = 7;
        DrawLineEx({cx - o, cy - o}, {cx - o - l, cy - o - l}, 2, c);
        DrawLineEx({cx + o, cy - o}, {cx + o + l, cy - o - l}, 2, c);
        DrawLineEx({cx - o, cy + o}, {cx - o - l, cy + o + l}, 2, c);
        DrawLineEx({cx + o, cy + o}, {cx + o + l, cy + o + l}, 2, c);
    }
    if (game.damageFlash > 0) DrawRectangle(0, 0, sw, sh, {200, 40, 30, (unsigned char)(game.damageFlash * 150)});

    // Round over: a banner across the middle, then the wipe into the next round
    // The round banner slides in when it first shows: at the start of the break, or once the kill cam is over.
    static bool bannerOn = false;
    static float bannerFrom = 0;
    if (game.phase != PH_ROUND_END || KillCamActive()) bannerOn = false;
    if (game.phase == PH_ROUND_END && KillCamActive()) {
        // The kill cam is playing: the result goes small at the top for now, the big banner comes after.
        const bool drawn = game.roundWinner < 0, win = game.roundWinner == ally;
        const bool last = game.matchWinner >= 0;   // this round won the match
        TextC(drawn ? "DRAW" : (win ? (last ? "VICTORY" : "ROUND WON") : (last ? "DEFEAT" : "ROUND LOST")), cx, 70, 18, drawn ? WHITE : (win ? ac : ec));
    } else if (game.phase == PH_ROUND_END) {
        if (!bannerOn) { bannerOn = true; bannerFrom = game.phaseT; }
        const float t = bannerFrom - game.phaseT, a = Smooth(t / 0.25f);
        const bool drawn = game.roundWinner < 0, win = game.roundWinner == ally;
        const bool last = game.matchWinner >= 0;   // this round won the match: the results come next
        const char* word = drawn ? "DRAW" : (win ? (last ? "VICTORY" : "ROUND WON") : (last ? "DEFEAT" : "ROUND LOST"));
        const Color wc = drawn ? WHITE : (win ? ac : ec);
        const float h = 130 * a, top = cy - 45 - h / 2;
        DrawRectangle(0, (int)top, sw, (int)h, Fade({12, 14, 18, 255}, 0.82f));
        DrawRectangle(0, (int)top, sw, 3, wc);
        DrawRectangle(0, (int)(top + h) - 3, sw, 3, wc);
        if (a > 0.6f) {
            TextC(word, cx, cy - 98, 40, wc);
            TextC(TextFormat("%d  -  %d", myScore, theirScore), cx, cy - 52, 22, WHITE);
            TextC(game.roundReason.c_str(), cx, cy - 22, 12, {200, 204, 214, 255});
        }
        DrawWipe(sw, sh, Smooth((0.6f - game.phaseT) / 0.6f));
    }
    if (game.fadeInT > 0) DrawWipe(sw, sh, Smooth(game.fadeInT / 0.6f));

    if (game.phase == PH_MATCH_END) {
        DrawRectangle(0, 0, sw, sh, {12, 14, 18, 200});
        const bool won = game.matchWinner == ally;
        TextC(won ? "VICTORY" : "DEFEAT", cx, cy - 170, 64, won ? ac : ec);
        TextC(TextFormat("%d  -  %d", myScore, theirScore), cx, cy - 92, 36, WHITE);
        TextC(TextFormat("KILLS %d   DEATHS %d", me.kills, me.deaths), cx, cy - 44, 20, LIGHTGRAY);
        TextC(TextFormat("+%d COINS", game.coinsEarned), cx, cy - 6, 30, {250, 200, 70, 255});
        {
            float rec;
            const char* note = CoachResult(rec)
                ? "SENSITIVITY COACH: RECOMMENDATION READY - SEE SETTINGS"
                : game.coachFlicks >= COACH_MIN_FLICKS
                      ? TextFormat("SENSITIVITY COACH: %d FLICKS MEASURED (MATCH %d OF %d)", game.coachFlicks, std::min(profile.coachMatches, COACH_MATCHES), COACH_MATCHES)
                      : "SENSITIVITY COACH: NOT ENOUGH FLICKS THIS MATCH";
            TextC(note, cx, cy + 30, 12, {170, 200, 255, 255});
            if (profile.difficulty == 3 && !NetIsClient())
                TextC(TextFormat("ADAPTIVE BOTS: SKILL NOW %d%% (%+d%%)", (int)roundf(profile.botSkill * 100), (int)roundf(game.skillDelta * 100)),
                      cx, cy + 46, 12, {255, 200, 120, 255});
        }
        if (NetIsHost()) {
            if (Button({cx - 130, cy + 70, 260, 50}, "Back to Room", true, {40, 110, 100, 255}) || IsKeyPressed(KEY_ENTER)) NetHostBackToRoom();
        } else if (NetIsClient()) {
            TextC("WAITING FOR THE HOST...", cx, cy + 132, 14, LIGHTGRAY);
            if (Button({cx - 130, cy + 70, 260, 50}, "Leave Room", true, {120, 40, 40, 255})) { NetLeave(); GoToLobby(); }
        } else if (Button({cx - 130, cy + 70, 260, 50}, "Back to Lobby", true, {40, 110, 100, 255}) || IsKeyPressed(KEY_ENTER)) {
            GoToLobby();
        }
    }
    if (game.menu == MENU_PAUSE) {
        DrawRectangle(0, 0, sw, sh, {0, 0, 0, 170});
        TextC("PAUSED", cx, cy - 120, 50, WHITE);
        if (Button({cx - 130, cy - 40, 260, 50}, "Resume")) { game.menu = MENU_NONE; DisableCursor(); }
        if (Button({cx - 130, cy + 24, 260, 50}, "Settings")) game.menu = MENU_HUB_SETTINGS;
        if (Button({cx - 130, cy + 88, 260, 50}, NetIsHost() ? "End Match & Close Server" : NetIsClient() ? "Leave Match" : "Forfeit to Lobby",
                   true, {120, 40, 40, 255})) {
            profile.losses++; SaveProfile(); NetLeave(); GoToLobby();
        }
    } else if (game.menu == MENU_HUB_SETTINGS) {
        MenuMatchSettings(sw, sh);
    }
}
