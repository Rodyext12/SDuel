// Shooting, knifing, damage and weapon timers.
#ifndef SD_GAME_COMBAT_HPP
#define SD_GAME_COMBAT_HPP

#include "core/types.hpp"
#include "game/Fighter.hpp"

bool CanSee(const Fighter& a, const Fighter& b);
void Damage(int victim, int attacker, float dmg, bool head, const char* how);
void FireSniper(int id);
void KnifeAttack(int id, bool heavy);
void SwapWeapon(Fighter& p, int w);
void UpdateWeaponTimers(Fighter& p, float dt);

#endif
