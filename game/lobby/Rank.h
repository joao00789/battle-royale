#pragma once
#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>

namespace br {

// Sistema de patente do RUFIRE (patentes oficiais do Joao, icones em assets/rank/).
// Recruta -> Soberano tem divisoes I..V (5 niveis cada). Imortal e a patente maxima:
// sem divisao, os pontos so acumulam. Pontos por partida ranqueada; temporada de
// 60 dias: ao virar, pontos caem pela metade e recompensas da trilha resetam.
// Os limites das 7 primeiras patentes sao os mesmos da tabela antiga
// (Bronze..Elite), entao ninguem perde pontos nem progresso na troca.
struct RankTier { const char* name; const char* icon; int points; float r, g, b; };
inline constexpr RankTier kRankTiers[] = {
    {"Recruta",    "rank/recruta.png",    0,    0.85f, 0.50f, 0.28f},
    {"Combatente", "rank/combatente.png", 120,  0.78f, 0.82f, 0.90f},
    {"Veterano",   "rank/veterano.png",   320,  1.00f, 0.78f, 0.15f},
    {"Elite",      "rank/elite.png",      650,  0.30f, 0.60f, 1.00f},
    {"Mestre",     "rank/mestre.png",     1100, 0.20f, 0.80f, 1.00f},
    {"Lendário",   "rank/lendario.png",   1700, 0.95f, 0.22f, 0.25f},
    {"Soberano",   "rank/soberano.png",   2500, 1.00f, 0.72f, 0.20f},
    {"Imortal",    "rank/imortal.png",    3600, 1.00f, 0.55f, 0.12f},
};
inline constexpr int kRankTierCount = 8;
inline constexpr int kRankDivisions = 5;   // I..V em todas, menos Imortal
// trilha de recompensas da temporada: pontos necessarios -> moedas (resgate manual na pagina de patente)
inline constexpr int kRankRewardPoints[] = {100, 300, 600, 1000, 1600, 2400};
inline constexpr int kRankRewardCoins[] = {50, 100, 180, 300, 500, 800};
inline constexpr int kRankRewardCount = 6;

inline int rankTier(int points) {
    int t = 0;
    for (int i = 0; i < kRankTierCount; ++i) if (points >= kRankTiers[i].points) t = i;
    return t;
}
inline bool rankIsMax(int points) { return rankTier(points) + 1 >= kRankTierCount; }
// divisao 1..5 (I..V) dentro da patente; Imortal devolve 0 (sem divisao)
inline int rankDivision(int points) {
    int t = rankTier(points);
    if (t + 1 >= kRankTierCount) return 0;
    int lo = kRankTiers[t].points, hi = kRankTiers[t + 1].points;
    float f = float(points - lo) / float(std::max(1, hi - lo));
    return std::min(kRankDivisions, 1 + int(f * float(kRankDivisions)));
}
inline const char* rankDivisionRoman(int division) {
    static const char* r[] = {"", "I", "II", "III", "IV", "V"};
    return r[std::min(5, std::max(0, division))];
}
// pontos do proximo degrau (proxima divisao ou proxima patente); -1 no Imortal
inline int rankNextPoints(int points) {
    int t = rankTier(points);
    if (t + 1 >= kRankTierCount) return -1;
    int lo = kRankTiers[t].points, hi = kRankTiers[t + 1].points;
    int d = rankDivision(points);
    if (d >= kRankDivisions) return hi;
    return lo + (hi - lo) * d / kRankDivisions;
}
inline std::string rankNextLabel(int points) {   // nome do proximo degrau ("" no Imortal)
    int t = rankTier(points);
    if (t + 1 >= kRankTierCount) return "";
    int d = rankDivision(points);
    if (d >= kRankDivisions)   // proxima patente (Imortal nao tem divisao)
        return std::string(kRankTiers[t + 1].name) + (t + 2 >= kRankTierCount ? "" : " I");
    return std::string(kRankTiers[t].name) + " " + rankDivisionRoman(d + 1);
}
inline float rankProgress(int points) {   // 0..1 ate o proximo degrau (divisao/patente)
    int next = rankNextPoints(points);
    if (next < 0) return 1.0f;
    int t = rankTier(points);
    int lo = kRankTiers[t].points, hi = kRankTiers[t + 1].points;
    int d = rankDivision(points);
    int start = d <= 1 ? lo : lo + (hi - lo) * (d - 1) / kRankDivisions;
    return std::min(1.0f, std::max(0.0f, float(points - start) / float(std::max(1, next - start))));
}
inline std::string rankLabel(int points) {   // ex.: "Veterano III"; Imortal sem divisao
    int t = rankTier(points);
    std::string s = kRankTiers[t].name;
    int d = rankDivision(points);
    if (d > 0) s += " " + std::string(rankDivisionRoman(d));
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
