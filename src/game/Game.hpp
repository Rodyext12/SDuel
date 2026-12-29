// The match state, and starting matches and rounds.
#ifndef BB_GAME_GAME_HPP
#define BB_GAME_GAME_HPP

#include "../core/types.hpp"
#include "Fighter.hpp"
#include "../skins/Skins.hpp"

enum Screen { SCR_LOBBY, SCR_MATCH, SCR_RANGE };

enum Phase { PH_FREEZE, PH_LIVE, PH_ROUND_END, PH_MATCH_END };

static const float DEATH_CAM_TIME = 0.8f;   // the camera pulling back from your body, before the kill cam
static const float ROUND_END_TIME = 3.5f;       // the break between rounds...
static const float ROUND_END_KILL_TIME = 6.3f;  // ...and when the round ended on a kill (time for the kill cam)
static const int CHARM_PICK_CLOSED = -3;   // game.charmPick when the charm picker isn't open
static const int CASE_CHARM = 2;           // game.caseWeapon for the charm case (0 and 1 are the weapons)
static const int INV_NONE = -100;          // game.invSel when nothing is selected (-1 is the default rifle or knife)

enum Menu { MENU_NONE, MENU_HUB_CASES, MENU_HUB_INV, MENU_HUB_SETTINGS, MENU_PAUSE, MENU_HUB_MP, MENU_ROOM };

struct Tracer { Vector3 a, b; float t; Color c; };

struct FeedItem { std::string killer, victim; int kTeam, vTeam, weapon; bool head; float t; };

# include <map>


struct Game {
    Screen                screen       =  SCR_LOBBY;
    Menu                  menu         =  MENU_NONE;
    bool                  inputBlocked =  false; // the Steam overlay is open: ignore mouse and keyboard
    bool                  quit         =  false; // "Quit Game" was pressed
    std::vector<Fighter>  f;                     // index 0 is always the local player
    std::vector<Tracer>   tracers;
    std::vector<FeedItem> feed;
    int                   numTeams     =  2;
    int                   perTeam      =  1;
    bool                  ffa          =  false;
    std::vector<int>      score;
    int                   round        =  1;
    Phase                 phase        =  PH_FREEZE;
    float                 phaseT       =  0;
    float                 roundClock   =  0;
    int                   roundWinner  = -1;
    int                   matchWinner  = -1;
    int                   coinsEarned  =  0;
    float                 hitMarkerT   =  0;
    bool                  hitWasKill   =  false;
    float                 damageFlash  =  0;
    int                   spectate     = -1;
    float                 deathCamT    =  0;
    float                 bannerT      =  0;
    float                 labelT       =  0;
    float                 fadeInT      =  0;
    float                 killPopT     =  0;
    //
    std::string           killPopName;
    std::string           roundReason;
    bool                  killPopHead  = false;
    struct Coach {
        bool  flicking  =  false;
        float t         =  0;
        float still     =  0;
        float y0        =  0;
        float p0        =  0;
        float scope0    =  0;
        float prevYaw   =  0;
        float prevPitch =  0;
        float restYaw   =  0;
        float restPitch =  0;
    }  coach;
    int                  coachFlicks = 0;
    // What the bots have learned about you this match.
    struct Habit {
        int                  knifeKills  =  0;
        int                  sniperKills =  0;
        std::vector<Vector3> spots;
    } habit;
    //
    int                      roundKills =  0;
    float                    skillDelta =  0;
    int                      reasonCode =  0;
    float                    roundEndTotal = ROUND_END_TIME;   // how long this round's break is (for the banner timing)
    int                      killerId   = -1;
    // Which lobby pad we are standing on, and how long until the match starts
    int                      padIndex   = -1;
    float                    padT       =  0;
    // Case opening and the inventory screen
    float                    caseRollT  = -1;
    int                      caseWeapon =  0;
    Skin                     caseResult{};
    Charm                    caseCharm{};      // when caseWeapon is CASE_CHARM
    bool                     caseHasResult = false;
    int                      invSel     = -1;
    float                    invScroll  =  0;
    int                      invCat     =  0;     // inventory tab: 0 snipers, 1 knives, 2 charms
    int                      charmPick  = CHARM_PICK_CLOSED;   // choosing a charm for a rifle: the skin index, -1 for the default rifle
    std::string              toast;
    float                    toastT     =  0;
    // setting / flags
    std::map<std::string, std::string> flags;
    bool                               isFlag(const char* const  name);
    bool                               isFlag(const std::string& name);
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
