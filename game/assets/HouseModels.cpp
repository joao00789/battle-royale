#include <algorithm>
#include <cmath>
#include "assets/ModelParts.h"
#include "world/HouseSpec.h"

namespace br {
namespace models {

// Casa enteravel: paredes com espessura, vao de porta ABERTO (sem folha), piso de tabuas, teto/telhado fechado de duas aguas
// (empenas nas pontas), janelas, chamine e caixas de loot dentro. Origem: centro da casa, y = terreno aplainado.
MeshData houseL();

MeshData house(int v) {
    if (v == 3) return houseL();
    Builder b;
    const HouseSpec& sp = kHouses[v];
    const float hw = sp.hw, hd = sp.hd, wallH = sp.wallH, T = kWallT, dw = sp.doorW * 0.5f, doorH = sp.doorH;
    const Vec3 plaster[3] = {C(0.99f, 0.93f, 0.80f), C(0.88f, 0.95f, 0.98f), C(0.82f, 0.62f, 0.42f)};
    const Vec3 roofC[3] = {C(0.86f, 0.34f, 0.26f), C(0.28f, 0.56f, 0.72f), C(0.84f, 0.54f, 0.26f)};
    const Vec3 wood = C(0.46f, 0.30f, 0.20f), woodDark = C(0.30f, 0.20f, 0.14f), stone = C(0.66f, 0.64f, 0.62f), white = C(0.98f, 0.97f, 0.93f);
    const Vec3 glass = C(0.45f, 0.72f, 0.90f), floorA = C(0.80f, 0.60f, 0.38f), floorB = C(0.72f, 0.52f, 0.32f);

    // quadrilatero/triangulo com a face voltada para 'out' (evita erro de sentido dos triangulos)
    auto Q = [&](Vec3 a, Vec3 bb, Vec3 c, Vec3 d, const Vec3& col, const Vec3& out) {
        if (dot(cross(bb - a, c - a), out) < 0) b.flatQuad(a, d, c, bb, col); else b.flatQuad(a, bb, c, d, col);
    };
    auto Tr = [&](Vec3 a, Vec3 bb, Vec3 c, const Vec3& col, const Vec3& out) {
        if (dot(cross(bb - a, c - a), out) < 0) b.flatTri(a, c, bb, col); else b.flatTri(a, bb, c, col);
    };

    // fundacao: desce ate esconder qualquer desnivel
    b.box(Vec3(-hw - 0.15f, -3.0f, -hd - 0.15f), Vec3(hw + 0.15f, 0.0f, hd + 0.15f), stone, stone * 1.05f);
    // piso interno de tabuas
    {
        const int planks = 8;
        float x0 = -hw + T, x1 = hw - T, step = (x1 - x0) / float(planks);
        for (int i = 0; i < planks; ++i)
            b.box(Vec3(x0 + step * float(i), 0.0f, -hd + T), Vec3(x0 + step * float(i + 1), kFloorTop, hd), floorA * (i % 2 ? 1.0f : 0.92f), (i % 2) ? floorA : floorB);
    }
    // paredes (caixas fechadas: faces externas e internas)
    const Vec3 P = plaster[v];
    b.box(Vec3(-hw, kFloorTop, -hd), Vec3(hw, wallH, -hd + T), P, P);                          // fundo
    b.box(Vec3(-hw, kFloorTop, -hd + T), Vec3(-hw + T, wallH, hd), P, P);                      // esquerda
    b.box(Vec3(hw - T, kFloorTop, -hd + T), Vec3(hw, wallH, hd), P, P);                        // direita
    b.box(Vec3(-hw, kFloorTop, hd - T), Vec3(-dw, wallH, hd), P, P);                           // frente, lado esquerdo da porta
    b.box(Vec3(dw, kFloorTop, hd - T), Vec3(hw, wallH, hd), P, P);                             // frente, lado direito
    b.box(Vec3(-dw, doorH, hd - T), Vec3(dw, wallH, hd), P, P);                                // verga acima da porta
    // moldura do vao (madeira) e degrau de pedra
    b.box(Vec3(-dw - 0.10f, kFloorTop, hd - T - 0.03f), Vec3(-dw, doorH, hd + 0.07f), wood, wood);
    b.box(Vec3(dw, kFloorTop, hd - T - 0.03f), Vec3(dw + 0.10f, doorH, hd + 0.07f), wood, wood);
    b.box(Vec3(-dw - 0.10f, doorH - 0.02f, hd - T - 0.03f), Vec3(dw + 0.10f, doorH + 0.14f, hd + 0.08f), wood, wood);
    b.box(Vec3(-dw - 0.25f, 0.0f, hd), Vec3(dw + 0.25f, kFloorTop, hd + 0.75f), stone, stone * 1.08f);
    // estrutura de madeira aparente: pilares de canto e vigas
    const float p = 0.13f;
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sz = -1; sz <= 1; sz += 2)
            b.box(Vec3(float(sx) * hw - p, kFloorTop, float(sz) * hd - p), Vec3(float(sx) * hw + p, wallH, float(sz) * hd + p), wood, wood);
    b.box(Vec3(-hw - 0.06f, wallH - 0.24f, hd - 0.05f), Vec3(hw + 0.06f, wallH - 0.06f, hd + 0.07f), wood, wood);
    b.box(Vec3(-hw - 0.06f, wallH - 0.24f, -hd - 0.07f), Vec3(hw + 0.06f, wallH - 0.06f, -hd + 0.05f), wood, wood);
    b.box(Vec3(hw - 0.05f, wallH - 0.24f, -hd), Vec3(hw + 0.07f, wallH - 0.06f, hd), wood, wood);
    b.box(Vec3(-hw - 0.07f, wallH - 0.24f, -hd), Vec3(-hw + 0.05f, wallH - 0.06f, hd), wood, wood);
    if (v == 2)  // cabana de tabuas
        for (int k = 0; k < 4; ++k) {
            float y = 0.8f + float(k) * 0.45f;
            b.box(Vec3(-hw - 0.03f, y, -hd - 0.04f), Vec3(-dw - 0.12f, y + 0.07f, -hd), wood * 0.85f, wood);
        }

    // ---- telhado de duas aguas, fechado: topo em fileiras de telhas, fundo de madeira (teto), laterais e empenas ----
    const float ov = 0.6f, th = 0.16f, eaveY = wallH - 0.08f, ridgeY = wallH + hd * 0.85f;
    const float xl = -hw - ov, xr = hw + ov, zf = hd + ov, rise = ridgeY - eaveY;
    (void)rise;
    const int rows = 5;
    for (int r = 0; r < rows; ++r) {
        float t0 = float(r) / float(rows), t1 = float(r + 1) / float(rows);
        Vec3 col = roofC[v] * ((r % 2 == 0) ? 1.0f : 0.90f);
        auto pf = [&](float x, float t) { return Vec3(x, lerpf(eaveY, ridgeY, t), lerpf(zf, 0.0f, t)); };
        auto pb = [&](float x, float t) { return Vec3(x, lerpf(eaveY, ridgeY, t), lerpf(-zf, 0.0f, t)); };
        Q(pf(xl, t0), pf(xr, t0), pf(xr, t1), pf(xl, t1), col, Vec3(0, 1, 0.8f));
        Q(pb(xl, t0), pb(xr, t0), pb(xr, t1), pb(xl, t1), col * 0.96f, Vec3(0, 1, -0.8f));
    }
    const Vec3 dY(0, th, 0);
    // fundo do telhado (teto visto de dentro)
    Q(Vec3(xl, eaveY, zf) - dY, Vec3(xr, eaveY, zf) - dY, Vec3(xr, ridgeY, 0) - dY, Vec3(xl, ridgeY, 0) - dY, woodDark * 1.3f, Vec3(0, -1, -0.8f));
    Q(Vec3(xl, eaveY, -zf) - dY, Vec3(xr, eaveY, -zf) - dY, Vec3(xr, ridgeY, 0) - dY, Vec3(xl, ridgeY, 0) - dY, woodDark * 1.3f, Vec3(0, -1, 0.8f));
    // beirais (frente e fundo) e pontas laterais
    Q(Vec3(xl, eaveY - th, zf), Vec3(xr, eaveY - th, zf), Vec3(xr, eaveY, zf), Vec3(xl, eaveY, zf), wood, Vec3(0, 0, 1));
    Q(Vec3(xl, eaveY - th, -zf), Vec3(xr, eaveY - th, -zf), Vec3(xr, eaveY, -zf), Vec3(xl, eaveY, -zf), wood, Vec3(0, 0, -1));
    for (int sx = -1; sx <= 1; sx += 2) {
        float x = sx > 0 ? xr : xl;
        Vec3 out(float(sx), 0, 0);
        Q(Vec3(x, eaveY - th, zf), Vec3(x, eaveY, zf), Vec3(x, ridgeY, 0), Vec3(x, ridgeY - th, 0), wood * 1.05f, out);
        Q(Vec3(x, eaveY - th, -zf), Vec3(x, eaveY, -zf), Vec3(x, ridgeY, 0), Vec3(x, ridgeY - th, 0), wood * 1.05f, out);
        // empena (parede triangular nas pontas), face externa e interna
        float apex = ridgeY - th - 0.02f;
        float xo = sx > 0 ? hw : -hw, xi = sx > 0 ? hw - T : -hw + T;
        Tr(Vec3(xo, wallH - 0.1f, -hd), Vec3(xo, wallH - 0.1f, hd), Vec3(xo, apex, 0), P * (sx > 0 ? 0.97f : 0.9f), out);
        Tr(Vec3(xi, wallH - 0.1f, -hd), Vec3(xi, wallH - 0.1f, hd), Vec3(xi, apex, 0), P * 0.95f, out * -1.0f);
    }
    // cumeeira e chamine
    b.box(Vec3(xl, ridgeY - 0.04f, -0.16f), Vec3(xr, ridgeY + 0.14f, 0.16f), roofC[v] * 0.8f, roofC[v] * 0.9f);
    {
        float cx = hw * 0.45f, cz = -hd * 0.45f;
        b.box(Vec3(cx - 0.4f, wallH - 0.6f, cz - 0.4f), Vec3(cx + 0.4f, ridgeY + 0.9f, cz + 0.4f), C(0.66f, 0.40f, 0.32f), C(0.42f, 0.26f, 0.22f));
        b.box(Vec3(cx - 0.48f, ridgeY + 0.9f, cz - 0.48f), Vec3(cx + 0.48f, ridgeY + 1.05f, cz + 0.48f), stone * 0.9f, stone);
    }

    // ---- janelas: moldura, vidro (fora e dentro), cruz, persianas e jardineira ----
    struct Face { Vec3 U, N; };
    auto window = [&](const Vec3& wallPoint, const Face& f, float cu, float cy) {
        // caixa em coordenadas da janela: u (ao longo da parede), y, n (para fora)
        auto wbox = [&](float u0, float y0, float n0, float u1, float y1, float n1, const Vec3& cs, const Vec3& ct) {
            Vec3 a = wallPoint + f.U * u0 + Vec3(0, y0, 0) + f.N * n0, c = wallPoint + f.U * u1 + Vec3(0, y1, 0) + f.N * n1;
            b.box(Vec3(std::min(a.x, c.x), std::min(a.y, c.y), std::min(a.z, c.z)), Vec3(std::max(a.x, c.x), std::max(a.y, c.y), std::max(a.z, c.z)), cs, ct);
        };
        const float hx = 0.42f, hy = 0.42f;
        wbox(cu - hx - 0.07f, cy - hy - 0.07f, -0.01f, cu + hx + 0.07f, cy + hy + 0.07f, 0.05f, white, white);   // moldura
        wbox(cu - hx, cy - hy, 0.0f, cu + hx, cy + hy, 0.08f, glass, glass * 1.15f);                               // vidro (fora)
        wbox(cu - hx, cy - hy, -T - 0.08f, cu + hx, cy + hy, -T, glass, glass * 1.1f);                             // vidro (dentro)
        wbox(cu - 0.025f, cy - hy, 0.0f, cu + 0.025f, cy + hy, 0.11f, white, white);
        wbox(cu - hx, cy - 0.025f, 0.0f, cu + hx, cy + 0.025f, 0.11f, white, white);
        for (int s = -1; s <= 1; s += 2) {
            float off = float(s) * (hx + 0.27f);
            wbox(cu + off - 0.19f, cy - hy, 0.0f, cu + off + 0.19f, cy + hy, 0.06f, roofC[v] * 0.95f, roofC[v]);
        }
        wbox(cu - hx - 0.05f, cy - hy - 0.28f, 0.0f, cu + hx + 0.05f, cy - hy - 0.08f, 0.28f, wood, wood);       // jardineira
        const Vec3 petal[3] = {C(1.0f, 0.55f, 0.70f), C(1.0f, 0.85f, 0.30f), C(0.98f, 0.98f, 0.95f)};
        for (int k = 0; k < 5; ++k) {
            float u = cu + (float(k) / 4.0f - 0.5f) * 2.0f * (hx - 0.05f);
            wbox(u - 0.07f, cy - hy - 0.08f, 0.07f, u + 0.07f, cy - hy + 0.12f, 0.21f, petal[k % 3], petal[k % 3]);
        }
    };
    const Face fz{Vec3(1, 0, 0), Vec3(0, 0, 1)}, fbz{Vec3(-1, 0, 0), Vec3(0, 0, -1)}, fx{Vec3(0, 0, -1), Vec3(1, 0, 0)}, fnx{Vec3(0, 0, 1), Vec3(-1, 0, 0)};
    const float wy = 1.55f;
    window(Vec3(0, 0, hd), fz, -(hw + dw) * 0.5f, wy);
    window(Vec3(0, 0, hd), fz, (hw + dw) * 0.5f, wy);
    window(Vec3(0, 0, -hd), fbz, 0.0f, wy);
    window(Vec3(hw, 0, 0), fx, 0.0f, wy);
    window(Vec3(-hw, 0, 0), fnx, 0.0f, wy);

    // ---- caixas de loot (armas e equipamentos) ----
    for (int i = 0; i < kLootPerHouse; ++i) {
        float lx, lz;
        houseLootLocal(v, i, lx, lz);
        b.box(Vec3(lx - 0.34f, kFloorTop, lz - 0.34f), Vec3(lx + 0.34f, 0.62f, lz + 0.34f), C(0.52f, 0.36f, 0.22f), C(0.62f, 0.45f, 0.28f));
        b.box(Vec3(lx - 0.36f, 0.50f, lz - 0.36f), Vec3(lx + 0.36f, 0.62f, lz + 0.36f), woodDark, C(0.48f, 0.34f, 0.22f));
        b.box(Vec3(lx - 0.355f, kFloorTop, lz - 0.05f), Vec3(lx + 0.355f, 0.62f, lz + 0.05f), C(0.22f, 0.22f, 0.26f), C(0.28f, 0.28f, 0.32f));
    }
    return b.data;
}

// Casa em L: duas alas de teto plano com mureta, paredes em duas cores (base turquesa, topo laranja), portas abertas,
// janelas vazadas com vidro, um quartinho no telhado. Mesma geometria usada pela colisao (lhouse::geom()).
MeshData houseL() {
    using namespace lhouse;
    Builder b;
    const float wallH = 3.2f, T = kWallT, slabT = 0.22f, bandY = 1.35f;
    const Vec3 teal = C(0.34f, 0.72f, 0.70f), tealTop = C(0.28f, 0.60f, 0.60f), orange = C(0.95f, 0.64f, 0.44f), orangeTop = C(0.98f, 0.72f, 0.52f);
    const Vec3 slab = C(0.66f, 0.54f, 0.48f), slabTop = C(0.74f, 0.60f, 0.52f), stone = C(0.66f, 0.64f, 0.62f);
    const Vec3 wood = C(0.46f, 0.30f, 0.20f), glass = C(0.48f, 0.76f, 0.92f), floorA = C(0.80f, 0.60f, 0.38f), floorB = C(0.72f, 0.52f, 0.32f);

    // fundacao (some qualquer desnivel do terreno)
    b.box(Vec3(-W - 0.15f, -3.0f, -D - 0.15f), Vec3(W + 0.15f, 0.0f, kAz1 + 0.15f), stone, stone * 1.05f);
    b.box(Vec3(-W - 0.15f, -3.0f, kAz1), Vec3(kBx1 + 0.15f, 0.0f, D + 0.15f), stone, stone * 1.05f);
    // piso de tabuas
    auto floorRect = [&](float x0, float z0, float x1, float z1) {
        int n = std::max(1, int((x1 - x0) / 1.0f));
        float st = (x1 - x0) / float(n);
        for (int i = 0; i < n; ++i)
            b.box(Vec3(x0 + st * float(i), 0.0f, z0), Vec3(x0 + st * float(i + 1), kFloorTop, z1), floorA * (i % 2 ? 1.0f : 0.92f), (i % 2) ? floorA : floorB);
    };
    floorRect(-W + T, -D + T, W - T, kAz1 - T);
    floorRect(-W + T, kAz1 - T, kBx1 - T, D - T);

    // paredes (pedacos cheios + peitoris + vergas), duas cores
    for (const Box& p : geom().model) {
        float y0 = std::max(p.y0, kFloorTop);
        if (p.y1 <= bandY) b.box(Vec3(p.x0, y0, p.z0), Vec3(p.x1, p.y1, p.z1), teal, tealTop);
        else if (y0 >= bandY) b.box(Vec3(p.x0, y0, p.z0), Vec3(p.x1, p.y1, p.z1), orange, orangeTop);
        else {
            b.box(Vec3(p.x0, y0, p.z0), Vec3(p.x1, bandY, p.z1), teal, tealTop);
            b.box(Vec3(p.x0, bandY, p.z0), Vec3(p.x1, p.y1, p.z1), orange, orangeTop);
        }
    }
    // vidros nas janelas e batentes de madeira nas portas
    for (const Run& r : runs())
        for (const Opening& o : r.open) {
            float lc = r.line + r.inward * T * 0.5f, g = 0.03f;
            if (!o.door) {
                if (r.alongX) b.box(Vec3(o.c - o.hw, o.y0, lc - g), Vec3(o.c + o.hw, o.y1, lc + g), glass, glass * 1.1f);
                else b.box(Vec3(lc - g, o.y0, o.c - o.hw), Vec3(lc + g, o.y1, o.c + o.hw), glass, glass * 1.1f);
            } else if (r.alongX) {
                float zo = r.line - r.inward * 0.0f;
                b.box(Vec3(o.c - o.hw - 0.12f, kFloorTop, zo - 0.04f), Vec3(o.c - o.hw, o.y1, zo + 0.14f), wood, wood);
                b.box(Vec3(o.c + o.hw, kFloorTop, zo - 0.04f), Vec3(o.c + o.hw + 0.12f, o.y1, zo + 0.14f), wood, wood);
                b.box(Vec3(o.c - o.hw - 0.12f, o.y1, zo - 0.04f), Vec3(o.c + o.hw + 0.12f, o.y1 + 0.14f, zo + 0.14f), wood, wood);
                b.box(Vec3(o.c - o.hw - 0.2f, 0.0f, zo), Vec3(o.c + o.hw + 0.2f, kFloorTop, zo + 0.8f), stone, stone * 1.08f);  // soleira
            }
        }

    // lajes planas de cobertura + mureta (platibanda) no perimetro
    const Vec3 slabSide = slab, parapet_c = orange;
    b.box(Vec3(-W, wallH, -D), Vec3(W, wallH + slabT, kAz1), slabSide, slabTop);
    b.box(Vec3(-W, wallH, kAz1), Vec3(kBx1, wallH + slabT, D), slabSide, slabTop);
    for (const Box& p : parapet())
        b.box(Vec3(p.x0, p.y0, p.z0), Vec3(p.x1, p.y1, p.z1), parapet_c, orangeTop * 0.95f);
    // escada externa de concreto ate o telhado (o ultimo degrau e o patamar, nivelado com a laje)
    for (int i = 1; i <= kStairN; ++i) {
        float zhi = kStairZ0 - float(i - 1) * kStairRun, zlo = (i == kStairN) ? kStairLandEnd : kStairZ0 - float(i) * kStairRun;
        b.box(Vec3(W, -2.5f, zlo), Vec3(kStairX1, float(i) * kStairH, zhi), C(0.70f, 0.66f, 0.62f), C(0.80f, 0.76f, 0.70f));
    }
    // quartinho sobre o telhado da ala dos fundos, com a porta aberta para a frente
    {
        const float x0 = 1.0f, x1 = 5.0f, z0 = -5.3f, z1 = -2.1f, base = wallH + slabT, h = 2.6f, dx0 = 2.5f, dx1 = 3.7f, dh = 2.0f;
        for (const Box& w : roomWalls()) b.box(Vec3(w.x0, base + w.y0, w.z0), Vec3(w.x1, base + w.y1, w.z1), orange * 0.97f, orangeTop);
        b.box(Vec3(dx0, base + dh, z1 - 0.25f), Vec3(dx1, base + h, z1), orange * 0.97f, orangeTop);                    // verga
        b.box(Vec3(x0 - 0.1f, base + h, z0 - 0.1f), Vec3(x1 + 0.1f, base + h + 0.2f, z1 + 0.1f), slab, slabTop);        // laje do quartinho
    }
    // caixas de loot
    for (int i = 0; i < kLootPerHouse; ++i) {
        float lx, lz;
        houseLootLocal(3, i, lx, lz);
        b.box(Vec3(lx - 0.34f, kFloorTop, lz - 0.34f), Vec3(lx + 0.34f, 0.62f, lz + 0.34f), C(0.52f, 0.36f, 0.22f), C(0.62f, 0.45f, 0.28f));
        b.box(Vec3(lx - 0.36f, 0.50f, lz - 0.36f), Vec3(lx + 0.36f, 0.62f, lz + 0.36f), C(0.30f, 0.20f, 0.14f), C(0.48f, 0.34f, 0.22f));
        b.box(Vec3(lx - 0.355f, kFloorTop, lz - 0.05f), Vec3(lx + 0.355f, 0.62f, lz + 0.05f), C(0.22f, 0.22f, 0.26f), C(0.28f, 0.28f, 0.32f));
    }
    return b.data;
}

}  // namespace models
}  // namespace br
