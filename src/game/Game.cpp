// The game state: command-line options, teams, and starting matches and rounds.

#include "Game.hpp"

#include "../core/Utils.hpp"
#include "KillCam.hpp"
#include "../net/Host.hpp"
#include "../render/ViewModel.hpp"
#include "../world/Maps.hpp"
#include "../world/World.hpp"

Game game;

// --- Command-line options (see main.cpp) ---
bool Game::isFlag(const char* const name) {
    const std::string key = name;
    return isFlag(key);
}

bool Game::isFlag(const std::string& name) {
    return flags.find(name) != flags.end();
}

void Toast(const std::string& s) { game.toast = s; game.toastT = 3; }

// --- Teams ---
static const float ROUND_TIME = 75.f;

Color TeamColor(int team) {
    if (!game.ffa) return team == 0 ? Color{56, 168, 176, 255} : Color{226, 104, 80, 255};
    static const Color c[] = {{60, 130, 255, 255}, {235, 60, 60, 255}, {70, 220, 90, 255},
                                {250, 200, 40, 255}, {200, 90, 255, 255}, {255, 140, 40, 255}};
    return c[team % 6];
}

std::string TeamName(int team) {
    if  (!game.ffa) return team == 0 ? "BLUE" : "RED";
    for (auto& f : game.f) if (f.team == team) return f.name;
    return "?";
}

// --- Starting matches and rounds ---
// Antoine wanted to memset() this to 0, but can't: the struct has containers like std::string.
// mira: no memset. we know. stop suggesting memset.
static void InitCharacter(Fighter& character) {
    character.vel         =  {0, 0, 0};
    character.pitch       =  0;
    character.hp          =  100;
    character.alive       =  true;
    character.weapon      =  W_SNIPER;
    character.ammo        =  MAG_SIZE;
    character.fireCd      =  0;
    character.knifeCd     =  0;
    character.reloadT     =  0;
    character.scopeT      =  0;
    character.wantScope   =  false;
    character.swapT       =  0;
    character.target      = -1;
    character.reactT      =  0;
    character.lastPos     =  character.pos;
    character.stuckT      =  0;
    character.eyeH        =  EYE_STAND;
    character.sliding     =  false;
    character.slideCd     =  0;
    character.landDip     =  0;
    character.deathT      =  0;
    character.swingT      =  0;
    character.recoilT     =  0;
    character.crouchHoldT =  0;
    character.crouchHeld  =  false;
}

void SpawnRound() {
    KillCamReset();
    BuildArena(game.round - 1);   // each round moves on to the next map
    const GameMap* map = CurrentMap() >= 0 ? &GetMap(CurrentMap()) : nullptr;
    std::vector<int> teamCount(game.numTeams, 0);
    std::vector<Vector3> ffaSpawns = {
        {-12, 0, -20}, {12, 0, 20},
        {12, 0, -20},  {-12, 0, 20},
        {-12, 0, 0},   {12, 0, 0},
        {0, 0, -20},   {0, 0, 20}
    };
    if (map && !map->ffaSpawns.empty()) ffaSpawns = map->ffaSpawns;
    std::shuffle(ffaSpawns.begin(), ffaSpawns.end(), rng);
    for (size_t i = 0; i < game.f.size(); i++) {
        Fighter& character = game.f[i];
        const int k = teamCount[character.team]++;
        if (game.ffa) {
            character.pos = ffaSpawns[i % ffaSpawns.size()];
            character.yaw = atan2f(-character.pos.x, -character.pos.z);
        } else if (map) {   // the map's spawn points for this team, in order (the middle ones first)
            const std::vector<MapSpawn>& sp = map->spawns[character.team % 2];
            character.pos = sp[k % sp.size()].pos;
            character.yaw = sp[k % sp.size()].yaw;
        } else {
            const float spread = game.perTeam == 1 ? 0 : Lerp(-12, 12, k / float(game.perTeam - 1));
            const float z = (character.team == 0 ? -1 : 1) * (game.perTeam > 4 ? 19.5f + (k % 2) * 1.5f : 20.f);
            character.pos = {spread, 0, z};
            character.yaw = character.team == 0 ? 0 : PI;
        }
        InitCharacter(character);
    }
    game.tracers.clear();
    game.phase      =  PH_FREEZE;
    game.phaseT     =  4.f;
    game.fadeInT    =  game.round > 1 ? 0.6f : 0.f;
    game.labelT     =  2.5f;
    game.bannerT    =  0;
    game.roundKills =  0;
    game.killPopT   =  0;
    game.roundClock =  ROUND_TIME;
    game.spectate   = -1;
    game.deathCamT  =  0;
    view = ViewAnim{};
    NetOnSpawnRound();
}

// Starts a match with the given fighters. Index 0 is always you.
void BeginMatch(const std::vector<Fighter>& list, int perTeam, bool ffa, int numTeams) {
    game.f   = list;
    game.ffa = ffa;
    game.perTeam  = ffa ? 1 : perTeam;
    game.numTeams = numTeams;
    game.score.assign(game.numTeams, 0);
    game.round       =  1;
    game.coinsEarned =  0;
    game.coachFlicks =  0;
    game.habit       =  Game::Habit{};
    game.skillDelta  =  0;
    game.feed.clear();
    game.matchWinner = -1;
    game.screen      = SCR_MATCH;
    game.menu        = MENU_NONE;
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
        Fighter character;
        character.isPlayer = (i == 0);
        character.name = character.isPlayer ? "You" : BOT_NAMES[names[i % 24]];
        character.team = ffa ? i : (i < perTeam ? 0 : 1);
        list.push_back(character);
    }
    BeginMatch(list, perTeam, ffa, ffa ? total : 2);
}

void GoToLobby() {
    BuildLobby();
    game.screen = SCR_LOBBY;
    game.menu   = MENU_NONE;
    game.f.clear();
    Fighter character;
    character.isPlayer = true; character.name = "You";
    character.pos = {0, 0, -6};
    character.yaw = 0;
    game.f.push_back(character);
    game.padIndex = -1; game.padT = 0;
    DisableCursor();
}
