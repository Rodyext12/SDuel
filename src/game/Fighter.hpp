// A fighter (you, a bot or another player) and how they move: running, jumping, sliding, crouching.
#ifndef BB_GAME_FIGHTER_HPP
#define BB_GAME_FIGHTER_HPP

#include "../core/types.hpp"
#include "../skins/Skins.hpp"

static const float RADIUS = 0.4f, GRAVITY = 20.f, JUMP_V = 7.2f, MOVE_SPEED = 7.5f;
static const float EYE_STAND = 1.6f, EYE_CROUCH = 1.2f, EYE_SLIDE = 0.85f, SLIDE_TIME = 0.85f;
// How fast a slide and a jump can turn toward where you're aiming (radians per second), and how fast
// you speed up in the air when you're slower than walking speed.
static const float SLIDE_TURN = 7.f, AIR_TURN = 4.5f, AIR_ACCEL = 9.f;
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

struct Fighter {
    std::string   name;
    Vector3       pos{};
    Vector3       vel{};
    //            |
    float         yaw   = 0;
    float         pitch = 0;
    //            |
    int           team  = 0;
    //            |
    float         hp       = 100;
    bool          alive    = true;
    bool          isPlayer = false;
    bool          grounded = false;
    //            |
    int           weapon     = W_SNIPER;
    float         fireCd     = 0;
    float         knifeCd    = 0;
    float         reloadT    = 0;
    float         scopeT     = 0;
    float         swapT      = 0;
    int           ammo       = MAG_SIZE;
    bool          wantScope  = false;
    float         swingT     = 0;
    float         recoilT    = 0;
    int           swingSide  = 1;
    bool          heavySwing = false;
    int           kills      = 0;
    int           deaths     = 0;
    // Movement and animation
    float         eyeH        = EYE_STAND;
    float         landDip     = 0;
    float         walkPhase   = 0;
    bool          sliding     = false;
    bool          crouchHeld  = false;
    float         slideT      = 0;
    float         slideCd     = 0;
    float         slideSpeed  = 0;
    Vector3       slideDir{};
    float         deathT      = 0;
    float         fallYaw     = 0;
    // Only bots use these
    int           target        = -1;
    float         reactT        =  0;
    float         strafeDir     =  1;
    float         strafeT       =  0;
    float         jumpT         =  0;
    float         stuckT        =  0;
    float         aimNoise      =  0;
    float         crouchHoldT   = 0;
    Vector3       lastPos{};
    float         moveYawOffset = 0;
    float         avoidT = 0;
    // Only used in online matches
    int      remote = -1;  // host: connection id of the player controlling this fighter (-1 = you or a bot)
    NetTrail trail;        // recent positions from the network, for smooth movement (see net/Interp)
};

Vector3  Forward(float yaw, float pitch);
Vector3  FlatForward(float yaw);
Vector3  FlatRight(float yaw);
Vector3  EyePos(const Fighter&  character);
float    PoseLean(const Fighter& character);
Vector3  HeadPos(const Fighter& character);
void     MoveFighter(Fighter& f, Vector3 wish, bool jump, bool crouch, float dt);

#endif
