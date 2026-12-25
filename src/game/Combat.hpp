// Shooting, knifing, damage and weapon timers.
#ifndef BB_GAME_COMBAT_HPP
#define BB_GAME_COMBAT_HPP

#include "../core/types.hpp"
#include "Fighter.hpp"

bool CanSee(const Fighter& a, const Fighter& b);
void Damage(int victim, int attacker, float dmg, bool head, const char* how);
void FireSniper(int id);
void KnifeAttack(int id, bool heavy);
void SwapWeapon(Fighter& character, int w);
void UpdateWeaponTimers(Fighter& character, float dt);

#endif
