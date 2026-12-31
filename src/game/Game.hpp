// The match state, and starting matches and rounds.
//
// Everything the game is doing right now lives in one global, `game` (below): which screen you're on, every
// fighter, the score, the round phase and the menus. Most of the code reads and changes it directly.
#ifndef BB_GAME_GAME_HPP
#define BB_GAME_GAME_HPP

#include "../core/types.hpp"
#include "Fighter.hpp"
#include "../skins/Skins.hpp"
#include "../core/Keybinds.hpp"

#include <map>

// Where you are: walking around the lobby, in a match, or in the shooting range sensitivity test.
enum Screen { SCR_LOBBY, SCR_MATCH, SCR_RANGE };

// The parts of a round: frozen at spawn (nobody moves), live, the break after the round, and the match result.
enum Phase { PH_FREEZE, PH_LIVE, PH_ROUND_END, PH_MATCH_END };

static const float DEATH_CAM_TIME = 0.8f;   // the camera pulling back from your body, before the kill cam
static const float ROUND_END_TIME = 3.5f;       // the break between rounds...
static const float ROUND_END_KILL_TIME = 6.3f;  // ...and when the round ended on a kill (time for the kill cam)
static const int CHARM_PICK_CLOSED = -3;   // game.charmPick when the charm picker isn't open
static const int CASE_CHARM = 2;           // game.caseWeapon for the charm case (0 and 1 are the weapons)
static const int INV_NONE = -100;          // game.invSel when nothing is selected (-1 is the default rifle or knife)

// Which menu is open. The HUB ones are the tabs of the Tab menu; MENU_ROOM is an online game's room screen.
enum Menu { MENU_NONE, MENU_HUB_CASES, MENU_HUB_INV, MENU_HUB_SETTINGS, MENU_PAUSE, MENU_HUB_MP, MENU_ROOM };

struct Tracer { Vector3 a, b; float t; Color c; };   // a bullet trail from a to b, fading out as t counts down

// One line of the kill feed: who got whom, their teams, with what (W_SNIPER or W_KNIFE), headshot, time left.
struct FeedItem { std::string killer, victim; int kTeam, vTeam, weapon; bool head; float t; };

struct Game {
    Screen                screen       =  SCR_LOBBY;
    Menu                  menu         =  MENU_NONE;
    bool                  inputBlocked =  false; // the Steam overlay is open: ignore mouse and keyboard
    bool                  quit         =  false; // "Quit Game" was pressed
    std::vector<Fighter>  f;                     // index 0 is always the local player
    std::vector<Tracer>   tracers;
    std::vector<FeedItem> feed;
    // The match
    int                   numTeams     =  2;     // 2, or one per player in free-for-all
    int                   perTeam      =  1;     // players on each team (1 = 1v1)
    bool                  ffa          =  false; // free-for-all: everyone against everyone
    std::vector<int>      score;                 // rounds won, per team
    int                   round        =  1;
    Phase                 phase        =  PH_FREEZE;
    float                 phaseT       =  0;     // time left in this phase (freeze and round end)
    float                 roundClock   =  0;     // time left in the round
    int                   roundWinner  = -1;     // team that won the round just played, or -1
    int                   matchWinner  = -1;     // team that won the match, or -1 while it's still going
    int                   coinsEarned  =  0;     // this match, paid out at the end
    // Effects and HUD timers (seconds left)
    float                 hitMarkerT   =  0;     // the hit marker on the crosshair
    bool                  hitWasKill   =  false; // that hit was a kill (the marker turns red)
    float                 damageFlash  =  0;     // red edges when you get hit
    int                   spectate     = -1;     // a teammate to watch after you die, or -1
    float                 deathCamT    =  0;     // the camera pulling back from your body
    float                 bannerT      =  0;     // the "GO!" banner when the round starts
    float                 labelT       =  0;     // the weapon name after swapping
    float                 fadeInT      =  0;     // the wipe opening at the start of a round
    float                 killPopT     =  0;     // the "YOU TOOK OUT ..." popup
    //
    std::string           killPopName;           // who that popup names
    std::string           roundReason;           // why the round ended, for the banner (see ReasonText)
    bool                  killPopHead  = false;  // it was a headshot
    // The sensitivity coach watching your current flick (see game/Coach.cpp).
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
    int                  coachFlicks = 0;        // flicks measured this match
    // What the bots have learned about you this match.
    struct Habit {
        int                  knifeKills  =  0;
        int                  sniperKills =  0;
        std::vector<Vector3> spots;              // where you got your last kills from (bots start watching them)
    } habit;
    //
    int                      roundKills =  0;    // your kills this round
    float                    skillDelta =  0;    // how much the adaptive bots' skill changed this match
    int                      reasonCode =  0;    // why the round ended: 0 elimination, 1 time ran out, 2 everyone died
    float                    roundEndTotal = ROUND_END_TIME;   // how long this round's break is (for the banner timing)
    int                      killerId   = -1;    // who took you out this round (for the death cam), or -1
    // Which lobby pad we are standing on, and how long until the match starts
    int                      padIndex   = -1;
    float                    padT       =  0;
    // Case opening and the inventory screen
    float                    caseRollT  = -1;    // the case opening animation (-1 = not opening)
    int                      caseWeapon =  0;    // which case: W_SNIPER, W_KNIFE or CASE_CHARM
    Skin                     caseResult{};
    Charm                    caseCharm{};      // when caseWeapon is CASE_CHARM
    bool                     caseHasResult = false;
    int                      invSel     = -1;    // the selected card: an index into profile.inv (or charms), -1 the default weapon, INV_NONE nothing
    float                    invScroll  =  0;
    int                      invCat     =  0;     // inventory tab: 0 snipers, 1 knives, 2 charms
    int                      charmPick  = CHARM_PICK_CLOSED;   // choosing a charm for a rifle: the skin index, -1 for the default rifle
    std::string              toast;              // a short message at the bottom of the screen (see Toast)
    float                    toastT     =  0;
    // Command-line options (see main.cpp): --name or --name=value, by name
    std::map<std::string, std::string> flags;
    bool                               isFlag(const char* const  name);   // was --name given?
    bool                               isFlag(const std::string& name);
    //
    bb_inputs_manager                  inputManager;
};
extern Game game;

static const int TEAM_TARGET_SCORE = 6;   // rounds a team needs to win the match
static const char* BOT_NAMES[] = {"Ghost", "Viper", "Hawk", "Raven", "Blitz", "Nova", "Echo", "Rook", "Shade", "Talon",
                                  "Zero", "Flint", "Onyx", "Jinx", "Bolt", "Saber", "Frost", "Drift", "Pike", "Ash",
                                  "Volt", "Kite", "Lynx", "Moss"};

void        Toast(const std::string& s);   // show s at the bottom of the screen for 3 seconds
Color       TeamColor(int team);          // blue/red, or each player's own colour in free-for-all
std::string TeamName(int team);            // "BLUE" or "RED" (in free-for-all, that player's name)
void        SpawnRound();                  // sets up the next round: its map, everyone at a spawn, the freeze time
void        BeginMatch(const std::vector<Fighter>& list, int perTeam, bool ffa, int numTeams);   // starts a match with these fighters (list[0] is you)
void        StartMatch(int perTeam, bool ffa);   // an offline match against bots (the lobby's duel pads)
void        GoToLobby();                   // back to the lobby, standing in the middle

#endif
