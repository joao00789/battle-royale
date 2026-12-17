#pragma once
#include <string>

namespace br {

// Perfil do jogador (lobby): nome, nivel, moedas/diamantes, estatisticas, arma escolhida e modo de jogo. Grava profile.txt.
struct Profile {
    std::string name = "B13 CORINGA";
    int xp = 0, coins = 0, diamonds = 0;
    int matches = 0, kills = 0, deaths = 0, headshots = 0;
    int loadout[2] = {1, 3};   // WeaponId das duas armas iniciais (padrao: Fuzil + AWM; -1 = nenhuma)
    int mode = 0;              // 0 BR ranqueado, 1 treino livre, 2 combate total, 3 online

    static constexpr int kModes = 4;
    static bool isOnline(int m) { return m == 3; }
    static const char* modeName(int m);
    static const char* modeSub(int m);
    static int modeBots(int m);

    int level() const { return 1 + xp / 100; }
    float levelProgress() const { return float(xp % 100) / 100.0f; }
    // eventos da partida: cada abate +10 xp/+10 moedas (+5 se cabeca), morrer conta uma morte, terminar a partida +25 xp/+25 moedas
    void onKill(bool head) { ++kills; if (head) ++headshots; xp += head ? 15 : 10; coins += head ? 15 : 10; }
    void onDeath() { ++deaths; }
    void onMatchEnd() { ++matches; xp += 25; coins += 25; }

    bool save() const;
    bool load();
};

}  // namespace br
