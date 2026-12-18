#include "lobby/Profile.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "core/Assets.h"

namespace br {

const char* Profile::modeName(int m) { static const char* n[kModes] = {"BR RANQUEADO", "TREINO LIVRE", "COMBATE TOTAL", "ONLINE", "CS RANQUEADO"}; return n[((m % kModes) + kModes) % kModes]; }
const char* Profile::modeSub(int m) { static const char* n[kModes] = {"Zona segura · patente", "3 bots · mais fácil", "10 bots · mais difícil", "BR online · patente", "Mata-mata online · patente"}; return n[((m % kModes) + kModes) % kModes]; }
int Profile::modeBots(int m) { static const int n[kModes] = {9, 3, 10, 0, 0}; return n[((m % kModes) + kModes) % kModes]; }

void Profile::pushHistory(const std::string& line) {
    history.insert(history.begin(), line);
    if (history.size() > 10) history.resize(10);
}
int Profile::awardRank(bool cs, int points, const std::string& line) {
    checkSeason();
    if (cs) csPoints = std::max(0, csPoints + points); else brPoints = std::max(0, brPoints + points);
    if (!line.empty()) pushHistory(line);
    return points;
}
void Profile::checkSeason() {
    int s = currentSeason();
    if (season == 0) { season = s; return; }
    if (s != season) {   // nova temporada: soft reset
        brPoints /= 2; csPoints /= 2; claimedBr = 0; claimedCs = 0; season = s;
    }
}

bool Profile::save() const {
    FILE* f = std::fopen(assets::writablePath("profile.txt").c_str(), "w");
    if (!f) return false;
    std::fprintf(f, "name %s\nphrase %s\nguestid %s\naccountkind %d\ngoogleemail %s\n", name.c_str(), phrase.c_str(),
                 guestId.c_str(), accountKind, googleEmail.c_str());
    std::fprintf(f, "xp %d\ncoins %d\ndiamonds %d\nmatches %d\nkills %d\ndeaths %d\nheadshots %d\nwins %d\ntop10 %d\ncredibility %d\n",
                 xp, coins, diamonds, matches, kills, deaths, headshots, wins, top10, credibility);
    std::fprintf(f, "brpoints %d\ncspoints %d\nseason %d\nclaimedbr %d\nclaimedcs %d\nwishlist %d\nloadout %d %d\nmode %d\n",
                 brPoints, csPoints, season, claimedBr, claimedCs, wishlist, loadout[0], loadout[1], mode);
    for (const std::string& h : history) std::fprintf(f, "history %s\n", h.c_str());
    std::fclose(f);
    return true;
}

bool Profile::load() {
    FILE* f = std::fopen(assets::writablePath("profile.txt").c_str(), "r");
    if (!f) { checkSeason(); return false; }
    char buf[512];
    while (std::fgets(buf, sizeof buf, f)) {
        std::string line = buf;
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
        size_t sp = line.find(' ');
        if (sp == std::string::npos) continue;
        std::string k = line.substr(0, sp), v = line.substr(sp + 1);
        auto num = [&]() { return std::atoi(v.c_str()); };
        if (k == "name") name = v.substr(0, 24);
        else if (k == "phrase") phrase = v.substr(0, 48);
        else if (k == "guestid") guestId = v.substr(0, 64);
        else if (k == "accountkind") accountKind = std::min(2, std::max(0, num()));
        else if (k == "googleemail") googleEmail = v.substr(0, 64);
        else if (k == "xp") xp = std::max(0, num());
        else if (k == "coins") coins = std::max(0, num());
        else if (k == "diamonds") diamonds = std::max(0, num());
        else if (k == "matches") matches = std::max(0, num());
        else if (k == "kills") kills = std::max(0, num());
        else if (k == "deaths") deaths = std::max(0, num());
        else if (k == "headshots") headshots = std::max(0, num());
        else if (k == "wins") wins = std::max(0, num());
        else if (k == "top10") top10 = std::max(0, num());
        else if (k == "credibility") credibility = std::min(100, std::max(0, num()));
        else if (k == "brpoints") brPoints = std::max(0, num());
        else if (k == "cspoints") csPoints = std::max(0, num());
        else if (k == "season") season = std::max(0, num());
        else if (k == "claimedbr") claimedBr = num();
        else if (k == "claimedcs") claimedCs = num();
        else if (k == "wishlist") wishlist = num();
        else if (k == "loadout") { int a = 1, b = -1; if (std::sscanf(v.c_str(), "%d %d", &a, &b) == 2) { loadout[0] = std::min(std::max(a, -1), 3); loadout[1] = std::min(std::max(b, -1), 3); } }
        else if (k == "mode") mode = std::min(std::max(num(), 0), kModes - 1);
        else if (k == "history") { if (history.size() < 10) history.push_back(v.substr(0, 90)); }
    }
    std::fclose(f);
    if (loadout[0] < 0) loadout[0] = 1;
    if (name.empty()) name = "Jogador RUFIRE";
    checkSeason();
    return true;
}

}  // namespace br
