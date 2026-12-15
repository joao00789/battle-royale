#pragma once

namespace br {

// Sensibilidades (0 a 200, 100 = padrao), como no Free Fire: cada tipo de mira tem a sua.
enum SensKind { kSensGeneral = 0, kSensRedDot, kSens2x, kSens4x, kSensAwm, kSensPeek, kSensCount };

// Ajustes do jogador, gravados em settings.txt na pasta gravavel do aparelho.
struct GameSettings {
    static constexpr int kMaxSens = 200;
    static constexpr int kMaxAssist = 100;
    int sens[kSensCount] = {100, 100, 90, 80, 70, 100};
    int aimAssist = 70;   // 0 = desligada, 100 = puxao maximo

    void reset() { *this = GameSettings(); }
    float sensFactor(int kind) const { return float(sens[kind]) / 100.0f; }
    bool save() const;
    bool load();
    static const char* sensName(int kind);
};

}  // namespace br
