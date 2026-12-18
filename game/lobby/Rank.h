#pragma once
#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>

namespace br {

// Sistema de patente do RUFIRE (nomes genericos proprios). Pontos por partida ranqueada;
// temporada de 60 dias: ao virar, pontos caem pela metade e recompensas da trilha resetam.
struct RankTier { const char* name; int points; float r, g, b; };
inline constexpr RankTier kRankTiers[] = {
    {"Bronze", 0, 0.72f, 0.45f, 0.25f}, {"Prata", 120, 0.75f, 0.78f, 0.85f}, {"Ouro", 320, 1.0f, 0.78f, 0.15f},
    {"Platina", 650, 0.35f, 0.85f, 0.80f}, {"Diamante", 1100, 0.45f, 0.65f, 1.0f}, {"Mestre", 1700, 0.85f, 0.30f, 0.95f},
    {"Elite", 2500, 1.0f, 0.35f, 0.25f},
};
inline constexpr int kRankTierCount = 7;
// trilha de recompensas da temporada: pontos necessarios -> moedas (resgate manual na pagina de patente)
inline constexpr int kRankRewardPoints[] = {100, 300, 600, 1000, 1600, 2400};
inline constexpr int kRankRewardCoins[] = {50, 100, 180, 300, 500, 800};
inline constexpr int kRankRewardCount = 6;

inline int rankTier(int points) {
    int t = 0;
    for (int i = 0; i < kRankTierCount; ++i) if (points >= kRankTiers[i].points) t = i;
    return t;
}
inline int rankStars(int points) {   // 0..4 estrelas dentro da patente (Elite: estrelas por pontos extras)
    int t = rankTier(points);
    int lo = kRankTiers[t].points;
    int hi = t + 1 < kRankTierCount ? kRankTiers[t + 1].points : lo + 800;
    float f = float(points - lo) / float(std::max(1, hi - lo));
    return std::min(4, int(f * 5.0f));
}
inline float rankProgress(int points) {   // 0..1 ate a proxima patente
    int t = rankTier(points);
    if (t + 1 >= kRankTierCount) return 1.0f;
    int lo = kRankTiers[t].points, hi = kRankTiers[t + 1].points;
    return std::min(1.0f, std::max(0.0f, float(points - lo) / float(hi - lo)));
}
inline std::string rankLabel(int points) {
    int t = rankTier(points);
    std::string s = kRankTiers[t].name;
    int stars = rankStars(points);
    if (stars > 0) s += " " + std::to_string(stars) + "*";
    return s;
}
inline int currentSeason() {   // temporadas de 60 dias desde 2026-01-01
    std::time_t now = std::time(nullptr);
    long long days = (long long)now / 86400LL;
    long long base = 20454LL;   // 2026-01-01 em dias desde epoch
    long long s = (days - base) / 60;
    return int(s < 0 ? 1 : s + 1);
}
// Pontos de uma partida BR: colocacao + abates. Vitoria = bonus grande; cair cedo perde pouco (nunca negativo no total).
inline int brMatchPoints(int placement, int totalPlayers, int kills) {
    int place = 0;
    if (placement == 1) place = 60;
    else if (placement <= 3) place = 42;
    else if (placement <= 5) place = 30;
    else if (placement <= 10) place = 18;
    else if (placement <= std::max(11, totalPlayers / 2)) place = 8;
    else place = 2;
    return place + kills * 6;
}
// Pontos de uma partida CS (mata-mata ranqueado): abates mandam, vitoria da sala da bonus.
inline int csMatchPoints(int kills, bool won) { return kills * 8 + (won ? 40 : 6); }

}  // namespace br
