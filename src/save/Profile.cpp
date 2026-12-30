// Your save file, and what you have equipped.

#include "Profile.hpp"

Profile profile;

static const char* SAVE_FILE = "boltandblade_save.txt";
// mira: keep this until everyone has opened the renamed game once, or someone loses their skins and cries.
static const char* OLD_SAVE_FILE = "sniperduels_save.txt";  // from before the game was renamed: read once so progress carries over

// --- Saving and loading ---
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
    f << "charms " << profile.charms.size();
    for (const Charm& c : profile.charms) f << " " << c.cat << " " << c.pattern;
    f << "\n";
    f << "defaultcharm " << profile.defaultCharm << "\n";
    for (size_t i = 0; i < profile.inv.size(); i++)
        if (profile.inv[i].charm >= 0) f << "skincharm " << i << " " << profile.inv[i].charm << "\n";
    f << "name " << (profile.name.empty() ? "Player" : profile.name) << "\n";
}

void LoadProfile() {
    std::ifstream f(SAVE_FILE);
    if (!f) f.open(OLD_SAVE_FILE);  // no save under the new name yet: pick up the old one (saving writes the new name)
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
        else if (tag == "charms") {
            size_t cn2 = 0;
            f >> cn2;
            for (size_t i = 0; i < cn2 && i < 5000; i++) {
                Charm c;
                if (!(f >> c.cat >> c.pattern)) break;
                if (c.cat >= 0 && c.cat < CHARMS_N) p.charms.push_back(c);
            }
        } else if (tag == "defaultcharm") f >> p.defaultCharm;
        else if (tag == "skincharm") {
            int s = -1, c = -1;
            f >> s >> c;
            if (s >= 0 && s < (int)p.inv.size()) p.inv[s].charm = c;
        }
        else if (tag == "name") { f >> p.name; break; }  // the name is always last
    }
    p.deadzone = Clamp(p.deadzone, 0.f, 0.4f);
    p.botSkill = Clamp(p.botSkill, 0.05f, 0.95f);
    if (p.difficulty < 0 || p.difficulty > 3) p.difficulty = 3;
    for (int w = 0; w < 2; w++)
        if (p.equipped[w] >= (int)p.inv.size()) p.equipped[w] = -1;
    // Charm links that don't point at a charm (or that sit on a knife) are dropped.
    const int nc = (int)p.charms.size();
    if (p.defaultCharm >= nc) p.defaultCharm = -1;
    for (Skin& s : p.inv)
        if (s.charm >= nc || CATALOG[s.cat].weapon != W_SNIPER) s.charm = -1;
    profile = p;
}

// --- Coach ---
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

// --- Equipped items ---
const Charm* EquippedCharm() {
    const Skin* rifle = EquippedSkin(W_SNIPER);
    const int c = rifle ? rifle->charm : profile.defaultCharm;
    return (c >= 0 && c < (int)profile.charms.size()) ? &profile.charms[c] : nullptr;
}

int CharmHolder(int charm) {
    if (charm < 0) return -2;
    if (profile.defaultCharm == charm) return -1;
    for (size_t i = 0; i < profile.inv.size(); i++)
        if (profile.inv[i].charm == charm) return (int)i;
    return -2;
}

void AttachCharm(int charm, int skin) {
    // Off whatever rifle had it before (a charm hangs on one rifle at a time).
    if (charm >= 0) {
        if (profile.defaultCharm == charm) profile.defaultCharm = -1;
        for (Skin& s : profile.inv)
            if (s.charm == charm) s.charm = -1;
    }
    if (skin < 0) profile.defaultCharm = charm;
    else if (skin < (int)profile.inv.size() && CATALOG[profile.inv[skin].cat].weapon == W_SNIPER) profile.inv[skin].charm = charm;
}

void RemoveSkin(int i) {
    if (i < 0 || i >= (int)profile.inv.size()) return;
    profile.inv.erase(profile.inv.begin() + i);   // its charm (if any) goes back to being loose
    for (int& e : profile.equipped) {
        if (e == i) e = -1;
        else if (e > i) e--;
    }
}

void RemoveCharm(int i) {
    if (i < 0 || i >= (int)profile.charms.size()) return;
    profile.charms.erase(profile.charms.begin() + i);
    auto fix = [i](int& c) { if (c == i) c = -1; else if (c > i) c--; };
    fix(profile.defaultCharm);
    for (Skin& s : profile.inv) fix(s.charm);
}

const Skin* EquippedSkin(int weapon) {
    const int i = profile.equipped[weapon];
    return (i >= 0 && i < (int)profile.inv.size()) ? &profile.inv[i] : nullptr;
}
