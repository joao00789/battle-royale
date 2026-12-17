#include "lobby/Profile.h"
#include <algorithm>
#include <cstdio>
#include "core/Assets.h"

namespace br {

const char* Profile::modeName(int m) { static const char* n[kModes] = {"BR RANQUEADO", "TREINO LIVRE", "COMBATE TOTAL", "ONLINE"}; return n[m % kModes]; }
const char* Profile::modeSub(int m) { static const char* n[kModes] = {"Mapa Aleatório", "3 bots · mais fácil", "10 bots · mais difícil", "Até 10 jogadores"}; return n[m % kModes]; }
int Profile::modeBots(int m) { static const int n[kModes] = {6, 3, 10, 0}; return n[m % kModes]; }

bool Profile::save() const {
    FILE* f = std::fopen(assets::writablePath("profile.txt").c_str(), "w");
    if (!f) return false;
    std::fprintf(f, "xp %d\ncoins %d\ndiamonds %d\nmatches %d\nkills %d\ndeaths %d\nheadshots %d\nloadout %d %d\nmode %d\n", xp, coins, diamonds, matches, kills, deaths, headshots, loadout[0], loadout[1], mode);
    std::fclose(f);
    return true;
}

bool Profile::load() {
    FILE* f = std::fopen(assets::writablePath("profile.txt").c_str(), "r");
    if (!f) return false;
    char key[24];
    while (std::fscanf(f, "%23s", key) == 1) {
        std::string k = key;
        int a = 0, b = 0;
        if (k == "xp") std::fscanf(f, "%d", &xp);
        else if (k == "coins") std::fscanf(f, "%d", &coins);
        else if (k == "diamonds") std::fscanf(f, "%d", &diamonds);
        else if (k == "matches") std::fscanf(f, "%d", &matches);
        else if (k == "kills") std::fscanf(f, "%d", &kills);
        else if (k == "deaths") std::fscanf(f, "%d", &deaths);
        else if (k == "headshots") std::fscanf(f, "%d", &headshots);
        else if (k == "loadout") { if (std::fscanf(f, "%d %d", &a, &b) == 2) { loadout[0] = std::min(std::max(a, -1), 3); loadout[1] = std::min(std::max(b, -1), 3); } }
        else if (k == "mode") { if (std::fscanf(f, "%d", &a) == 1) mode = std::min(std::max(a, 0), kModes - 1); }
        else break;
    }
    std::fclose(f);
    if (loadout[0] < 0) loadout[0] = 1;
    return true;
}

}  // namespace br
