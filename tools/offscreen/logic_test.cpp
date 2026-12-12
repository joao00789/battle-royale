// Testes de logica (sem GPU): colisao com pedras/casas/troncos, entrada pelo vao sem porta, piso plano sob as casas, camera.
#include <cmath>
#include <cstdio>
#include "camera/OrbitCamera.h"
#include "player/Player.h"
#include "world/World.h"

using namespace br;
static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++fails; std::printf("FALHOU: "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void walkTo(Player& p, const World& w, float tx, float tz, float seconds, bool run = false) {
    for (float t = 0; t < seconds; t += 1.0f / 60.0f) {
        float dx = tx - p.pos.x, dz = tz - p.pos.z, d = std::sqrt(dx * dx + dz * dz);
        if (d < 0.05f) break;
        p.update(1.0f / 60.0f, dx / d, -dz / d, 0.0f, false, run, w);  // camYaw=0: frente = -z
    }
}

int main() {
    World w;
    w.generate(20261212u);
    std::printf("props=%zu circulos=%zu caixas=%zu vilas=%zu loot=%zu\n", w.props().size(), w.circles().size(), w.boxes().size(), w.villages().size(), w.lootSpots().size());

    // 1) pedras: andar direto para o centro de cada pedra nao pode entrar nela
    int rocksTested = 0, rockBad = 0;
    for (const Placement& pr : w.props()) {
        if (pr.category != kRock || pr.scale < 0.69f || pr.scale < 0.0f) continue;
        if (++rocksTested > 200) break;
        Player p; p.reset(Vec3(pr.pos.x + 5.0f, World::height(pr.pos.x + 5.0f, pr.pos.z), pr.pos.z));
        if (World::height(p.pos.x, p.pos.z) < 0.5f) continue;
        walkTo(p, w, pr.pos.x, pr.pos.z, 4.0f);
        // distancia ao centro de qualquer circulo colisor desse local deve respeitar r + raio do jogador
        for (const CircleCollider& c : w.circles()) {
            if (std::fabs(c.x - pr.pos.x) > 4.0f || std::fabs(c.z - pr.pos.z) > 4.0f) continue;
            float d = std::hypot(p.pos.x - c.x, p.pos.z - c.z);
            if (p.pos.y + Player::kHeight >= c.y0 && p.pos.y <= c.y1 && d < c.r + Player::kRadius - 0.06f) { ++rockBad; break; }
        }
    }
    CHECK(rockBad == 0, "%d de %d pedras: jogador entrou no colisor", rockBad, rocksTested);
    std::printf("pedras testadas: %d, invasoes: %d\n", rocksTested, rockBad);

    // 2) casas: entrar pelo vao, e nao atravessar a parede
    int houses = 0, enterOk = 0, wallBad = 0, padBad = 0;
    for (size_t i = 0; i < w.props().size(); ++i) {
        const Placement& pr = w.props()[i];
        if (pr.category != kHouse) continue;
        ++houses;
        const float hw = kHouseHalfW[pr.variant], hd = kHouseHalfD[pr.variant];
        const float c = std::cos(pr.yaw), s = std::sin(pr.yaw);
        auto toWorld = [&](float lx, float lz, float& wx, float& wz) { wx = pr.pos.x + c * lx + s * lz; wz = pr.pos.z - s * lx + c * lz; };
        // piso plano: altura em varios pontos do interior igual (cm)
        float hRef = World::height(pr.pos.x, pr.pos.z);
        for (int k = 0; k < 6; ++k) {
            float lx = (k % 3 - 1) * hw * 0.6f, lz = (k / 3 ? 1 : -1) * hd * 0.6f, wx, wz;
            toWorld(lx, lz, wx, wz);
            if (std::fabs(World::height(wx, wz) - hRef) > 0.02f) { ++padBad; break; }
        }
        // entrada: comeca 3 m na frente do vao, anda ate o centro da casa
        float sx, sz, cx, cz;
        toWorld(0.0f, hd + 3.0f, sx, sz);
        toWorld(0.0f, 0.0f, cx, cz);
        Player p; p.reset(Vec3(sx, World::height(sx, sz), sz));
        walkTo(p, w, cx, cz, 6.0f);
        float lx = c * (p.pos.x - pr.pos.x) - s * (p.pos.z - pr.pos.z), lz = s * (p.pos.x - pr.pos.x) + c * (p.pos.z - pr.pos.z);
        if (std::fabs(lx) < hw - 0.3f && std::fabs(lz) < hd - 0.3f) ++enterOk;
        // parede: tenta atravessar a parede lateral esquerda por fora
        float ox, oz, tx2, tz2;
        toWorld(-hw - 3.0f, 0.0f, ox, oz);
        toWorld(0.0f, 0.0f, tx2, tz2);
        Player q; q.reset(Vec3(ox, World::height(ox, oz), oz));
        walkTo(q, w, tx2, tz2, 5.0f);
        float qlx = c * (q.pos.x - pr.pos.x) - s * (q.pos.z - pr.pos.z);
        if (qlx > -hw + 0.1f) ++wallBad;
    }
    CHECK(enterOk == houses, "so %d de %d casas permitem entrar pelo vao", enterOk, houses);
    CHECK(wallBad == 0, "%d casas deixaram atravessar a parede", wallBad);
    CHECK(padBad == 0, "%d casas com piso desnivelado", padBad);
    std::printf("casas: %d | entram pelo vao: %d | atravessaram parede: %d | piso desnivelado: %d\n", houses, enterOk, wallBad, padBad);

    // 3) camera: jogador dentro da casa, camera "atras" da parede e puxada para dentro
    for (const Placement& pr : w.props()) {
        if (pr.category != kHouse) continue;
        float hd = kHouseHalfD[pr.variant];
        float c = std::cos(pr.yaw), s = std::sin(pr.yaw);
        Vec3 target(pr.pos.x + s * 0.0f, pr.pos.y + 1.7f, pr.pos.z);
        Vec3 cam(pr.pos.x - s * (hd + 5.0f), pr.pos.y + 3.0f, pr.pos.z - c * (hd + 5.0f));  // fora, atras da parede dos fundos
        Vec3 before = cam;
        w.clipCamera(target, cam);
        float dBefore = std::hypot(before.x - target.x, before.z - target.z), dAfter = std::hypot(cam.x - target.x, cam.z - target.z);
        CHECK(dAfter < dBefore - 1.0f && dAfter < hd + 0.5f, "camera nao foi puxada para dentro (antes %.1f depois %.1f)", dBefore, dAfter);
        std::printf("camera: %.1f m -> %.1f m (parede dos fundos a %.1f m)\n", dBefore, dAfter, hd);
        break;
    }

    // 4) tamanho do mapa e agua
    std::printf("mapa: %.0f m x %.0f m (antes 640 x 640)\n", World::kSize, World::kSize);
    CHECK(World::height(World::kSize * 0.49f, 0) < -1.0f, "borda do mapa deveria ser mar");

    std::printf(fails ? "\n%d TESTE(S) FALHARAM\n" : "\nTodos os testes de logica passaram\n", fails);
    return fails ? 1 : 0;
}
