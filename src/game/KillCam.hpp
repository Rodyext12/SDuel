// Kill cam: when you're taken out, replay the last few seconds through the eyes of whoever got you.
//
// Every frame of a match, each copy of the game records what it shows of every player (where they are, where
// they look, their stance and weapon) for the last few seconds, plus every shot. Online that's the same thing
// you saw on screen, so no extra network messages are needed.
#ifndef BB_GAME_KILLCAM_HPP
#define BB_GAME_KILLCAM_HPP

#include "../core/types.hpp"
#include "Fighter.hpp"

void KillCamReset();                                              // a new round: forget the recording
void KillCamTick(float dt);                                       // every frame of a match: record, or play back
void KillCamShot(Vector3 a, Vector3 b, Color c);                  // a tracer, wherever it was fired
void KillCamOnDeath(int killer, int weapon, bool head);          // you were taken out (it starts after the death cam)
void KillCamOnKill(int victim, int weapon, bool head);           // you got a kill (replayed when the round ends, if you're alive)
void KillCamKill(int victim, int attacker);                       // anyone was killed (the host sends clips to guests)
void KillCamOwnAttack();                                          // you fired or swung (marks the real moment of your kills)

struct Rd;
void KillCamReceiveClip(Rd& r);                                   // the killer's recording of your death, over the network

bool KillCamActive();                                             // a replay is playing right now
void KillCamSkip();                                               // stop the replay (holding Q calls this)
float KillCamSkipProgress();                                      // how far through holding Q to skip, 0..1
int  KillCamKiller();                                             // whose eyes the replay is through
bool KillCamYours();                                              // the replay of your own kill (not of your death)
bool KillCamSlowMo();                                             // the moment of the shot, played slowly
float KillCamProgress();                                          // 0..1 through the replay

// While drawing the replay: put the recorded players (and shots) in place of the live ones, then put them back.
// The live state is untouched in between, apart from what drawing reads.
void KillCamApply();
void KillCamRestore();
Camera3D KillCamCamera(float baseFov);                            // the killer's eyes (zoomed when scoped)
float KillCamScope();                                             // how far the killer's scope is up, 0..1
const Fighter& KillCamKillerState();                              // the killer as recorded (for drawing their gun)

// The banner details
struct KillCamInfo { int killer = -1, victim = -1, weapon = 0; bool head = false; float distance = 0; };
const KillCamInfo& KillCamDetails();

#endif
