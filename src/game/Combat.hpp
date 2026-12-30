// Shooting, knifing, damage and weapon timers.
#ifndef BB_GAME_COMBAT_HPP
#define BB_GAME_COMBAT_HPP

#include "../core/types.hpp"
#include "Fighter.hpp"

bool CanSee(const Fighter& a, const Fighter& b);   // a has a clear line from its eyes to b's chest (no walls, within 90 m)

// Hurts game.f[victim]; a kill updates the score, the kill feed and the kill cam. how is the feed label:
// "SNIPER", "KNIFE" or "BACKSTAB". In an online match a guest only reports the hit, and the host decides.
void Damage(int victim, int attacker, float dmg, bool head, const char* how);

void FireSniper(int id);               // fighter id fires (if the bolt, reload and swap timers allow it)
void KnifeAttack(int id, bool heavy);  // fighter id swings the knife; heavy = the slower, harder swing
void SwapWeapon(Fighter& character, int w);            // switch to W_SNIPER or W_KNIFE (starts the swap animation)
void UpdateWeaponTimers(Fighter& character, float dt);  // counts down cooldowns, reload, scope and swing animations

#endif
