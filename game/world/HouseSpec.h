#pragma once
#include <cmath>
#include <vector>
#include "math/Math.h"

namespace br {

// Dimensoes das casas (usadas pelo modelo, pela colisao, pelo piso e pelos pontos de loot).
// Origem do modelo: centro da casa, y = nivel do terreno aplainado. Porta aberta (sem folha) na face +z.
struct HouseSpec {
    float hw, hd;       // meio-largura (x) e meia-profundidade (z), medidas pela face externa das paredes
    float wallH;        // altura das paredes
    float doorW;        // largura do vao da porta
    float doorH;        // altura do vao
};

inline constexpr int kHouseVariants = 4;  // 0-2 retangulares, 3 = casa em L (teto plano, bloco no telhado)
inline constexpr HouseSpec kHouses[kHouseVariants] = {
    {5.8f, 4.8f, 3.2f, 1.8f, 2.5f},   // media   (11,6 x 9,6 m)
    {7.0f, 5.6f, 3.4f, 1.9f, 2.6f},   // grande  (14 x 11,2 m)
    {5.2f, 4.4f, 3.1f, 1.8f, 2.5f},   // pequena (10,4 x 8,8 m)
    {8.0f, 6.0f, 3.2f, 1.9f, 2.6f},   // 3 = L: caixa envolvente (inclui a escada externa); veja namespace lhouse
};
inline constexpr float kWallT = 0.28f;      // espessura das paredes
inline constexpr float kFloorTop = 0.05f;   // altura do piso interno acima do terreno aplainado

// pontos de loot (armas/equipamentos): posicoes locais (x,z) onde ha uma caixa/prateleira dentro da casa
inline void houseLootLocal(int variant, int i, float& lx, float& lz) {
    if (variant == 3) {  // casa em L: dois cantos da ala dos fundos e um na ala esquerda
        static const float p[3][2] = {{5.3f, -4.6f}, {-3.0f, -4.7f}, {-5.7f, 3.9f}};
        lx = p[i][0]; lz = p[i][1];
        return;
    }
    const HouseSpec& h = kHouses[variant];
    const float ix = h.hw - kWallT - 0.75f, iz = h.hd - kWallT - 0.75f;
    switch (i) {
        case 0: lx = -ix; lz = -iz; break;       // canto do fundo, esquerda
        case 1: lx = ix;  lz = -iz; break;       // canto do fundo, direita
        default: lx = -ix; lz = iz * 0.1f; break;  // parede esquerda, meio
    }
}
inline constexpr int kLootPerHouse = 3;

// ---------------------------------------------------------------------------------------------------------------------
// Casa em L. Origem = centro da caixa envolvente; a frente (portas) olha para +z.
//   ala A (fundos):  x em [-W, W],      z em [-D, kAz1]
//   ala B (esquerda): x em [-W, kBx1],  z em [kAz1, D]
// Duas portas abertas (sem folha) na face +z de cada ala e varias janelas. Modelo e colisao usam estes mesmos dados.
// ---------------------------------------------------------------------------------------------------------------------
namespace lhouse {
inline constexpr float W = 7.0f, D = 6.0f, kAz1 = -1.0f, kBx1 = -1.6f;
struct Opening { float c, hw, y0, y1; bool door; };
struct Run { bool alongX; float line, a0, a1, inward; std::vector<Opening> open; };
struct Box { float x0, z0, x1, z1, y0, y1; };
struct Geom { std::vector<Box> model, coll; };

inline const std::vector<Run>& runs() {
    static const std::vector<Run> r = {
        {true,  -D,   -W,   W,    +1, {{-3.5f, 0.65f, 1.0f, 2.3f, false}, {3.5f, 0.65f, 1.0f, 2.3f, false}}},   // fundos
        {false,  W,   -D,   kAz1, -1, {}},                                                                       // direita da ala A (escada externa)
        {true,  kAz1, kBx1, W,    -1, {{2.7f, 0.95f, 0.0f, 2.6f, true}, {5.6f, 0.65f, 1.0f, 2.3f, false}}},      // frente da ala A
        {false, kBx1, kAz1, D,    -1, {{3.0f, 0.65f, 1.0f, 2.3f, false}}},                                       // lado interno da ala B
        {true,  D,    -W,   kBx1, -1, {{-4.3f, 0.95f, 0.0f, 2.6f, true}}},                                       // frente da ala B
        {false, -W,   -D,   D,    +1, {{-3.2f, 0.65f, 1.0f, 2.3f, false}, {2.5f, 0.65f, 1.0f, 2.3f, false}}},    // esquerda
    };
    return r;
}
inline const Geom& geom() {
    static const Geom g = [] {
        Geom out;
        const float wallH = 3.2f, T = 0.28f;
        for (const Run& r : runs()) {
            auto emit = [&](std::vector<Box>& v, float a0, float a1, float y0, float y1) {
                if (a1 - a0 < 1e-3f || y1 - y0 < 1e-3f) return;
                float l0 = r.inward > 0 ? r.line : r.line - T, l1 = r.inward > 0 ? r.line + T : r.line;
                if (r.alongX) v.push_back({a0, l0, a1, l1, y0, y1}); else v.push_back({l0, a0, l1, a1, y0, y1});
            };
            float cur = r.a0, curC = r.a0;
            for (const Opening& o : r.open) {
                emit(out.model, cur, o.c - o.hw, 0.0f, wallH);          // trecho cheio ate a abertura
                emit(out.model, o.c - o.hw, o.c + o.hw, 0.0f, o.y0);    // peitoril (abaixo da janela)
                emit(out.model, o.c - o.hw, o.c + o.hw, o.y1, wallH);   // verga (acima)
                cur = o.c + o.hw;
                if (o.door) { emit(out.coll, curC, o.c - o.hw, 0.0f, wallH); curC = o.c + o.hw; }
            }
            emit(out.model, cur, r.a1, 0.0f, wallH);
            emit(out.coll, curC, r.a1, 0.0f, wallH);
        }
        return out;
    }();
    return g;
}
// ---- telhado andavel: laje plana a kRoofTop acima do piso do terreno aplainado, mureta, quartinho e escada externa ----
inline constexpr float kRoofTop = 3.42f;      // 3.2 (parede) + 0.22 (laje)
inline constexpr int kStairN = 12;
inline constexpr float kStairX1 = W + 1.4f, kStairZ0 = -0.2f, kStairRun = 0.42f, kStairLandEnd = -5.95f;
inline constexpr float kStairH = kRoofTop / float(kStairN);
inline constexpr float kGapZ0 = -5.9f, kGapZ1 = -4.85f;   // abertura da mureta (direita) onde a escada chega ao telhado
inline bool onRoof(float x, float z) {
    return (x > -W && x < W && z > -D && z < kAz1) || (x > -W && x < kBx1 && z >= kAz1 && z < D);
}
// altura (acima do piso da casa) do degrau em (x,z); 0 se nao ha escada. O ultimo degrau e o patamar.
inline float stairHeight(float x, float z) {
    if (x < W || x >= kStairX1 || z > kStairZ0 || z < kStairLandEnd) return 0.0f;
    int i = int(std::ceil((kStairZ0 - z) / kStairRun));
    if (i < 1) i = 1;
    if (i > kStairN) i = kStairN;
    return float(i) * kStairH;
}
// mureta (y relativo ao piso da casa): usada pelo modelo e pela colisao
inline const std::vector<Box>& parapet() {
    static const std::vector<Box> v = [] {
        std::vector<Box> out;
        const float T = 0.28f, y0 = kRoofTop, y1 = kRoofTop + 0.55f;
        for (size_t k = 0; k < runs().size(); ++k) {
            const Run& r = runs()[k];
            float l0 = r.inward > 0 ? r.line : r.line - T, l1 = r.inward > 0 ? r.line + T : r.line;
            auto add = [&](float a0, float a1) { if (a1 - a0 > 1e-3f) { if (r.alongX) out.push_back({a0, l0, a1, l1, y0, y1}); else out.push_back({l0, a0, l1, a1, y0, y1}); } };
            if (!r.alongX && r.line == W) { add(r.a0, kGapZ0); add(kGapZ1, r.a1); } else add(r.a0, r.a1);
        }
        return out;
    }();
    return v;
}
// quartinho sobre o telhado (paredes; a verga so existe no modelo). y relativo ao topo do telhado.
inline const std::vector<Box>& roomWalls() {
    static const std::vector<Box> v = {
        {1.0f, -5.3f, 5.0f, -5.05f, 0.0f, 2.6f}, {1.0f, -5.3f, 1.25f, -2.1f, 0.0f, 2.6f}, {4.75f, -5.3f, 5.0f, -2.1f, 0.0f, 2.6f},
        {1.0f, -2.35f, 2.5f, -2.1f, 0.0f, 2.6f}, {3.7f, -2.35f, 5.0f, -2.1f, 0.0f, 2.6f}};
    return v;
}
inline bool interior(float x, float z) {
    return (x > -W && x < W && z > -D && z < kAz1) || (x > -W && x < kBx1 && z >= kAz1 && z < D);
}
}  // namespace lhouse

// Piso utilizavel da casa (interior + faixa da porta). Usado para a altura do chao do jogador.
inline bool houseFloor(int v, float lx, float lz) {
    if (v == 3) {
        if (lhouse::interior(lx, lz)) return true;
        for (const lhouse::Run& r : lhouse::runs())
            for (const lhouse::Opening& o : r.open) {
                if (!o.door || !r.alongX) continue;
                float out = (lz - r.line) * (-r.inward);
                if (std::fabs(lx - o.c) < o.hw + 0.05f && out >= 0.0f && out < 1.0f) return true;
            }
        return false;
    }
    const HouseSpec& sp = kHouses[v];
    bool inside = std::fabs(lx) < sp.hw && std::fabs(lz) < sp.hd;
    bool door = std::fabs(lx) < sp.doorW * 0.5f + 0.05f && lz >= sp.hd && lz < sp.hd + 1.0f;
    return inside || door;
}
// Portas: ponto fora (0,8 m da porta), ponto dentro (1,8 m) e um ponto central de interior ("hub") - usados nos testes
inline int houseDoorCount(int v) { return v == 3 ? 2 : 1; }
inline void houseDoorPts(int v, int i, float& ox, float& oz, float& ix, float& iz) {
    if (v == 3) {
        const lhouse::Run& r = lhouse::runs()[i == 0 ? 2 : 4];
        float c = r.open[0].c;
        ox = c; oz = r.line + 0.8f; ix = c; iz = r.line - 1.8f;
        return;
    }
    ox = 0; oz = kHouses[v].hd + 0.8f; ix = 0; iz = kHouses[v].hd - 1.8f;
}
inline void houseHub(int v, float& x, float& z) { if (v == 3) { x = -4.3f; z = -2.8f; } else { x = 0; z = 0; } }

}  // namespace br
