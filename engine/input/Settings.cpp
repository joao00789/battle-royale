#include "input/Settings.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include "core/Assets.h"

namespace br {

const char* GameSettings::sensName(int kind) {
    static const char* n[kSensCount] = {"Geral", "Ponto vermelho", "Mira 2x", "Mira 4x", "AWM", "Olhadinha"};
    return kind >= 0 && kind < kSensCount ? n[kind] : "";
}

bool GameSettings::save() const {
    FILE* f = std::fopen(assets::writablePath("settings.txt").c_str(), "w");
    if (!f) return false;
    for (int i = 0; i < kSensCount; ++i) std::fprintf(f, "sens %d %d\n", i, sens[i]);
    std::fprintf(f, "assist %d\n", aimAssist);
    std::fclose(f);
    return true;
}

bool GameSettings::load() {
    FILE* f = std::fopen(assets::writablePath("settings.txt").c_str(), "r");
    if (!f) return false;
    char key[16]; int a, b;
    while (std::fscanf(f, "%15s", key) == 1) {
        if (std::string(key) == "sens" && std::fscanf(f, "%d %d", &a, &b) == 2) { if (a >= 0 && a < kSensCount) sens[a] = std::min(std::max(b, 0), kMaxSens); }
        else if (std::string(key) == "assist" && std::fscanf(f, "%d", &a) == 1) aimAssist = std::min(std::max(a, 0), kMaxAssist);
        else break;
    }
    std::fclose(f);
    return true;
}

}  // namespace br
