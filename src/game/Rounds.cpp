#include "Rounds.hpp"
#include "Bots.hpp"
#include "Coach.hpp"
#include "Combat.hpp"
#include "KillCam.hpp"
#include "Fighter.hpp"
#include "Game.hpp"
#include "PlayerInput.hpp"
#include "../net/Client.hpp"
#include "../net/Interp.hpp"
#include "../net/Multiplayer.hpp"
#include "../render/ViewModel.hpp"
#include "../save/Profile.hpp"

// Why the round ended, from your point of view. code: 0 = elimination, 1 = time ran out, 2 = everyone died.
std::string ReasonText(int winner, int code) {
    std::string s = code == 2 ? "EVERYONE WAS ELIMINATED"
                    : code == 1 || winner < 0 ? "TIME RAN OUT"
                    : game.ffa ? TeamName(winner) + " WAS THE LAST ONE STANDING"
                    : winner == game.f[0].team ? "THE ENEMY TEAM WAS ELIMINATED" : "YOUR TEAM WAS ELIMINATED";
    for (auto& c : s) c = (char)toupper((unsigned char)c);
    return s;
}

static void CheckRoundEnd() {
    std::vector<int> alive(game.numTeams, 0);
    for (auto& p : game.f) if (p.alive) { alive[p.team]++; }
    int teamsAlive =  0;
    int last       = -1;
    for (int t = 0; t < game.numTeams; t++) {
        if (alive[t] > 0) { teamsAlive++; last = t; }
    }
    int winner = -2;
    const bool byKill = teamsAlive <= 1;   // the last kill ended it (not the clock)
    if (teamsAlive <= 1) { winner = last; }  // -1 = everyone died
    else if (game.roundClock <= 0) {
        // Out of time: whoever has more people alive takes the round. A tie gives nobody the point.
        int  best  = -1;
        int  bestN =  0;
        bool tie   = false;
        for (int t = 0; t < game.numTeams; t++) {
            if (alive[t] > bestN) {
                bestN = alive[t];
                best  = t;
                tie   = false;
            }
            else if (alive[t] == bestN) {
                tie = true;
            }
        }
        winner = tie ? -1 : best;
    }
    if (winner == -2) { return; }
    game.roundWinner = winner;
    game.reasonCode  = winner < 0 ? (teamsAlive == 0 ? 2 : 1) : (teamsAlive > 1 ? 1 : 0);
    game.roundReason = ReasonText(winner, game.reasonCode);
    if (profile.difficulty == 3 && !NetIsHost()) {
        // Adaptive: bots get sharper when you win rounds and get kills, and ease off when you struggle.
        const bool  won    = winner >= 0 && winner == game.f[0].team;
        const float perf   = (float)game.roundKills - (game.f[0].alive ? 0.f : 1.f);
        const float delta  = 0.035f * perf + (winner < 0 ? 0.f : (won ? 0.03f : -0.03f));
        const float before = profile.botSkill;
        profile.botSkill = Clamp(profile.botSkill + delta, 0.05f, 0.95f);
        game.skillDelta += profile.botSkill - before;
    }
    if (winner >= 0) {
        game.score[winner]++;
        if (winner == game.f[0].team) {
            game.coinsEarned += 5;
        }
    }
    if (winner >= 0 && game.score[winner] >= TEAM_TARGET_SCORE) {
        game.matchWinner = winner;
        game.phase = PH_MATCH_END;
        const bool won = winner == game.f[0].team;
        game.coinsEarned += won ? 100 : 30;
        profile.coins += game.coinsEarned;
        if (won) { profile.wins++; }
        else { profile.losses++; }
        if (game.coachFlicks >= COACH_MIN_FLICKS) { 
            profile.coachMatches++;
        }
        SaveProfile();
        EnableCursor();
    } else {
        game.phase = PH_ROUND_END;
        game.phaseT = byKill ? ROUND_END_KILL_TIME : ROUND_END_TIME;   // a longer break when there's a kill cam to watch
        game.roundEndTotal = game.phaseT;
    }
}

void UpdateMatch(float dt) {
    const bool inSettings = game.menu == MENU_HUB_SETTINGS;   // opened from the pause menu
    const bool paused = game.menu == MENU_PAUSE || inSettings;
    const bool padB = paused && IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);
    if (IsKeyPressed(KEY_ESCAPE) || padB || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT))) {
        if (inSettings) {   // back out of Settings to the pause menu
            SaveProfile();
            game.menu = MENU_PAUSE;
            return;
        }
        if (game.phase != PH_MATCH_END) {
            game.menu = paused ? MENU_NONE : MENU_PAUSE;
            if (game.menu == MENU_PAUSE) { EnableCursor(); }
            else { DisableCursor(); }
            return;
        }
    }
    if (game.phase == PH_MATCH_END) {
        if (paused) game.menu = MENU_NONE;   // an online match ended while you were in the menu: show the results
        return;
    }
    // Offline, the pause menu stops the game. Online it can't: the host runs the match for everyone, so
    // the match keeps going and only your own controls stop while the menu is open.
    const bool online = NetIsHost() || NetIsClient();
    if (paused && !online) return;

    game.hitMarkerT = std::max(0.f, game.hitMarkerT - dt);
    game.damageFlash = std::max(0.f, game.damageFlash - dt);
    game.deathCamT = std::max(0.f, game.deathCamT - dt);
    game.bannerT = std::max(0.f, game.bannerT - dt);
    game.labelT = std::max(0.f, game.labelT - dt);
    game.fadeInT = std::max(0.f, game.fadeInT - dt);
    game.killPopT = std::max(0.f, game.killPopT - dt);
    for (auto& x : game.f) if (!x.alive) x.deathT += dt;
    for (auto& t : game.tracers) t.t -= dt;
    game.tracers.erase(std::remove_if(game.tracers.begin(), game.tracers.end(), [](const Tracer& t) { return t.t <= 0; }), game.tracers.end());
    for (auto& fi : game.feed) fi.t -= dt;
    game.feed.erase(std::remove_if(game.feed.begin(), game.feed.end(), [](const FeedItem& x) { return x.t <= 0; }), game.feed.end());

    const bool frozen = game.phase == PH_FREEZE;
    if (NetIsClient()) {  // the host runs the clock; just count down smoothly between updates
        game.phaseT -= dt;
        if (game.phase == PH_LIVE) game.roundClock -= dt;
    } else if (game.phase == PH_FREEZE) {
        game.phaseT -= dt;
        if (game.phaseT <= 0) { game.phase = PH_LIVE; game.bannerT = 2.2f; }
    } else if (game.phase == PH_LIVE) {
        game.roundClock -= dt;
    }

    Fighter& me = game.f[0];
    if (me.alive && KillCamActive() && !paused && !game.inputBlocked &&
        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_SPACE) || (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))))
        KillCamSkip();   // the replay of your own kill, at the end of a round
    if (me.alive) {
        if (!paused) { PlayerLook(me); CoachUpdate(me, dt); }
        UpdateWeaponTimers(me, dt);
        if (!paused) PlayerCombat(me, frozen || game.phase == PH_ROUND_END);
        PlayerMove(me, dt, frozen || paused);
        UpdateViewAnim(me, dt);
    } else if (KillCamActive()) {
        // The kill cam: click, Space or A skips it
        if (!paused && !game.inputBlocked && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_SPACE) ||
                                               (IsGamepadAvailable(0) && IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))))
            KillCamSkip();
    } else if (!paused && !game.inputBlocked && game.deathCamT <= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        // Click to switch who you're watching
        for (size_t k = 1; k <= game.f.size(); k++) {
            const int idx = (game.spectate + (int)k) % (int)game.f.size();
            if (game.f[idx].alive) { game.spectate = idx; break; }
        }
    }
    if (NetIsClient()) {
        NetClientInterpolate(dt);
        return;  // rounds, bots and scoring all happen on the host
    }
    for (size_t i = 1; i < game.f.size(); i++) {
        Fighter& x = game.f[i];
        if (!x.alive) continue;
        if (x.remote < 0) UpdateBot((int)i, dt, frozen || game.phase == PH_ROUND_END);
        else TrailStep(x, dt);  // another player: move smoothly between their packets
    }

    // Gently push overlapping fighters apart so nobody ends up standing inside someone else.
    for (size_t i = 0; i < game.f.size(); i++)
        for (size_t j = i + 1; j < game.f.size(); j++) {
            Fighter &a = game.f[i], &b = game.f[j];
            if (!a.alive || !b.alive) continue;
            Vector3 d = Vector3Subtract(a.pos, b.pos); d.y = 0;
            const float l = Vector3Length(d);
            if (l < 0.7f && l > 1e-4f) {
                const Vector3 push = Vector3Scale(d, (0.7f - l) / l * 0.5f);
                a.pos = Vector3Add(a.pos, push); b.pos = Vector3Subtract(b.pos, push);
            }
        }

    if (game.phase == PH_LIVE) { CheckRoundEnd(); }
    else if (game.phase == PH_ROUND_END) {
        game.phaseT -= dt;
        if (game.phaseT <= 0) { game.round++; SpawnRound(); }
    }
}
