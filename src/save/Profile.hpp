// Your save file: coins, skins, settings, and the data the sensitivity coach collects.
#ifndef SD_SAVE_PROFILE_HPP
#define SD_SAVE_PROFILE_HPP

#include "../core/types.hpp"
#include "../skins/Skins.hpp"

struct Profile {
    int coins = 300;
    std::vector<Skin> inv;
    int equipped[2] = {-1, -1};
    float sens = 0.0025f;
    float deadzone = 0.15f;  // controller sticks: movement smaller than this is ignored (stick drift)
    int difficulty = 3;  // 0 easy, 1 normal, 2 hard, 3 adaptive
    float botSkill = 0.45f;  // adaptive bot skill, 0..1
    std::string name = "Player";
    int wins = 0, losses = 0;
    // Sensitivity coach: each sample is the sensitivity that would have landed one flick exactly on target.
    std::vector<float> sensSamples;
    int coachMatches = 0;
};

extern Profile profile;

static const int COACH_MATCHES = 3, COACH_MIN_FLICKS = 5;

void        SaveProfile();
void        LoadProfile();
bool        CoachResult(float& rec);
const Skin* EquippedSkin(int weapon);

#endif
