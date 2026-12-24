// The match state, and starting matches and rounds.
#ifndef SD_GAME_GAME_HPP
#define SD_GAME_GAME_HPP

#include "../core/types.hpp"
#include "Fighter.hpp"
#include "../skins/Skins.hpp"

enum Screen { SCR_LOBBY, SCR_MATCH, SCR_RANGE };

enum Phase { PH_FREEZE, PH_LIVE, PH_ROUND_END, PH_MATCH_END };

enum Menu { MENU_NONE, MENU_HUB_CASES, MENU_HUB_INV, MENU_HUB_SETTINGS, MENU_PAUSE, MENU_HUB_MP, MENU_ROOM };

struct Tracer { Vector3 a, b; float t; Color c; };

struct FeedItem { std::string killer, victim; int kTeam, vTeam, weapon; bool head; float t; };

struct Game {
    Screen screen = SCR_LOBBY;
    Menu menu = MENU_NONE;
    bool inputBlocked = false;  // the Steam overlay is open: ignore mouse and keyboard
    bool quit = false;          // "Quit Game" was pressed
    std::vector<Fighter> f;  // index 0 is always the local player
    std::vector<Tracer> tracers;
    std::vector<FeedItem> feed;
    int numTeams = 2, perTeam = 1;
    bool ffa = false;
    std::vector<int> score;
    int round = 1;
    Phase phase = PH_FREEZE;
    float phaseT = 0, roundClock = 0;
    int roundWinner = -1, matchWinner = -1;
    int coinsEarned = 0;
    float hitMarkerT = 0;
    bool hitWasKill = false;
    float damageFlash = 0;
    int spectate = -1;
    float deathCamT = 0;
    float bannerT = 0, labelT = 0, fadeInT = 0, killPopT = 0;
    std::string killPopName, roundReason;
    bool killPopHead = false;
    struct Coach { bool flicking = false; float t = 0, still = 0, y0 = 0, p0 = 0, scope0 = 0, prevYaw = 0, prevPitch = 0, restYaw = 0, restPitch = 0; } coach;
    int coachFlicks = 0;
    // What the bots have learned about you this match.
    struct Habit { int knifeKills = 0, sniperKills = 0; std::vector<Vector3> spots; } habit;
    int roundKills = 0;
    float skillDelta = 0;
    int reasonCode = 0;
    int killerId = -1;
    // Which lobby pad we are standing on, and how long until the match starts
    int padIndex = -1;
    float padT = 0;
    // Case opening and the inventory screen
    float caseRollT = -1;
    int caseWeapon = 0;
    Skin caseResult{};
    bool caseHasResult = false;
    int invSel = -1;
    float invScroll = 0;
    std::string toast;
    float toastT = 0;
};
extern Game game;

static const int TEAM_TARGET_SCORE = 6;
static const char* BOT_NAMES[] = {"Ghost", "Viper", "Hawk", "Raven", "Blitz", "Nova", "Echo", "Rook", "Shade", "Talon",
                                  "Zero", "Flint", "Onyx", "Jinx", "Bolt", "Saber", "Frost", "Drift", "Pike", "Ash",
                                  "Volt", "Kite", "Lynx", "Moss"};

void        Toast(const std::string& s);
Color       TeamColor(int team);
std::string TeamName(int team);
void        SpawnRound();
void        BeginMatch(const std::vector<Fighter>& list, int perTeam, bool ffa, int numTeams);
void        StartMatch(int perTeam, bool ffa);
void        GoToLobby();

#endif
