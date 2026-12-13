// Testes logicos headless (sem GL): usam o World e o Player reais do jogo.
#include <cmath>
#include <cstdio>
#include <vector>
#include "player/Player.h"
#include "world/World.h"
#include "world/HouseSpec.h"
using namespace br;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf("  FALHA: "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

int main() {
    World w; w.generate(20261212u);
    std::printf("props=%zu circulos=%zu caixas=%zu casas=%zu loot=%zu\n", w.props().size(), w.circles().size(), w.boxes().size(), w.houses().size(), w.lootSpots().size());
    int cnt[kCategoryCount] = {0};
    for (auto& p : w.props()) cnt[p.category]++;
    const char* names[] = {"arvore","palmeira","pedra","arbusto","casa","grama","flor","samambaia","cogumelo","tora","grama alta","cobertura","tropical","junco"};
    for (int c = 0; c < kCategoryCount; ++c) std::printf("  %-11s %d\n", names[c], cnt[c]);

    // 1) objetos flutuando/enterrados: base do objeto deve estar proxima do terreno
    int bad = 0, checked = 0;
    for (auto& p : w.props()) {
        if (p.category == kHouse || (p.category == kReed && p.variant == 1)) continue;  // vitoria-regia flutua na agua de proposito
        float h = w.terrainHeight(p.pos.x, p.pos.z);
        ++checked;
        if (p.pos.y > h + 0.35f || p.pos.y < h - 1.2f) ++bad;
    }
    std::printf("[1] flutuando/enterrado: %d de %d\n", bad, checked);
    CHECK(bad == 0, "objetos fora do terreno: %d", bad);

    // 2) arvores/pedras dentro de casas
    int inside = 0;
    for (auto& h : w.houses()) for (auto& p : w.props()) {
        if (p.category != kTree && p.category != kRock && p.category != kBush && p.category != kLog) continue;
        { float dx = p.pos.x - h.x, dz = p.pos.z - h.z, c = std::cos(h.yaw), sn = std::sin(h.yaw);
          float lx = c * dx - sn * dz, lz = sn * dx + c * dz;  // local (mesma convencao dos colisores)
          bool in = h.variant == 3 ? lhouse::interior(lx, lz) : (std::fabs(lx) < kHouses[h.variant].hw + 0.4f && std::fabs(lz) < kHouses[h.variant].hd + 0.4f);
          if (in) ++inside; }
    }
    std::printf("[2] arvores/pedras/arbustos dentro da planta das casas: %d\n", inside);
    CHECK(inside == 0, "objetos dentro de casas: %d", inside);

    // 3) entrar pela porta: andar de fora ate o loot, sem sair da malha de colisao
    int entered = 0, total = 0;
    for (auto& ls : w.lootSpots()) {
        const HouseInfo& h = w.houses()[ls.house];
        Vec3 f(std::sin(h.yaw), 0, std::cos(h.yaw));
        Player pl; Vec3 start(h.x + f.x * 6.0f, 0, h.z + f.z * 6.0f);
        start.y = w.groundHeight(start.x, start.z);
        pl.reset(start);
        ++total;
        // caminho: fora da porta -> dentro -> centro de interior (hub) -> loot; tenta cada porta da casa
        auto toWorld = [&](float lx, float lz) { return Vec3(h.x + std::cos(h.yaw) * lx + std::sin(h.yaw) * lz, 0, h.z - std::sin(h.yaw) * lx + std::cos(h.yaw) * lz); };
        float bestDist = 1e9f; Vec3 bestPos;
        for (int di = 0; di < houseDoorCount(h.variant); ++di) {
            float ox, oz, ix, iz, hx, hz; houseDoorPts(h.variant, di, ox, oz, ix, iz); houseHub(h.variant, hx, hz);
            Player p2; Vec3 st = toWorld(ox, oz + 0.3f); st.y = w.groundHeight(st.x, st.z); p2.reset(st);
            Vec3 wp[4] = {toWorld(ox, oz), toWorld(ix, iz), toWorld(hx, hz), ls.pos};
            for (int k = 0; k < 4; ++k)
                for (int i = 0; i < 600; ++i) {
                    Vec3 d = wp[k] - p2.pos; d.y = 0;
                    if (length(d) < 0.5f) break;
                    d = normalize(d);
                    p2.update(1.0f / 60.0f, d.x, -d.z, 0.0f, false, false, w);
                }
            float dd = std::hypot(p2.pos.x - ls.pos.x, p2.pos.z - ls.pos.z);
            if (dd < bestDist) { bestDist = dd; bestPos = p2.pos; }
        }
        pl.pos = bestPos;
        float dist = std::hypot(pl.pos.x - ls.pos.x, pl.pos.z - ls.pos.z);
        if (dist < 1.3f) ++entered; else std::printf("  loot inacessivel: casa %d variante %d dist %.2f pos(%.1f,%.1f) h.y=%.2f\n", ls.house, h.variant, dist, pl.pos.x, pl.pos.z, h.y);  // o loot fica numa caixa (raio 0.38 + jogador 0.35)
    }
    std::printf("[3] jogador chegou ao loot (dentro da casa): %d de %d\n", entered, total);
    CHECK(entered >= total * 9 / 10, "poucos spots de loot alcancaveis");

    // 4) paredes bloqueiam: andar direto para dentro pela parede de tras
    int blocked = 0, tot2 = 0;
    for (auto& h : w.houses()) {
        Vec3 f(std::sin(h.yaw), 0, std::cos(h.yaw));
        Player pl; Vec3 start(h.x - f.x * 7.0f, 0, h.z - f.z * 7.0f);
        start.y = w.groundHeight(start.x, start.z); pl.reset(start); ++tot2;
        for (int i = 0; i < 300; ++i) { Vec3 d = normalize(Vec3(h.x - pl.pos.x, 0, h.z - pl.pos.z)); pl.update(1/60.f, d.x, -d.z, 0, false, true, w); }
        float lx = (pl.pos.x - h.x) * f.x + (pl.pos.z - h.z) * f.z;
        if (lx < -1.0f) ++blocked;   // ficou do lado de tras
    }
    std::printf("[4] paredes de tras bloqueiam o jogador: %d de %d\n", blocked, tot2);
    CHECK(blocked == tot2, "jogador atravessou parede");

    // 5) pedras: jogador nao entra na malha (colisor)
    int rockHit = 0, rockTot = 0;
    for (auto& p : w.props()) {
        if (p.category != kRock || p.variant == 4) continue;  // variante 4 = pedrinhas atravessaveis (sem colisor)
        if (rockTot >= 400) break;
        ++rockTot;
        Player pl; Vec3 start(p.pos.x + 7.0f, 0, p.pos.z); start.y = w.groundHeight(start.x, start.z); pl.reset(start);
        for (int i = 0; i < 240; ++i) { Vec3 d = normalize(Vec3(p.pos.x - pl.pos.x, 0, p.pos.z - pl.pos.z)); pl.update(1/60.f, d.x, -d.z, 0, false, false, w); }
        if (std::hypot(pl.pos.x - p.pos.x, pl.pos.z - p.pos.z) > 0.15f) ++rockHit;
    }
    std::printf("[5] jogador nao chega ao centro de pedras: %d de %d\n", rockHit, rockTot);
    CHECK(rockHit >= rockTot * 99 / 100, "colisao de pedras fraca");

    // 6) agua funda bloqueia: andar para o centro do lago 0
    {
        Player pl; Vec3 s = w.demoCenter(); s.y = w.groundHeight(s.x, s.z); pl.reset(s);
        for (int i = 0; i < 1200; ++i) pl.update(1/60.f, -1.0f, 0.0f, 0, false, true, w);  // anda para -x (lago)
        float lv = 0; float h = w.groundHeight(pl.pos.x, pl.pos.z); w.waterDistance(pl.pos.x, pl.pos.z, h, &lv);
        std::printf("[6] parou em x=%.1f; profundidade da agua ali = %.2f m\n", pl.pos.x, lv - h);
        CHECK(lv - h <= 1.25f, "jogador entrou em agua funda");
    }
    // 7) casas sobrepostas: amostra a planta de cada casa (com escada) e procura pontos dentro da planta de outra (margem 0,3 m)
    {
        auto inFoot = [&](const HouseInfo& h, float x, float z, float m) {
            float dx = x - h.x, dz = z - h.z, c = std::cos(h.yaw), sn = std::sin(h.yaw);
            float lx = c * dx - sn * dz, lz = sn * dx + c * dz;
            if (h.variant == 3) {
                using namespace lhouse;
                bool a = lx > -W - m && lx < W + m && lz > -D - m && lz < kAz1 + m, b2 = lx > -W - m && lx < kBx1 + m && lz > kAz1 - m && lz < D + m;
                bool st = lx > W - m && lx < kStairX1 + m && lz > kStairLandEnd - m && lz < kStairZ0 + m;
                return a || b2 || st;
            }
            return std::fabs(lx) < kHouses[h.variant].hw + m && std::fabs(lz) < kHouses[h.variant].hd + m;
        };
        int overlaps = 0;
        const auto& hs = w.houses();
        for (size_t i = 0; i < hs.size(); ++i)
            for (size_t j = 0; j < hs.size(); ++j) {
                if (i == j || std::hypot(hs[i].x - hs[j].x, hs[i].z - hs[j].z) > 30.0f) continue;
                bool hit = false;
                for (float lx = -9.0f; lx <= 9.0f && !hit; lx += 0.5f)
                    for (float lz = -7.0f; lz <= 7.0f && !hit; lz += 0.5f) {
                        float c = std::cos(hs[i].yaw), sn = std::sin(hs[i].yaw);
                        float x = hs[i].x + c * lx + sn * lz, z = hs[i].z - sn * lx + c * lz;
                        if (inFoot(hs[i], x, z, 0.0f) && inFoot(hs[j], x, z, 0.3f)) hit = true;
                    }
                if (hit) { ++overlaps; std::printf("  casas %zu (var%d) e %zu (var%d) se sobrepoem\n", i, hs[i].variant, j, hs[j].variant); }
            }
        std::printf("[7] pares de casas sobrepostos: %d (de %zu casas)\n", overlaps, hs.size());
        CHECK(overlaps == 0, "casas sobrepostas");
    }
    // 8) casa em L: subir a escada, andar no telhado, entrar no quartinho, nao cair pelas bordas
    {
        int okStairs = 0, okRoom = 0, okEdge = 0, nL = 0;
        for (auto& h : w.houses()) {
            if (h.variant != 3) continue;
            ++nL;
            auto toW = [&](float lx, float lz) { return Vec3(h.x + std::cos(h.yaw) * lx + std::sin(h.yaw) * lz, 0, h.z - std::sin(h.yaw) * lx + std::cos(h.yaw) * lz); };
            Player p; Vec3 st = toW(lhouse::W + 0.7f, 1.2f); st.y = w.groundHeight(st.x, st.z); p.reset(st);
            auto go = [&](Vec3 t, int steps = 700) { for (int i = 0; i < steps; ++i) { Vec3 d = t - p.pos; d.y = 0; if (length(d) < 0.3f) break; d = normalize(d); p.update(1 / 60.f, d.x, -d.z, 0, false, false, w); } };
            go(toW(lhouse::W + 0.7f, -0.3f)); go(toW(lhouse::W + 0.7f, -5.35f)); go(toW(6.0f, -5.35f)); go(toW(6.0f, -4.4f));
            float roofY = h.y + lhouse::kRoofTop;
            if (std::fabs(p.pos.y - roofY) < 0.15f) ++okStairs;
            go(toW(6.0f, -1.8f)); go(toW(3.1f, -1.8f)); go(toW(3.1f, -3.6f));
            float dx = p.pos.x - h.x, dz = p.pos.z - h.z, lx = std::cos(h.yaw) * dx - std::sin(h.yaw) * dz, lz = std::sin(h.yaw) * dx + std::cos(h.yaw) * dz;
            if (std::fabs(p.pos.y - roofY) < 0.15f && lx > 1.0f && lx < 5.0f && lz < -2.2f && lz > -5.3f) ++okRoom;
            // tenta sair do telhado por varios lados: deve continuar em cima
            bool fell = false;
            Vec3 targets[4] = {toW(0.0f, -9.0f), toW(-12.0f, -3.5f), toW(3.0f, 3.0f), toW(-3.0f, 9.0f)};
            for (Vec3 tg : targets) {
                Player q; Vec3 s2 = toW(-3.0f, -3.5f); s2.y = roofY; q.reset(s2); q.pos.y = roofY;
                for (int i = 0; i < 600; ++i) { Vec3 d = tg - q.pos; d.y = 0; d = normalize(d); q.update(1 / 60.f, d.x, -d.z, 0, false, true, w); }
                if (q.pos.y < roofY - 0.5f) fell = true;
            }
            if (!fell) ++okEdge;
        }
        std::printf("[8] casas em L: %d | chegou ao telhado pela escada: %d | entrou no quartinho do telhado: %d | nao cai pelas bordas: %d\n", nL, okStairs, okRoom, okEdge);
        CHECK(okStairs == nL && okRoom == nL && okEdge == nL, "escada/telhado falhou");
    }
    std::printf(fails ? "RESULTADO: %d FALHAS\n" : "RESULTADO: tudo ok\n", fails);
    return fails ? 1 : 0;
}
