#include "Game.hpp"
#include "../core/Utils.hpp"
#include "../net/Host.hpp"
#include "../render/ViewModel.hpp"
#include "../world/World.hpp"

Game game;

void Toast(const std::string& s) { game.toast = s; game.toastT = 3; }

static const float ROUND_TIME = 75.f;

Color TeamColor(int team) {
    if (!game.ffa) return team == 0 ? Color{56, 168, 176, 255} : Color{226, 104, 80, 255};
    static const Color c[] = {{60, 130, 255, 255}, {235, 60, 60, 255}, {70, 220, 90, 255},
                              {250, 200, 40, 255}, {200, 90, 255, 255}, {255, 140, 40, 255}};
    return c[team % 6];
}

std::string TeamName(int team) {
    if (!game.ffa) return team == 0 ? "BLUE" : "RED";
    for (auto& f : game.f) if (f.team == team) return f.name;
    return "?";
}

void SpawnRound() {
    BuildArena((game.round - 1) % 2);
    std::vector<int> teamCount(game.numTeams, 0);
    std::vector<Vector3> ffaSpawns = {{-12, 0, -20}, {12, 0, 20}, {12, 0, -20}, {-12, 0, 20}, {-12, 0, 0}, {12, 0, 0},
                                      {0, 0, -20}, {0, 0, 20}};
    std::shuffle(ffaSpawns.begin(), ffaSpawns.end(), rng);
    for (size_t i = 0; i < game.f.size(); i++) {
        Fighter& p = game.f[i];
        const int k = teamCount[p.team]++;
        if (game.ffa) {
            p.pos = ffaSpawns[i % ffaSpawns.size()];
            p.yaw = atan2f(-p.pos.x, -p.pos.z);
        } else {
            const float spread = game.perTeam == 1 ? 0 : Lerp(-12, 12, k / float(game.perTeam - 1));
            const float z = (p.team == 0 ? -1 : 1) * (game.perTeam > 4 ? 19.5f + (k % 2) * 1.5f : 20.f);
            p.pos = {spread, 0, z};
            p.yaw = p.team == 0 ? 0 : PI;
        }
        p.vel = {0, 0, 0};
        p.pitch = 0;
        p.hp = 100; p.alive = true; p.weapon = W_SNIPER; p.ammo = MAG_SIZE;
        p.fireCd = 0; p.knifeCd = 0; p.reloadT = 0; p.scopeT = 0; p.wantScope = false; p.swapT = 0;
        p.target = -1; p.reactT = 0; p.lastPos = p.pos; p.stuckT = 0;
        p.eyeH = EYE_STAND; p.sliding = false; p.slideCd = 0; p.landDip = 0; p.deathT = 0;
        p.swingT = 0; p.recoilT = 0; p.crouchHoldT = 0; p.crouchHeld = false;
    }
    game.tracers.clear();
    game.phase = PH_FREEZE;
    game.phaseT = 4.f;
    game.fadeInT = game.round > 1 ? 0.6f : 0.f;
    game.labelT = 2.5f;
    game.bannerT = 0;
    game.roundKills = 0;
    game.killPopT = 0;
    game.roundClock = ROUND_TIME;
    game.spectate = -1;
    game.deathCamT = 0;
    view = ViewAnim{};
    NetOnSpawnRound();
}

// Starts a match with the given fighters. Index 0 is always you.
void BeginMatch(const std::vector<Fighter>& list, int perTeam, bool ffa, int numTeams) {
    game.f = list;
    game.ffa = ffa;
    game.perTeam = ffa ? 1 : perTeam;
    game.numTeams = numTeams;
    game.score.assign(game.numTeams, 0);
    game.round = 1;
    game.coinsEarned = 0;
    game.coachFlicks = 0;
    game.habit = Game::Habit{};
    game.skillDelta = 0;
    game.feed.clear();
    game.matchWinner = -1;
    game.screen = SCR_MATCH;
    game.menu = MENU_NONE;
    SpawnRound();
    DisableCursor();
}

// Solo match against bots (the lobby duel pads).
void StartMatch(int perTeam, bool ffa) {
    const int total = ffa ? perTeam : perTeam * 2;
    std::vector<int> names(24);
    for (int i = 0; i < 24; i++) names[i] = i;
    std::shuffle(names.begin(), names.end(), rng);
    std::vector<Fighter> list;
    for (int i = 0; i < total; i++) {
        Fighter p;
        p.isPlayer = (i == 0);
        p.name = p.isPlayer ? "You" : BOT_NAMES[names[i % 24]];
        p.team = ffa ? i : (i < perTeam ? 0 : 1);
        list.push_back(p);
    }
    BeginMatch(list, perTeam, ffa, ffa ? total : 2);
}

void GoToLobby() {
    BuildLobby();
    game.screen = SCR_LOBBY;
    game.menu = MENU_NONE;
    game.f.clear();
    Fighter p; p.isPlayer = true; p.name = "You"; p.pos = {0, 0, -6}; p.yaw = 0;
    game.f.push_back(p);
    game.padIndex = -1; game.padT = 0;
    DisableCursor();
}
