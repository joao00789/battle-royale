// Testes logicos headless (sem GL): usam o World e o Player reais do jogo.
#include <cmath>
#include <cstdio>
#include <vector>
#include "camera/OrbitCamera.h"
#include "gameplay/Match.h"
#include "character/Animator.h"
#include "player/Player.h"
#include "core/Assets.h"
#include "input/TouchControls.h"
#include "lobby/Profile.h"
#include "net/NetClient.h"
#include <thread>
#include <chrono>
#include <chrono>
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

    // 6) nado: entrar no lago, boiar na superficie, atravessar e sair pela margem de volta
    {
        Player pl; Vec3 s = w.demoCenter(); s.y = w.groundHeight(s.x, s.z); pl.reset(s);
        bool everSwam = false; float minDepthSwim = 1e9f, maxDepthSwim = 0; float lv = 0;
        for (int i = 0; i < 1500; ++i) {
            pl.update(1 / 60.f, -1.0f, 0.0f, 0, false, true, w);  // para -x (lago)
            if (pl.swimming()) {
                everSwam = true;
                float g = w.groundHeight(pl.pos.x, pl.pos.z); w.waterDistance(pl.pos.x, pl.pos.z, g, &lv);
                float below = lv - pl.pos.y;
                minDepthSwim = std::min(minDepthSwim, below); maxDepthSwim = std::max(maxDepthSwim, below);
            }
        }
        float xFar = pl.pos.x;
        std::printf("[6a] entrou no lago e nadou: %s; pes ficaram %.2f..%.2f m abaixo da superficie; parou em x=%.1f\n", everSwam ? "sim" : "NAO", minDepthSwim, maxDepthSwim, xFar);
        CHECK(everSwam, "jogador nao nadou");
        CHECK(minDepthSwim > 1.1f && maxDepthSwim < 1.4f, "altura de nado fora do esperado");
        CHECK(pl.pos.x > -300.0f, "atravessou o mundo?");
        // volta nadando e sai
        for (int i = 0; i < 2400; ++i) pl.update(1 / 60.f, 1.0f, 0.0f, 0, false, true, w);  // para +x
        float g = w.groundHeight(pl.pos.x, pl.pos.z);
        std::printf("[6b] voltou para a margem: x=%.1f nadando=%d no chao=%d y=%.2f (chao %.2f)\n", pl.pos.x, pl.swimming(), pl.grounded(), pl.pos.y, g);
        CHECK(!pl.swimming() && pl.grounded() && std::fabs(pl.pos.y - g) < 0.05f, "nao saiu da agua");
    }
    {   // mar aberto: vai ate a praia mais proxima, entra no mar e nada; nunca passa do limite do mundo
        Vec3 sp = w.spawn(); Vec3 beach(0, 0, 0); bool found = false;
        for (int ang = 0; ang < 360 && !found; ang += 5)
            for (float rr = 20; rr < 600; rr += 2) {
                float x = sp.x + std::cos(ang * 0.01745f) * rr, z = sp.z + std::sin(ang * 0.01745f) * rr;
                if (std::fabs(x) < 600 && std::fabs(z) < 600 && w.terrainHeight(x, z) < 0.35f) { beach = Vec3(x, w.terrainHeight(x, z), z); found = true; break; }
            }
        Vec3 dir = normalize(Vec3(beach.x - sp.x, 0, beach.z - sp.z));
        Player pl; Vec3 st(beach.x - dir.x * 6, 0, beach.z - dir.z * 6); st.y = w.groundHeight(st.x, st.z); pl.reset(st);
        bool swam = false; bool surfaceOk = true;
        for (int i = 0; i < 4000; ++i) {
            pl.update(1 / 60.f, dir.x, -dir.z, 0, false, true, w);
            if (pl.swimming()) { swam = true; if (std::fabs(pl.pos.y - (0.0f - 1.25f)) > 0.15f) surfaceOk = false; }
        }
        std::printf("[6c] mar: nadou=%d, altura de nado ok=%d, posicao final (%.0f,%.0f)\n", swam, surfaceOk, pl.pos.x, pl.pos.z);
        CHECK(swam && surfaceOk, "nado no mar falhou");
        CHECK(std::fabs(pl.pos.x) <= kWorldSize * 0.5f && std::fabs(pl.pos.z) <= kWorldSize * 0.5f, "saiu do mundo");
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
    // ---- partida: aviao -> queda livre -> paraquedas -> pouso; itens; tiro; recarga
    {
        Match m; m.init(w); Player pl; pl.reset(w.spawn());
        TouchState idle; Vec3 cf(0, 0, -1);
        int steps = 0; bool sawFree = false, sawChute = false;
        for (int i = 0; i < 60 * 8; ++i) m.update(1 / 60.f, idle, 0.0f, Vec3(), cf, Vec3(), pl, w);   // 8 s no aviao
        bool stillPlane = m.phase == Phase::Plane;
        TouchState jump; jump.jump = true;
        m.update(1 / 60.f, jump, 0.0f, Vec3(), cf, Vec3(), pl, w);
        for (; steps < 60 * 120 && m.phase != Phase::Playing; ++steps) {
            if (m.phase == Phase::Freefall) sawFree = true;
            if (m.phase == Phase::Parachute) sawChute = true;
            TouchState f; f.moveY = 1.0f;
            m.update(1 / 60.f, f, 0.0f, Vec3(), cf, Vec3(), pl, w);
        }
        bool landed = m.phase == Phase::Playing && std::fabs(pl.pos.y - w.groundHeight(pl.pos.x, pl.pos.z)) < 0.5f && std::isfinite(pl.pos.x);
        std::printf("[9] voo: no aviao 8 s=%d queda livre=%d paraquedas=%d pousou=%d (%.1f s) em (%.0f, %.0f)\n", stillPlane, sawFree, sawChute, landed, steps / 60.0f, pl.pos.x, pl.pos.z);
        CHECK(stillPlane && sawFree && sawChute && landed, "fluxo de voo falhou");

        // itens: vai ate o primeiro item e pega
        int before = 0; for (auto& l : m.loot) before += l.taken ? 0 : 1;
        int picked = 0, wp = 0;
        for (size_t i = 0; i < m.loot.size() && i < 40; ++i) {
            pl.reset(m.loot[i].pos);
            TouchState nop; m.update(1 / 60.f, nop, 0, Vec3(), cf, Vec3(), pl, w);
            if (m.nearLoot != int(i)) continue;
            int t = m.loot[i].type; TouchState pk; pk.pickup = true;
            m.update(1 / 60.f, pk, 0, Vec3(), cf, Vec3(), pl, w);
            if (m.loot[i].taken) { ++picked; if (t <= kItemSmg) ++wp; }
        }
        int after = 0; for (auto& l : m.loot) after += l.taken ? 0 : 1;
        std::printf("[10] itens: pegou %d de 40 testados (armas %d); restantes %d -> %d\n", picked, wp, before, after);
        CHECK(picked >= 36 && wp > 0, "pegar itens falhou");

        // tiro: parede da casa 0 a 10 m
        m.weapon[0] = kRifle; m.mag[0] = 30; m.reserve = 60; m.current = 0;
        const HouseInfo& h = w.houses()[0];
        Vec3 pp(h.x - std::sin(h.yaw) * 14.0f, 0, h.z - std::cos(h.yaw) * 14.0f); pp.y = w.groundHeight(pp.x, pp.z); pl.reset(pp);
        Vec3 aim = normalize(Vec3(h.x - pp.x, 0, h.z - pp.z));
        TouchState fire; fire.fire = true;
        m.update(1 / 60.f, fire, 0, pp + Vec3(0, 1.6f, 0), aim, pp + Vec3(0, 1.4f, 0), pl, w);
        bool shot = m.firedNow && m.mag[0] == 29 && !m.tracers.empty();
        float dist = shot ? length(m.tracers.back().b - m.tracers.back().a) : 0;
        TouchState rl; rl.reload = true; m.update(1 / 60.f, rl, 0, pp + Vec3(0, 1.6f, 0), aim, pp, pl, w);
        bool started = m.reloading();
        for (int i = 0; i < 60 * 3; ++i) { TouchState n; m.update(1 / 60.f, n, 0, pp, aim, pp, pl, w); }
        std::printf("[11] tiro: disparou=%d traco %.1f m (parede a ~%.0f m) | recarga iniciou=%d municao final %d/%d\n", shot, dist, 14.0f, started, m.mag[0], m.reserve);
        CHECK(shot && dist > 5.0f && dist < 40.0f && started && m.mag[0] == 30 && m.reserve == 59, "tiro/recarga falhou");
    }
    // ---- esqueleto/animacao: poses finitas, pes perto do chao ao andar
    {
        Animator a; AnimInput in; in.speed = 2.6f; bool fin = true; float minFoot = 9, maxFoot = -9;
        for (int i = 0; i < 300; ++i) {
            a.update(1 / 60.f, in);
            for (int b = 0; b < kBoneCount; ++b) for (int k = 0; k < 16; ++k) if (!std::isfinite(a.skin()[b].m[k])) fin = false;
            const float* m = a.skin()[kFootL].m; Vec3 f(m[0]*0.068f+m[4]*-0.455f+m[12], m[1]*0.068f+m[5]*-0.455f+m[13], 0);
            if (i > 60) { minFoot = std::fmin(minFoot, f.y); maxFoot = std::fmax(maxFoot, f.y); }
        }
        std::printf("[12] animacao: matrizes finitas=%d, pe esquerdo varia de %.2f a %.2f (modelo: -0.455 em pe)\n", fin, minFoot, maxFoot);
        CHECK(fin && minFoot > -0.52f && maxFoot < -0.2f, "animacao de andar fora do esperado");
    }
    // ---- camera: dentro de casas nao atravessa paredes nem passa do teto
    {
        int tested = 0, bad = 0, insideCnt = 0, closer = 0;
        for (const HouseInfo& h : w.houses()) {
            if (tested >= 24) break;
            const HouseSpec& sp = kHouses[h.variant];
            float c = std::cos(h.yaw), s2 = std::sin(h.yaw);
            Vec3 loc = h.variant == 3 ? Vec3(-3.0f, 0, 3.0f) : Vec3(0.0f, 0, 0.0f);   // dentro da casa
            Vec3 pos(h.x + c * loc.x + s2 * loc.z, 0, h.z - s2 * loc.x + c * loc.z);
            pos.y = w.groundHeight(pos.x, pos.z);
            ++tested;
            for (int yawi = 0; yawi < 8; ++yawi) {
                OrbitCamera cam; cam.setDistance(3.3f); cam.setShoulder(0.55f); cam.setEyeHeight(1.55f); cam.setYaw(yawi * 0.785f);
                for (int i = 0; i < 90; ++i) cam.update(1 / 60.f, w, pos, 0.0f, i < 5 ? 0.2f : 0.0f);
                CameraParams cp = cam.params();
                if (cam.insideHouse()) ++insideCnt;
                if (cam.effectiveDistance() < 3.2f) ++closer;
                // a posicao da camera deve estar dentro da casa (mesma area do jogador) e abaixo do forro
                float dx = cp.pos.x - h.x, dz = cp.pos.z - h.z, lx = c * dx - s2 * dz, lz = s2 * dx + c * dz;
                bool inside = h.variant == 3 ? lhouse::onRoof(lx, lz) : (std::fabs(lx) < sp.hw + 0.3f && std::fabs(lz) < sp.hd + 0.3f);
                bool below = cp.pos.y < h.y + 3.2f;
                if (!inside || !below) ++bad;
            }
        }
        std::printf("[13] camera: %d casas x 8 direcoes | considerou dentro: %d | aproximou: %d | camera fora da casa/acima do forro: %d\n", tested, insideCnt, closer, bad);
        CHECK(bad == 0 && insideCnt > 0, "camera atravessou parede ou teto");
    }

    // ---- bots, dano por regiao, mira assistida, sensibilidade
    {
        Match m; m.init(w, true); Player pl; Vec3 sp = w.demoCenter(); sp.y = w.groundHeight(sp.x, sp.z); pl.reset(sp);
        m.phase = Phase::Playing; m.spawnBots(sp, w); m.botDamageScale = 0.0f; m.botRespawn = false;
        std::printf("[14] bots criados: %zu vivos=%d (VIVOS no HUD=%d)\n", m.bots.size(), m.botsAlive(), m.alive);
        CHECK(m.bots.size() == 6 && m.botsAlive() == 6 && m.alive == 7, "criacao de bots");
        // acha uma linha livre de 22 m ate um ponto aberto
        Vec3 eye = pl.pos + Vec3(0, 1.6f, 0), spot; bool found = false;
        for (int i = 0; i < 72 && !found; ++i) {
            float a = i * 0.0873f; Vec3 p2 = pl.pos + Vec3(std::sin(a) * 22.0f, 0, std::cos(a) * 22.0f);
            if (!(w.terrainHeight(p2.x, p2.z) > 1.5f && w.waterDistance(p2.x, p2.z, w.terrainHeight(p2.x, p2.z)) > 4.0f)) continue;
            p2.y = w.groundHeight(p2.x, p2.z);
            Vec3 hit; Vec3 d = normalize(p2 + Vec3(0, 1.0f, 0) - eye);
            if (raycastWorld(w, eye, d, length(p2 + Vec3(0, 1.0f, 0) - eye) - 0.3f, hit)) continue;
            bool near = false; for (const CircleCollider& c : w.circles()) if (std::hypot(c.x - p2.x, c.z - p2.z) < 1.5f) near = true;
            if (near) continue;
            spot = p2; found = true;
        }
        CHECK(found, "sem linha livre para o teste");
        auto place = [&](Bot& b) { b.body.reset(spot); b.alive = true; b.health = 100.0f; b.crouch = false; b.state = 0; b.sees = false; };
        for (size_t i = 1; i < m.bots.size(); ++i) { m.bots[i].body.reset(pl.pos + Vec3(300, 0, 300)); m.bots[i].alive = false; m.bots[i].respawnT = 1e9f; }
        m.aimAssist = 0.0f; m.weapon[0] = kAwm; m.mag[0] = 5; m.reserve = 100; m.current = 0; m.scoped = true;
        auto shootAt = [&](const Vec3& target) {
            Vec3 d = normalize(target - eye);
            TouchState f; f.fire = true;
            m.pops.clear(); m.hitMarker = 0; m.hitMarkerHead = 0;
            for (int i = 0; i < 70 && !m.firedNow; ++i) m.update(1 / 600.f, f, 0, eye, d, eye, pl, w);
        };
        Bot& b0 = m.bots[0];
        place(b0);
        for (int i = 0; i < 100; ++i) { m.update(1 / 600.f, TouchState(), 0, eye, Vec3(0, 0, -1), eye, pl, w); }   // assenta
        spot = b0.body.pos;
        shootAt(spot + Vec3(0, 1.25f, 0));   // peito
        bool bodyHit = !m.pops.empty() && !m.pops[0].head && m.pops[0].dmg == 95 && std::fabs(b0.health - 5.0f) < 0.5f;
        std::printf("[14b] AWM no peito: pops=%zu dano=%d (cabeca=%d) vida do bot=%.0f\n", m.pops.size(), m.pops.empty() ? 0 : m.pops[0].dmg, m.pops.empty() ? -1 : int(m.pops[0].head), b0.health);
        CHECK(bodyHit, "tiro no corpo (amarelo) falhou");
        int kills0 = m.kills; size_t loot0 = m.loot.size();
        for (int i = 0; i < 200; ++i) m.update(1 / 100.f, TouchState(), 0, eye, Vec3(0, 0, -1), eye, pl, w);   // espera o disparo seguinte
        place(b0); spot = b0.body.pos;
        shootAt(spot + Vec3(0, kBotHeadY, 0));   // cabeca
        bool headHit = !m.pops.empty() && m.pops[0].head && m.pops[0].dmg == 238 && !b0.alive && m.kills == kills0 + 1 && m.hitKill && m.loot.size() == loot0 + 2;
        std::printf("[14c] AWM na cabeca: dano=%d cabeca=%d eliminado=%d abates=%d (soltou %zu itens)\n", m.pops.empty() ? 0 : m.pops[0].dmg, m.pops.empty() ? -1 : int(m.pops[0].head), int(!b0.alive), m.kills, m.loot.size() - loot0);
        CHECK(headHit, "tiro na cabeca (vermelho) falhou");
        // tiro por cima do ombro do bot nao acerta (so a silhueta conta)
        for (int i = 0; i < 200; ++i) m.update(1 / 100.f, TouchState(), 0, eye, Vec3(0, 0, -1), eye, pl, w);
        place(b0); spot = b0.body.pos;
        shootAt(spot + Vec3(1.2f, 1.25f, 0.0f));
        CHECK(m.pops.empty() && b0.health == 100.0f, "tiro ao lado acertou");
        std::printf("[14d] tiro ao lado do corpo: errou=%d\n", int(m.pops.empty() && b0.health == 100.0f));

        // [15] mira assistida: erro de ~2,6 graus; sem assistencia nao acerta, com assistencia o puxao leva ao peito
        auto sim = [&](float assist, float& finalErr, bool& headBlocked) {
            Match mm; mm.init(w, true); mm.phase = Phase::Playing; mm.spawnBots(sp, w); mm.botDamageScale = 0.0f; mm.botRespawn = false;
            for (size_t i = 1; i < mm.bots.size(); ++i) { mm.bots[i].alive = false; mm.bots[i].respawnT = 1e9f; }
            Bot& b = mm.bots[0]; place(b); b.body.reset(spot);
            mm.weapon[0] = kRifle; mm.mag[0] = 30; mm.reserve = 200; mm.current = 0; mm.aimAssist = assist;
            Vec3 chest = spot + Vec3(0, 1.25f, 0), v = chest - eye;
            float yaw = std::atan2(-v.x, -v.z) + 0.045f, pitch = -std::asin(v.y / length(v));
            TouchState f; f.fire = true; float dmg0 = b.health; (void)dmg0;
            for (int i = 0; i < 90; ++i) {
                Vec3 fw(-std::cos(pitch) * std::sin(yaw), -std::sin(pitch), -std::cos(pitch) * std::cos(yaw));
                b.body.reset(spot);   // bot parado
                mm.update(1 / 60.f, f, 0, eye, fw, eye, pl, w);
                if (mm.assistActive) { yaw += mm.assistYaw; pitch += mm.assistPitch; }
                if (!b.alive) break;
            }
            Vec3 fw(-std::cos(pitch) * std::sin(yaw), -std::sin(pitch), -std::cos(pitch) * std::cos(yaw));
            finalErr = std::acos(clampf(dot(fw, normalize(chest - eye)), -1.0f, 1.0f));
            headBlocked = false;
            return 100.0f - b.health;
        };
        float e0, e1; bool hb;
        float dmgOff = sim(0.0f, e0, hb), dmgOn = sim(1.0f, e1, hb);
        std::printf("[15] mira assistida: erro inicial 2.6 graus | desligada: dano %.0f, erro final %.2f graus | ligada: dano %.0f, erro final %.2f graus\n", dmgOff, e0 * 57.2958f, dmgOn, e1 * 57.2958f);
        CHECK(dmgOff == 0.0f && dmgOn > 0.0f && e1 < 0.02f && e0 > 0.04f, "mira assistida nao puxou ao peito");
        // nao puxa quando a mira ja esta na cabeca
        {
            Match mm; mm.init(w, true); mm.phase = Phase::Playing; mm.spawnBots(sp, w); mm.botRespawn = false;
            for (size_t i = 1; i < mm.bots.size(); ++i) { mm.bots[i].alive = false; mm.bots[i].respawnT = 1e9f; }
            place(mm.bots[0]); mm.bots[0].body.reset(spot); mm.weapon[0] = kRifle; mm.mag[0] = 30; mm.current = 0; mm.aimAssist = 1.0f;
            TouchState f; f.fire = true;
            mm.update(1 / 60.f, f, 0, eye, normalize(spot + Vec3(0, kBotHeadY, 0) - eye), eye, pl, w);
            std::printf("[15b] mira ja na cabeca: puxou=%d (esperado 0)\n", int(mm.assistActive));
            CHECK(!mm.assistActive, "puxou mesmo com a mira na cabeca");
        }
    }
    {   // [16] IA dos bots: eles encontram o jogador parado, atiram, o jogador morre e renasce; custo de CPU
        Match m; m.init(w, true); Player pl; Vec3 sp = w.demoCenter(); sp.y = w.groundHeight(sp.x, sp.z); pl.reset(sp);
        m.phase = Phase::Playing; m.spawnBots(sp, w);
        int tracers = 0, shotsAtPlayer = 0; float minD = 1e9f; bool fin = true; float h0 = m.health; bool died = false; float tDeath = 0;
        auto t0 = std::chrono::steady_clock::now();
        const int frames = 60 * 90;
        for (int i = 0; i < frames; ++i) {
            TouchState n; if (m.phase == Phase::Dead && m.deadTime() > 1.5f) n.jump = true;
            size_t tr0 = m.tracers.size();
            m.update(1 / 60.f, n, 0, pl.pos + Vec3(0, 1.6f, 0), Vec3(0, 0, -1), pl.pos + Vec3(0, 1.4f, 0), pl, w);
            if (m.tracers.size() > tr0) tracers += int(m.tracers.size() - tr0);
            if (m.health < h0 - 0.01f) ++shotsAtPlayer;
            h0 = m.health;
            if (m.phase == Phase::Dead && !died) { died = true; tDeath = i / 60.0f; }
            for (const Bot& b : m.bots) { if (!std::isfinite(b.body.pos.x) || !std::isfinite(b.body.pos.y)) fin = false; if (b.alive) minD = std::fmin(minD, std::hypot(b.body.pos.x - pl.pos.x, b.body.pos.z - pl.pos.z)); }
        }
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / frames;
        std::printf("[16] bots 90 s: tiros dos bots (tracos)=%d | vezes que feriram o jogador=%d | menor distancia=%.1f m | jogador morreu=%d (aos %.0f s) e renasceu=%d | CPU Match.update (6 bots) %.3f ms/quadro\n", tracers, shotsAtPlayer, minD, int(died), tDeath, int(m.phase == Phase::Playing), ms);
        CHECK(fin && tracers > 5 && shotsAtPlayer > 0 && minD < 40.0f, "bots nao se engajaram");
        CHECK(!died || m.phase == Phase::Playing, "renascer falhou");
    }
    {   // [17] ajustes: sensibilidade 0-200 por mira, mira assistida, persistencia
        assets::setWritableDir("/tmp/br_test_settings");
        std::system("mkdir -p /tmp/br_test_settings && rm -f /tmp/br_test_settings/settings.txt");
        TouchControls tc; tc.setScreen(1280, 720, 1.6f);
        tc.onDown(1, tc.cx(kBtnSettings), tc.cy(kBtnSettings)); tc.onUp(1);
        bool opened = tc.settingsOpen();
        TouchState idle = tc.consume();
        const auto& rows = tc.settingsRows();
        tc.onDown(2, rows[0].tx0 + (rows[0].tx1 - rows[0].tx0) * 0.75f, rows[0].ty);   // geral -> 150
        int v150 = tc.rowValue(0);
        tc.onMove(2, rows[0].tx1 + 80.0f, rows[0].ty); int vMax = tc.rowValue(0);
        tc.onMove(2, rows[0].tx0 - 80.0f, rows[0].ty); int vMin = tc.rowValue(0); tc.onUp(2);
        tc.onDown(3, rows[4].tx0 + (rows[4].tx1 - rows[4].tx0) * 0.30f, rows[4].ty); tc.onUp(3);   // AWM -> 60
        int awm = tc.rowValue(4);
        tc.onDown(4, rows[5].plusX, rows[5].ty); tc.onUp(4);                      // olhadinha +5
        int peek = tc.rowValue(5);
        const auto& pb = tc.panelButtons();
        tc.onDown(6, pb[0].x + 5, pb[0].y + 5); tc.onUp(6);   // salvar e fechar
        bool closed = !tc.settingsOpen();
        TouchControls tc2; tc2.setScreen(1280, 720, 1.6f); tc2.loadLayout();
        std::printf("[17] ajustes: abriu=%d (jogo recebe entrada vazia=%d) | geral 150=%d, maximo=%d, minimo=%d | AWM=%d olhadinha=%d | fechou=%d | recarregado do arquivo: geral=%d AWM=%d olhadinha=%d\n",
                    int(opened), int(idle.moveX == 0 && !idle.fire), v150, vMax, vMin, awm, peek, int(closed), tc2.settings().sens[0], tc2.settings().sens[4], tc2.settings().sens[5]);
        CHECK(opened && v150 == 150 && vMax == 200 && vMin == 0 && awm >= 58 && awm <= 62 && peek == 105 && closed, "tela de ajustes");
        CHECK(tc2.settings().sens[4] == awm && tc2.settings().sens[5] == peek && tc2.settings().sens[0] == 0, "persistencia dos ajustes");
    }
    {   // [18] mira vermelha perto do inimigo, perfil e toques do lobby
        Match m; m.init(w, true); Player pl; Vec3 sp = w.demoCenter(); sp.y = w.groundHeight(sp.x, sp.z); pl.reset(sp);
        m.phase = Phase::Playing; m.spawnBots(sp, w); m.botsFrozen = true;
        for (size_t i = 1; i < m.bots.size(); ++i) { m.bots[i].alive = false; m.bots[i].respawnT = 1e9f; }
        Vec3 eye = pl.pos + Vec3(0, 1.6f, 0), spot; bool found = false;
        for (int i = 0; i < 72 && !found; ++i) {
            float a = i * 0.0873f; Vec3 p2 = pl.pos + Vec3(std::sin(a) * 25.0f, 0, std::cos(a) * 25.0f);
            float h = w.terrainHeight(p2.x, p2.z); if (!(h > 1.5f && w.waterDistance(p2.x, p2.z, h) > 4.0f)) continue;
            p2.y = w.groundHeight(p2.x, p2.z); Vec3 hit; Vec3 d = normalize(p2 + Vec3(0, 1.0f, 0) - eye);
            if (raycastWorld(w, eye, d, length(p2 + Vec3(0, 1.0f, 0) - eye) - 0.3f, hit)) continue;
            spot = p2; found = true;
        }
        m.bots[0].body.reset(spot); m.bots[0].alive = true;
        Vec3 chest = spot + Vec3(0, 1.25f, 0), v = chest - eye;
        float yaw = std::atan2(-v.x, -v.z), pitch = -std::asin(v.y / length(v));
        auto fw = [&](float dy) { return Vec3(-std::cos(pitch) * std::sin(yaw + dy), -std::sin(pitch), -std::cos(pitch) * std::cos(yaw + dy)); };
        auto redAt = [&](float dy) { m.update(1 / 60.f, TouchState(), 0, eye, fw(dy), eye, pl, w); return m.crosshairRed; };
        bool onTarget = redAt(0.0f), near = redAt(0.04f), far = redAt(0.30f);
        std::printf("[18] mira vermelha: em cima do inimigo=%d, 2.3 graus ao lado=%d, 17 graus ao lado=%d (esperado 1,1,0)\n", int(onTarget), int(near), int(far));
        CHECK(onTarget && near && !far, "mira vermelha");
        std::system("mkdir -p /tmp/br_test_profile && rm -f /tmp/br_test_profile/profile.txt");
        assets::setWritableDir("/tmp/br_test_profile");
        Profile p; p.onKill(false); p.onKill(true); p.onDeath(); p.onMatchEnd(); p.loadout[0] = 2; p.loadout[1] = -1; p.mode = 2; p.save();
        Profile q; q.load();
        std::printf("[18b] perfil: xp=%d nivel=%d moedas=%d abates=%d cabecas=%d mortes=%d partidas=%d arma1=%d arma2=%d modo=%d (%d bots)\n", q.xp, q.level(), q.coins, q.kills, q.headshots, q.deaths, q.matches, q.loadout[0], q.loadout[1], q.mode, Profile::modeBots(q.mode));
        CHECK(q.xp == 10 + 15 + 25 && q.kills == 2 && q.headshots == 1 && q.deaths == 1 && q.matches == 1 && q.loadout[0] == 2 && q.loadout[1] == -1 && q.mode == 2 && Profile::modeBots(2) == 10, "perfil");
        // match com as armas do lobby
        Match m2; m2.initWithLoadout(w, kSmg, kAwm, 3);
        CHECK(m2.weapon[0] == kSmg && m2.weapon[1] == kAwm && m2.mag[0] == 25 && m2.mag[1] == 5 && m2.botCount == 3, "loadout do lobby");
        // toques do lobby: tap simples vira evento, arrasto nao
        TouchControls tc; tc.setScreen(1280, 720, 1.6f); tc.setLobbyMode(true);
        tc.onDown(1, 100, 100); tc.onUp(1);
        tc.onDown(2, 300, 300); tc.onMove(2, 380, 300); tc.onUp(2);
        float tx, ty; bool t1 = tc.takeTap(tx, ty); bool t2 = tc.takeTap(tx, ty);
        float drag = tc.takeLobbyDrag();
        std::printf("[18c] lobby: tap=%d, arrasto virou tap=%d, arrasto=%.0f px\n", int(t1), int(t2), drag);
        CHECK(t1 && !t2 && drag > 70.0f, "toques do lobby");
        tc.setLobbyMode(false);
        tc.onDown(3, tc.cx(kBtnSettings), tc.cy(kBtnSettings)); tc.onUp(3);
        const auto& pbs = tc.panelButtons(); bool hasLeave = false; for (auto& b : pbs) if (b.action == 2) { hasLeave = true; tc.onDown(4, b.x + 4, b.y + 4); tc.onUp(4); }
        std::printf("[18d] botao 'Sair da partida' nos ajustes: %d, pedido de sair: %d\n", int(hasLeave), int(tc.takeLeaveRequest()));
        CHECK(hasLeave, "sair da partida");
    }
    {   // [19] botao CORRER e trava da mira assistida no peito
        Match m; m.init(w, false); Player pl; Vec3 sp = w.demoCenter(); sp.y = w.groundHeight(sp.x, sp.z); pl.reset(sp);
        m.phase = Phase::Playing; m.weapon[0] = kRifle; m.mag[0] = 30; m.reserve = 100; m.current = 0;
        auto step = [&](TouchState in, int n) { for (int i = 0; i < n; ++i) { m.update(1 / 60.f, in, 0, pl.pos + Vec3(0, 1.6f, 0), Vec3(0, 0, -1), pl.pos, pl, w); in.sprint = in.jump = in.crouch = in.prone = false; } };
        TouchState idle, spr; spr.sprint = true;
        step(idle, 30); Vec3 p0 = pl.pos;
        step(spr, 1);
        step(idle, 90); float runDist = std::hypot(pl.pos.x - p0.x, pl.pos.z - p0.z); float vRun = 0; { Vec3 a = pl.pos; step(idle, 6); vRun = std::hypot(pl.pos.x - a.x, pl.pos.z - a.z) / 0.1f; }
        bool wasRunning = m.sprinting;
        TouchState joy; joy.moveY = 1.0f;   // mexe no analogico -> para de correr e anda
        step(joy, 1); bool stopped = !m.sprinting;
        float vMid = 0; { Vec3 a = pl.pos; step(joy, 3); vMid = std::hypot(pl.pos.x - a.x, pl.pos.z - a.z) / 0.05f; }
        step(joy, 60); float vWalk = 0; { Vec3 a = pl.pos; step(joy, 6); vWalk = std::hypot(pl.pos.x - a.x, pl.pos.z - a.z) / 0.1f; }
        std::printf("[19] correr: andou %.1f m em 1,5 s (v=%.1f m/s) corrindo=%d | analogico -> parou de correr=%d, v logo apos=%.1f (transicao) -> v andando=%.1f m/s\n", runDist, vRun, int(wasRunning), int(stopped), vMid, vWalk);
        CHECK(wasRunning && vRun > 7.5f && stopped && vMid > vWalk - 0.1f && vMid < vRun - 0.2f && vWalk > 4.3f && vWalk < 5.2f, "correr/andar");
        // pular, agachar e atirar tambem cancelam
        TouchState jmp; jmp.jump = true; TouchState cr; cr.crouch = true; TouchState fr; fr.fire = true;
        bool cj, cc, cf;
        step(spr, 1); step(idle, 20); cj = m.sprinting; Vec3 pj0 = pl.pos; float maxY = pl.pos.y; bool airborne = false;
        step(jmp, 1); for (int i = 0; i < 45; ++i) { step(idle, 1); maxY = std::max(maxY, pl.pos.y); airborne = airborne || !pl.grounded(); }
        float jumpDist = std::hypot(pl.pos.x - pj0.x, pl.pos.z - pj0.z);
        cj = cj && m.sprinting && airborne && maxY > pj0.y + 0.4f && jumpDist > 4.5f;   // pulou, foi para frente e continua correndo
        step(spr, 1); step(idle, 60); step(spr, 1); step(idle, 5); cc = m.sprinting; step(cr, 1); cc = cc && !m.sprinting;
        step(cr, 1); step(idle, 120); step(spr, 1); step(idle, 5); cf = m.sprinting; step(fr, 1); cf = cf && !m.sprinting;
        std::printf("[19b] pulo mantem a corrida (foi %.1f m para frente, continua correndo)=%d | corrida cancelada por agachar=%d, tiro=%d\n", jumpDist, int(cj), int(cc), int(cf));
        CHECK(cj && cc && cf, "cancelar corrida");
        // mira assistida: trava no peito e ACOMPANHA o bot que anda de lado
        Player pl2; pl2.reset(sp); Match a; a.init(w, false); a.phase = Phase::Playing; a.spawnBots(sp, w); a.botsFrozen = true; a.botDamageScale = 0.0f; a.botRespawn = false;
        for (size_t i = 1; i < a.bots.size(); ++i) { a.bots[i].alive = false; a.bots[i].respawnT = 1e9f; }
        a.weapon[0] = kRifle; a.mag[0] = 30; a.reserve = 300; a.current = 0;
        Vec3 eye = pl2.pos + Vec3(0, 1.6f, 0), spot; bool found = false;
        for (int i = 0; i < 72 && !found; ++i) {
            float ang = i * 0.0873f; Vec3 p2 = pl2.pos + Vec3(std::sin(ang) * 22.0f, 0, std::cos(ang) * 22.0f);
            float h = w.terrainHeight(p2.x, p2.z); if (!(h > 1.5f && w.waterDistance(p2.x, p2.z, h) > 4.0f)) continue;
            p2.y = w.groundHeight(p2.x, p2.z); Vec3 hit; Vec3 d = normalize(p2 + Vec3(0, 1.0f, 0) - eye);
            if (raycastWorld(w, eye, d, length(p2 + Vec3(0, 1.0f, 0) - eye) - 0.3f, hit)) continue;
            Vec3 vv = p2 - eye; Vec3 sd = normalize(Vec3(-vv.z, 0, vv.x)); bool clear = true;
            for (int k = -5; k <= 5; ++k) {   // visao livre em toda a trajetoria lateral
                Vec3 q = p2 + sd * (k * 0.5f); q.y = w.groundHeight(q.x, q.z);
                Vec3 dd = normalize(q + Vec3(0, 1.25f, 0) - eye);
                if (raycastWorld(w, eye, dd, length(q + Vec3(0, 1.25f, 0) - eye) - 0.6f, hit)) clear = false;
                for (const CircleCollider& c : w.circles()) if (std::hypot(c.x - q.x, c.z - q.z) < 1.2f) clear = false;
            }
            if (!clear) continue;
            spot = p2; found = true;
        }
        CHECK(found, "sem trajetoria livre para o teste [19c]");
        Bot& b = a.bots[0]; b.body.reset(spot); b.alive = true; b.health = 100.0f; b.crouch = false;
        Vec3 chest0 = spot + Vec3(0, 1.25f, 0), v0 = chest0 - eye;
        float yaw = std::atan2(-v0.x, -v0.z) + 0.06f, pitch = -std::asin(v0.y / length(v0));   // erro inicial ~3,4 graus
        Vec3 side = normalize(Vec3(-v0.z, 0, v0.x));
        TouchState f; f.fire = true; float maxErr = 0, firstOn = -1; int framesOn = 0, total = 0;
        for (int i = 0; i < 180; ++i) {
            b.health = 100.0f; Vec3 bp = spot + side * (std::sin(i * 0.05f) * 2.5f); bp.y = w.groundHeight(bp.x, bp.z); b.body.pos = bp;
            Vec3 fw(-std::cos(pitch) * std::sin(yaw), -std::sin(pitch), -std::cos(pitch) * std::cos(yaw));
            a.update(1 / 60.f, f, 0, eye, fw, eye, pl2, w);
            if (a.assistActive) { yaw += a.assistYaw; pitch += a.assistPitch; }
            Vec3 fw2(-std::cos(pitch) * std::sin(yaw), -std::sin(pitch), -std::cos(pitch) * std::cos(yaw));
            float err = std::acos(clampf(dot(fw2, normalize(bp + Vec3(0, 1.25f, 0) - eye)), -1.0f, 1.0f));
            if (getenv("DBG19")) std::printf("  i=%d err=%.2f act=%d lock=%d red=%d alive=%d\n", i, err * 57.2958f, int(a.assistActive), a.assistLockDbg(), int(a.crosshairRed), int(b.alive));
            if (i > 10) { ++total; if (err < 0.03f) ++framesOn; maxErr = std::max(maxErr, err); }
            if (firstOn < 0 && err < 0.02f) firstOn = i / 60.0f;
            if (!b.alive) break;
        }
        std::printf("[19c] assistida com bot andando: chegou no peito em %.2f s | depois ficou no peito em %d/%d quadros (erro maximo %.2f graus) | bot vivo=%d vida=%.0f\n", firstOn, framesOn, total, maxErr * 57.2958f, int(b.alive), b.health);
        CHECK(firstOn >= 0 && firstOn < 0.3f && (!b.alive || framesOn >= total * 95 / 100), "mira nao ficou no peito");
    }
    {   // [20] marcacao do mapa e toque no minimapa
        Match m; m.init(w, false);
        bool sem = !m.hasMarker;
        m.setMarker(300.0f, -400.0f);
        float dist = m.markerDistance(Vec3(0, 0, 0));
        m.init(w, false);
        bool resetou = !m.hasMarker;
        TouchControls tc; tc.setScreen(1280, 720, 1.6f);
        float c = TouchControls::kMinimapCenterDp * 1.6f;
        tc.setMapButton(false); tc.onDown(1, c, c); tc.onUp(1); bool semBotao = !tc.takeMapOpen();
        tc.setMapButton(true);  tc.onDown(2, c, c); tc.onUp(2); bool abriu = tc.takeMapOpen();
        tc.onDown(3, c + (TouchControls::kMinimapRadiusDp + 12.0f) * 1.6f, c); tc.onUp(3); bool fora = !tc.takeMapOpen();
        std::printf("[20] marcacao: inicio vazio=%d, distancia=%.0f m (esperado 500), reseta ao iniciar=%d | minimapa: desligado=%d, toque abre=%d, toque fora nao abre=%d\n", int(sem), dist, int(resetou), int(semBotao), int(abriu), int(fora));
        CHECK(sem && std::fabs(dist - 500.0f) < 0.01f && resetou && semBotao && abriu && fora, "marcacao/minimapa");
    }
    {   // [21] balas nao atravessam paredes
        int tested = 0, blocked = 0, oldBlocked = 0, thin = 0, shotTested = 0, shotBlocked = 0;
        for (size_t bi = 0; bi < w.boxes().size() && tested < 400; bi += 3) {
            const BoxCollider& b = w.boxes()[bi];
            if (std::min(b.hx, b.hz) > 0.45f || b.y1 - b.y0 < 1.5f) continue;
            ++thin;
            bool alongX = b.hx < b.hz;   // parede fina: atravessa pela menor dimensao
            float c = std::cos(b.yaw), s = std::sin(b.yaw);
            for (int k = 0; k < 6; ++k) {
                float off = (k - 2.5f) * 0.2f * (alongX ? b.hz : b.hx) * 0.5f;    // pontos diferentes ao longo da parede
                float ang = (k % 3 - 1) * 0.35f;                                  // inclinacao ate ~20 graus
                float ldx = alongX ? std::cos(ang) : std::sin(ang), ldz = alongX ? std::sin(ang) : std::cos(ang);
                float tx = alongX ? 0.0f : off, tz = alongX ? off : 0.0f;          // ponto-alvo dentro da parede
                float back = 4.0f + 0.11f * float(tested % 7) + 0.03f; float lx0 = tx - ldx * back, lz0 = tz - ldz * back;
                auto toW = [&](float lx, float lz, float& wx, float& wz) { wx = b.x + c * lx + s * lz; wz = b.z - s * lx + c * lz; };
                float ox, oz, dx2, dz2; toW(lx0, lz0, ox, oz); toW(lx0 + ldx, lz0 + ldz, dx2, dz2); dx2 -= ox; dz2 -= oz;
                float ymid = (b.y0 + b.y1) * 0.5f;
                Vec3 o(ox, ymid, oz), d = normalize(Vec3(dx2, 0.0f, dz2)), hit;
                ++tested;
                if (raycastWorld(w, o, d, 10.0f, hit)) ++blocked;
                {   // metodo antigo (amostragem a cada 0,4 m) so para comparar
                    bool oldHit = false;
                    for (float t = 0.4f; t <= 10.0f && !oldHit; t += 0.4f) {
                        Vec3 q = o + d * t; float ddx = q.x - b.x, ddz = q.z - b.z;
                        float lx = c * ddx - s * ddz, lz = s * ddx + c * ddz;
                        if (std::fabs(lx) < b.hx && std::fabs(lz) < b.hz) oldHit = true;
                    }
                    if (oldHit) ++oldBlocked;
                }
            }
        }
        std::printf("[21] paredes finas testadas=%d (%d raios): barraram %d (%.1f%%) | metodo antigo barraria so %d (%.1f%%)\n", thin, tested, blocked, tested ? 100.0f * blocked / tested : 0.0f, oldBlocked, tested ? 100.0f * oldBlocked / tested : 0.0f);
        CHECK(tested > 50 && blocked >= tested * 995 / 1000, "bala atravessou parede");
        // fim a fim: jogador de um lado da parede, bot do outro -> dano zero
        Player pl; Vec3 sp = w.demoCenter(); pl.reset(sp);
        for (size_t bi = 0; bi < w.boxes().size() && shotTested < 12; bi += 7) {
            const BoxCollider& b = w.boxes()[bi];
            if (std::min(b.hx, b.hz) > 0.45f || b.y1 - b.y0 < 1.8f) continue;
            bool alongX = b.hx < b.hz; float c = std::cos(b.yaw), s = std::sin(b.yaw);
            auto toW = [&](float lx, float lz, Vec3& r) { r = Vec3(b.x + c * lx + s * lz, 0, b.z - s * lx + c * lz); };
            Vec3 pa, pb; toW(alongX ? -3.0f : 0.0f, alongX ? 0.0f : -3.0f, pa); toW(alongX ? 3.0f : 0.0f, alongX ? 0.0f : 3.0f, pb);
            pa.y = w.groundHeight(pa.x, pa.z); pb.y = w.groundHeight(pb.x, pb.z);
            if (std::fabs(pa.y - pb.y) > 0.5f || std::fabs(pa.y + 1.0f - (b.y0 + b.y1) * 0.5f) > 3.0f) continue;
            Match m; m.init(w, true); m.phase = Phase::Playing; m.spawnBots(sp, w); m.botsFrozen = true; m.botDamageScale = 0.0f; m.botRespawn = false;
            for (size_t i = 1; i < m.bots.size(); ++i) { m.bots[i].alive = false; m.bots[i].respawnT = 1e9f; }
            m.bots[0].body.reset(pb); m.bots[0].alive = true; m.bots[0].health = 100.0f;
            pl.reset(pa); m.weapon[0] = kRifle; m.mag[0] = 30; m.current = 0;
            Vec3 eye = pa + Vec3(0, 1.6f, 0), tgt = pb + Vec3(0, 1.25f, 0);
            Vec3 dir = normalize(tgt - eye);
            TouchState f; f.fire = true;
            for (int i = 0; i < 90 && !m.firedNow; ++i) m.update(1 / 600.f, f, 0, eye, dir, eye, pl, w);
            ++shotTested; if (m.bots[0].health >= 99.9f) ++shotBlocked;
        }
        std::printf("[21b] tiro do jogador contra bot atras de parede: %d casos, %d sem dano\n", shotTested, shotBlocked);
        CHECK(shotTested >= 3 && shotBlocked == shotTested, "tiro atravessou parede ate o bot");
    }
    {   // [22] rede: servidor Node real em 127.0.0.1 + 4 clientes
        const int port = 17777;
        std::system("pkill -f 'server.js --port 17777' 2>/dev/null; sleep 0.2");
        std::string cmd = "cd " + std::string(getenv("BR_SERVER_DIR") ? getenv("BR_SERVER_DIR") : "../../server") + " && (node server.js --port 17777 --max 3 > /tmp/rufire_srv.log 2>&1 & echo $! > /tmp/rufire_srv.pid)";
        std::system(cmd.c_str());
        std::this_thread::sleep_for(std::chrono::milliseconds(700));
        NetClient a, b, c, d;
        auto pump = [&](float sec) { for (float t = 0; t < sec; t += 1.0f / 60.0f) { a.update(1 / 60.f); b.update(1 / 60.f); c.update(1 / 60.f); d.update(1 / 60.f); std::this_thread::sleep_for(std::chrono::milliseconds(16)); } };
        auto drain = [&](NetClient& n, std::vector<NetEvent>& out) { NetEvent e; while (n.pollEvent(e)) out.push_back(e); };
        a.connect("127.0.0.1", port, "Alice"); b.connect("127.0.0.1", port, "Beto");
        pump(1.0f);
        bool conn = a.state() == NetClient::State::Connected && b.state() == NetClient::State::Connected && a.myId() != b.myId() && a.seed() == 20261212u;
        c.connect("127.0.0.1", port, "Cida"); pump(0.8f);
        d.connect("127.0.0.1", port, "Dudu"); pump(1.0f);
        bool full = c.state() == NetClient::State::Connected && d.state() == NetClient::State::Failed && d.failReason() == NetClient::kFull;
        std::printf("[22] rede: conectou a+b=%d (ids %d,%d, seed %u) | sala de 3: c entrou=%d, d barrado por sala cheia=%d\n", int(conn), a.myId(), b.myId(), a.seed(), int(c.state() == NetClient::State::Connected), int(d.state() == NetClient::State::Failed && d.failReason() == NetClient::kFull));
        CHECK(conn && full, "conexao/sala cheia");
        NetSelf sa, sb; sa.pos = Vec3(10, 2, 5); sa.yaw = 1.0f; sa.speed = 4.5f; sa.weapon = 1; sb.pos = Vec3(30, 2, 5); sb.yaw = 2.0f; sb.crouch = true; sb.weapon = 3;
        for (int i = 0; i < 30; ++i) { a.sendState(sa); b.sendState(sb); pump(0.07f); }
        NetPlayer* pa = b.player(a.myId()); NetPlayer* pb = a.player(b.myId());
        bool sync = pa && pb && std::fabs(pa->pos.x - 10) < 0.2f && std::fabs(pb->pos.x - 30) < 0.2f && pa->name == "Alice" && pb->name == "Beto" && (pb->flags & 1) && pa->weapon == 1 && std::fabs(pa->speed - 4.5f) < 0.2f;
        std::printf("[22b] estados: b ve a em x=%.1f (%s, arma %d, v %.1f) | a ve b em x=%.1f (%s, agachado=%d) | ping a=%d ms\n", pa ? pa->pos.x : -1, pa ? pa->name.c_str() : "?", pa ? pa->weapon : -9, pa ? pa->speed : 0, pb ? pb->pos.x : -1, pb ? pb->name.c_str() : "?", pb ? (pb->flags & 1) : -1, a.pingMs());
        CHECK(sync && a.pingMs() >= 0, "sincronia de estados");
        // dano: valido, acima do maximo e rapido demais
        std::vector<NetEvent> ea, eb, ec; drain(a, ea); drain(b, eb); drain(c, ec); ea.clear(); eb.clear(); ec.clear();
        a.sendHit(b.myId(), 28, false, 1); pump(0.3f);
        a.sendHit(b.myId(), 200, false, 1); pump(0.3f);      // dano impossivel: ignorado
        a.sendHit(b.myId(), 28, false, 1); a.sendHit(b.myId(), 28, false, 1); pump(0.3f);   // dois no mesmo instante: o segundo e rapido demais
        drain(b, eb);
        int nd = 0, lastHp = -1; for (auto& e : eb) if (e.type == NetEvent::Damage) { ++nd; lastHp = e.b; }
        std::printf("[22c] dano: b recebeu %d evento(s) de dano (esperado 2: o valido e o 1o da rajada; o de 200 e o 2o da rajada sao ignorados), vida final %d (esperado 44)\n", nd, lastHp);
        CHECK(nd == 2 && lastHp == 44, "validacao de dano");
        // abate: mais dois acertos de 28 (44 -> 16 -> 0), respawn cedo demais e depois do tempo
        a.sendHit(b.myId(), 28, false, 1); pump(0.25f); a.sendHit(b.myId(), 28, false, 1); pump(0.5f);
        drain(a, ea); drain(b, eb); drain(c, ec);
        auto kills = [](std::vector<NetEvent>& v) { int n = 0; for (auto& e : v) if (e.type == NetEvent::Kill) ++n; return n; };
        NetPlayer* pb2 = a.player(b.myId());
        bool deadSeen = pb2 && !pb2->alive;
        b.sendRespawn(); pump(0.6f);
        pb2 = a.player(b.myId()); bool stillDead = pb2 && !pb2->alive;
        pump(3.2f); b.sendRespawn(); pump(0.6f);
        pb2 = a.player(b.myId()); bool back = pb2 && pb2->alive && pb2->health == 100;
        std::printf("[22d] abate: eventos de abate a=%d b=%d c=%d (esperado 1 cada) | b morto no snapshot=%d | respawn cedo recusado=%d | respawn apos 3 s ok=%d\n", kills(ea), kills(eb), kills(ec), int(deadSeen), int(stillDead), int(back));
        CHECK(kills(ea) == 1 && kills(eb) == 1 && kills(ec) == 1 && deadSeen && stillDead && back, "abate/respawn");
        // tiro visual e saida
        a.sendShot(1, Vec3(1, 2, 3), Vec3(4, 5, 6)); pump(0.4f);
        ea.clear(); eb.clear(); ec.clear(); drain(b, eb);
        bool fx = false; for (auto& e : eb) if (e.type == NetEvent::ShotFx && e.a == a.myId() && std::fabs(e.p1.z - 6) < 0.01f) fx = true;
        c.disconnect(); pump(1.0f); drain(a, ea);
        bool left = false; for (auto& e : ea) if (e.type == NetEvent::Left) left = true;
        std::printf("[22e] efeito de tiro recebido=%d | saida do c avisada=%d | pacotes a: recebidos=%llu enviados=%llu\n", int(fx), int(left), (unsigned long long)a.packetsIn(), (unsigned long long)a.packetsOut());
        CHECK(fx && left, "tiro visual/saida");
        // servidor inexistente: falha por tempo esgotado (tempo simulado)
        NetClient e; e.connect("127.0.0.1", 17999, "X"); for (int i = 0; i < 80 && e.state() == NetClient::State::Connecting; ++i) e.update(0.1f);
        std::printf("[22f] servidor inexistente: estado=falhou(%d) motivo=timeout(%d)\n", int(e.state() == NetClient::State::Failed), int(e.failReason() == NetClient::kTimeout));
        CHECK(e.state() == NetClient::State::Failed && e.failReason() == NetClient::kTimeout, "timeout de conexao");
        a.disconnect(); b.disconnect();
        std::system("kill $(cat /tmp/rufire_srv.pid) 2>/dev/null");
    }
    {   // [23] partida online (Match sem rede): jogador remoto, acerto relatado, dano do servidor, respawn
        Match m; Player pl;
        m.beginOnline(w, kRifle, kNoWeapon, pl, 777u);
        bool okBegin = m.online && !m.botsEnabled && m.bots.empty() && m.phase == Phase::Playing && std::fabs(m.respawnDelay - 3.4f) < 1e-3f && m.health == 100.0f;
        Bot* rb = m.remoteBot(5, true);
        bool okRemote = rb && rb->remote && rb->netId == 5 && m.remoteBot(5, false) == rb && m.remoteBot(9, false) == nullptr;
        // coloca o jogador remoto a 15 m na frente do jogador, em campo aberto, e atira
        Vec3 pp = pl.pos; float gx = pp.x + 15.0f, gz = pp.z;
        rb->alive = true; rb->health = 100.0f; rb->body.reset(Vec3(gx, w.groundHeight(gx, gz), gz)); rb->netAi = AnimInput();
        Vec3 eye = pp + Vec3(0, 1.6f, 0), tgt = rb->body.pos + Vec3(0, 1.25f, 0), dir = normalize(tgt - eye);
        m.weapon[0] = kRifle; m.mag[0] = 30; m.current = 0;
        TouchState f; f.fire = true;
        for (int i = 0; i < 120 && m.netHits.empty(); ++i) m.update(1 / 120.f, f, 0, eye, dir, eye, pl, w);
        bool okHit = !m.netHits.empty() && m.netHits[0].netId == 5 && m.netHits[0].dmg > 0 && m.netHits[0].weapon == kRifle;
        const int hitDmg = okHit ? m.netHits[0].dmg : 0;
        float hpLocal = rb->health;
        bool okPred = hpLocal >= 1.0f && hpLocal < 100.0f && rb->alive;   // vida so prevista; quem manda e o servidor
        // dano vindo do servidor + morte + renascer so depois de 3,4 s
        m.applyServerDamage(40.0f, "Ana");
        bool okDmg = m.health == 40.0f && m.phase == Phase::Playing;
        m.applyServerDamage(0.0f, "Ana");
        bool okDead = m.phase == Phase::Dead && m.health == 0.0f;
        TouchState jmp; jmp.jump = true;
        for (int i = 0; i < 60; ++i) m.update(1 / 30.f, jmp, 0, eye, dir, eye, pl, w);   // 2 s: ainda morto
        bool stillDead = m.phase == Phase::Dead;
        for (int i = 0; i < 60; ++i) m.update(1 / 30.f, jmp, 0, eye, dir, eye, pl, w);   // 4 s: renasce
        bool okResp = m.phase == Phase::Playing && m.health == 100.0f;
        // jogador remoto marcado como ausente nao leva tiro
        rb->gone = true; rb->alive = false; m.netHits.clear();
        for (int i = 0; i < 60; ++i) m.update(1 / 120.f, f, 0, eye, dir, eye, pl, w);
        bool okGone = m.netHits.empty();
        // nova partida offline limpa o estado online
        m.initWithLoadout(w, kRifle, kNoWeapon, 3);
        bool okReset = !m.online && m.botsEnabled && std::fabs(m.respawnDelay - 1.2f) < 1e-3f && m.bots.empty();
        std::printf("[23] online: inicio=%d remoto=%d acerto relatado=%d (dano %d) vida prevista=%d dano do servidor=%d morte=%d morto aos 2s=%d renasce aos 4s=%d ausente sem tiro=%d reset offline=%d\n",
                    int(okBegin), int(okRemote), int(okHit), hitDmg, int(okPred), int(okDmg), int(okDead), int(stillDead), int(okResp), int(okGone), int(okReset));
        CHECK(okBegin && okRemote && okHit && okPred && okDmg && okDead && stillDead && okResp && okGone && okReset, "partida online");
    }
    std::printf(fails ? "RESULTADO: %d FALHAS\n" : "RESULTADO: tudo ok\n", fails);
    return fails ? 1 : 0;
}
