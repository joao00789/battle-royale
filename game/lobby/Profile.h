#pragma once
#include <string>
#include <vector>
#include "lobby/Rank.h"

namespace br {

// Perfil/conta do jogador. Conta CONVIDADA: o ID oficial e gerado no Supabase (banco de dados)
// pela camada em lobby/Account.*; sem Supabase configurado, usa ID local TEMPORARIO marcado.
// Login com Google (Supabase Auth) vincula a conta convidada sem perder progresso.
// Persiste em profile.txt (chave valor por linha; compativel com o formato antigo).
struct Profile {
    std::string name = "Jogador RUFIRE";
    std::string phrase = "Sem medo, so mira.";   // frase do perfil (editavel)
    std::string guestId;                          // ID da conta (Supabase) ou "local-..." temporario
    int accountKind = 0;                          // 0 local temporario, 1 convidado Supabase, 2 vinculado ao Google
    std::string googleEmail;                      // preenchido apos vincular o Google
    int xp = 0, coins = 0, diamonds = 0;
    int matches = 0, kills = 0, deaths = 0, headshots = 0, wins = 0, top10 = 0;
    int credibility = 100;                        // 0..100; cai com punicao do anti-cheat (servidor manda)
    int brPoints = 0, csPoints = 0;               // pontos de patente BR / CS da temporada
    int season = 0;                               // temporada dos pontos acima
    int claimedBr = 0, claimedCs = 0;             // mascara de recompensas da trilha ja resgatadas
    int wishlist = 0;                             // mascara da lista de desejos
    int loadout[2] = {1, 3};
    int mode = 0;   // 0 BR ranqueado, 1 treino, 2 combate total, 3 ONLINE (BR), 4 CS ranqueado (online)
    std::vector<std::string> history;             // ultimas partidas (texto curto), max 10

    static constexpr int kModes = 5;
    static bool isOnline(int m) { return m == 3 || m == 4; }
    static bool isRanked(int m) { return m == 0 || m == 3 || m == 4; }
    static bool isCs(int m) { return m == 4; }
    static const char* modeName(int m);
    static const char* modeSub(int m);
    static int modeBots(int m);

    int level() const { return 1 + xp / 100; }
    float levelProgress() const { return float(xp % 100) / 100.0f; }
    void onKill(bool head) { ++kills; if (head) ++headshots; xp += head ? 15 : 10; coins += head ? 15 : 10; }
    void onDeath() { ++deaths; }
    void onMatchEnd() { ++matches; xp += 25; coins += 25; }
    // aplica pontos de patente e devolve o ganho; registra no historico
    int awardRank(bool cs, int points, const std::string& line);
    void pushHistory(const std::string& line);
    void checkSeason();   // virou a temporada: pontos pela metade, trilha reseta

    bool save() const;
    bool load();
};

}  // namespace br
