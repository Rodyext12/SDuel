#include "Profile.hpp"

Profile profile;

static const char* SAVE_FILE = "sniperduels_save.txt";

void SaveProfile() {
    std::ofstream f(SAVE_FILE);
    f << profile.coins << " " << profile.equipped[0] << " " << profile.equipped[1] << " " << profile.sens << " "
      << profile.difficulty << " " << profile.wins << " " << profile.losses << "\n" << profile.inv.size() << "\n";
    for (auto& s : profile.inv) f << s.cat << " " << s.pattern << " " << s.wear << "\n";
    f << "coach " << profile.coachMatches << " " << profile.sensSamples.size() << "\n";
    for (const float v : profile.sensSamples) f << v << " ";
    f << "\n";
    f << "adapt " << profile.botSkill << "\n";
    f << "deadzone " << profile.deadzone << "\n";
    f << "name " << (profile.name.empty() ? "Player" : profile.name) << "\n";
}

void LoadProfile() {
    std::ifstream f(SAVE_FILE);
    if (!f) return;
    Profile p; size_t n = 0;
    if (!(f >> p.coins >> p.equipped[0] >> p.equipped[1] >> p.sens >> p.difficulty >> p.wins >> p.losses >> n)) return;
    for (size_t i = 0; i < n; i++) {
        Skin s;
        if (!(f >> s.cat >> s.pattern >> s.wear)) break;
        if (s.cat >= 0 && s.cat < CATALOG_N) p.inv.push_back(s);
    }
    std::string tag;
    size_t cn = 0;
    if (f >> tag && tag == "coach" && f >> p.coachMatches >> cn)
        for (size_t i = 0; i < cn && i < 1000; i++) {
            float v;
            if (!(f >> v)) break;
            p.sensSamples.push_back(v);
        }
    if (f >> tag && tag == "adapt") f >> p.botSkill;
    // Settings added later are optional "tag value" lines, so older save files still load.
    while (f >> tag) {
        if (tag == "deadzone") f >> p.deadzone;
        else if (tag == "name") { f >> p.name; break; }  // the name is always last
    }
    p.deadzone = Clamp(p.deadzone, 0.f, 0.4f);
    p.botSkill = Clamp(p.botSkill, 0.05f, 0.95f);
    if (p.difficulty < 0 || p.difficulty > 3) p.difficulty = 3;
    for (int w = 0; w < 2; w++)
        if (p.equipped[w] >= (int)p.inv.size()) p.equipped[w] = -1;
    profile = p;
}

// Turns the recent flick samples into one recommended sensitivity (or says there is not enough data yet).
bool CoachResult(float& rec) {
    if (profile.coachMatches < COACH_MATCHES || profile.sensSamples.size() < 15) return false;
    const size_t n = std::min<size_t>(profile.sensSamples.size(), 200);
    std::vector<float> v(profile.sensSamples.end() - n, profile.sensSamples.end());
    std::sort(v.begin(), v.end());
    float sum = 0;  // average of the middle half, so a few odd flicks can't skew it
    for (size_t i = n / 4; i < n - n / 4; i++) sum += v[i];
    const float mid = sum / float(n - 2 * (n / 4));
    rec = Clamp(mid, std::max(0.0005f, profile.sens * 0.5f), std::min(0.01f, profile.sens * 2.f));
    return true;
}

const Skin* EquippedSkin(int weapon) {
    const int i = profile.equipped[weapon];
    return (i >= 0 && i < (int)profile.inv.size()) ? &profile.inv[i] : nullptr;
}
