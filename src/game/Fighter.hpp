// A fighter (you, a bot or another player) and how they move: running, jumping, sliding, crouching.
#ifndef BB_GAME_FIGHTER_HPP
#define BB_GAME_FIGHTER_HPP

#include "../core/types.hpp"
#include "../skins/Skins.hpp"

// Units are metres and seconds. RADIUS: how wide a fighter is for collision. JUMP_V: upward speed of a jump.
// EYE_*: eye height when standing, crouching and sliding. SLIDE_TIME: how long a slide lasts.
static const float RADIUS = 0.4f, GRAVITY = 20.f, JUMP_V = 7.2f, MOVE_SPEED = 7.5f;
static const float EYE_STAND = 1.6f, EYE_CROUCH = 1.2f, EYE_SLIDE = 0.85f, SLIDE_TIME = 0.85f;
// How fast a slide and a jump can turn toward where you're aiming (radians per second), and how fast
// you speed up in the air when you're slower than walking speed.
static const float SLIDE_TURN = 7.f, AIR_TURN = 4.5f, AIR_ACCEL = 9.f;
// The sniper: rounds per magazine, seconds between shots, seconds to reload, seconds to raise the scope.
static const int MAG_SIZE = 5;
static const float BOLT_TIME = 1.1f, RELOAD_TIME = 2.2f, SCOPE_TIME = 0.14f;

// Positions received over the network, oldest first. Other players are drawn a little in the past,
// blended between two of these, so they move smoothly even though packets arrive unevenly.
struct NetSample { float t = 0; Vector3 pos{}; float yaw = 0, pitch = 0; };
struct NetTrail {
    static const int CAP = 12;
    NetSample s[CAP];
    int n = 0;
    float playT = 0;  // the moment (on the sender's clock) we're showing right now
};

// Everything about one player in a match or the range: you, a bot, or someone online. They all live in game.f,
// and game.f[0] is always you. Timers ending in T or Cd count down to 0 (seconds).
struct Fighter {
    std::string   name;
    Vector3       pos{};
    Vector3       vel{};
    //            |
    float         yaw   = 0;   // where they look: turning left/right (radians)...
    float         pitch = 0;   // ...and up/down
    //            |
    int           team  = 0;   // 0 blue, 1 red (in free-for-all everyone has their own)
    //            |
    float         hp       = 100;
    bool          alive    = true;
    bool          isPlayer = false;   // a person (you, or someone online), not a bot
    bool          grounded = false;
    //            |
    // Weapons
    int           weapon     = W_SNIPER;   // the one in hand: W_SNIPER or W_KNIFE
    float         fireCd     = 0;          // until the next shot (working the bolt)
    float         knifeCd    = 0;          // until the next swing
    float         reloadT    = 0;
    float         scopeT     = 0;          // how far the scope is up, 0..1
    float         swapT      = 0;
    int           ammo       = MAG_SIZE;
    bool          wantScope  = false;      // holding the scope button
    float         swingT     = 0;
    float         recoilT    = 0;
    int           swingSide  = 1;          // which way the knife swings next: 1 or -1
    bool          heavySwing = false;
    int           kills      = 0;
    int           deaths     = 0;
    // Movement and animation
    float         eyeH        = EYE_STAND;
    float         landDip     = 0;   // the camera dip when you land
    float         walkPhase   = 0;
    bool          sliding     = false;
    bool          crouchHeld  = false;
    float         slideT      = 0;
    float         slideCd     = 0;
    float         slideSpeed  = 0;
    Vector3       slideDir{};
    float         deathT      = 0;   // time since dying (the fall animation)
    float         fallYaw     = 0;   // which way the body falls
    // Only bots use these
    int           target        = -1;   // the fighter it's after, or -1
    float         reactT        =  0;   // reaction time left before it fires at a new target
    float         strafeDir     =  1;
    float         strafeT       =  0;
    float         jumpT         =  0;
    float         stuckT        =  0;
    float         aimNoise      =  0;   // how far off its shots go (less with higher skill)
    float         crouchHoldT   = 0;
    Vector3       lastPos{};
    float         moveYawOffset = 0;
    float         avoidT = 0;
    // Only used in online matches
    int      remote = -1;  // host: connection id of the player controlling this fighter (-1 = you or a bot)
    NetTrail trail;        // recent positions from the network, for smooth movement (see net/Interp)
};

Vector3  Forward(float yaw, float pitch);    // the direction someone is looking (length 1)
Vector3  FlatForward(float yaw);             // the same, flattened onto the ground (for walking)
Vector3  FlatRight(float yaw);               // to their right, on the ground
Vector3  EyePos(const Fighter&  character);  // where the camera and their shots start
float    PoseLean(const Fighter& character); // how far the upper body leans (degrees, + = forward)
Vector3  HeadPos(const Fighter& character);  // the centre of the head, for headshots

// Moves a fighter one frame: walking toward wish (a flat direction, any length up to 1), jumping, crouching and
// sliding, gravity, and collision with walls and ramps (world/World).
void     MoveFighter(Fighter& f, Vector3 wish, bool jump, bool crouch, float dt);

#endif
