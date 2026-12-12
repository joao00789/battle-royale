#include "world/MapEdit.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "math/Math.h"
#include "world/World.h"

namespace br {
namespace mapedit {

namespace {
constexpr int kV = 513;           // vertices por lado (mesma grade de 2,5 m do terreno)
constexpr float kCell = 2.5f, kHalf = 640.0f;
std::vector<float> g_base, g_delta;
std::vector<uint8_t> g_paint;
std::vector<Op> g_ops;
const char* kNames[kToolCount] = {"SUBIR", "BAIXAR", "MONTANHA", "APLANAR", "SUAVIZAR", "GRAMA", "AREIA", "ROCHA", "TRILHA", "LIMPAR_COR"};

inline float vpos(int i) { return -kHalf + float(i) * kCell; }

Rect boundsOf(const Op& o) {
    Rect r;
    for (size_t i = 0; i + 1 < o.pts.size(); i += 2) r.add(o.pts[i], o.pts[i + 1], o.radius + 4.0f);
    return r;
}

void replayAll() {
    std::fill(g_delta.begin(), g_delta.end(), 0.0f);
    std::fill(g_paint.begin(), g_paint.end(), uint8_t(0));
    Rect ignore;
    for (const Op& o : g_ops)
        for (size_t i = 0; i + 1 < o.pts.size(); i += 2) dab(o, o.pts[i], o.pts[i + 1], ignore);
}
}  // namespace

const char* toolName(int t) { return (t >= 0 && t < kToolCount) ? kNames[t] : "?"; }

void Rect::add(float x, float z, float r) {
    x0 = std::min(x0, x - r); z0 = std::min(z0, z - r);
    x1 = std::max(x1, x + r); z1 = std::max(z1, z + r);
}
void Rect::merge(const Rect& o) {
    if (!o.valid()) return;
    x0 = std::min(x0, o.x0); z0 = std::min(z0, o.z0); x1 = std::max(x1, o.x1); z1 = std::max(z1, o.z1);
}

void init() {
    if (!g_base.empty()) return;
    g_base.resize(size_t(kV) * kV);
    g_delta.assign(size_t(kV) * kV, 0.0f);
    g_paint.assign(size_t(kV) * kV, 0);
    for (int j = 0; j < kV; ++j)
        for (int i = 0; i < kV; ++i) g_base[size_t(j) * kV + i] = World::baseHeight(vpos(i), vpos(j));
}

float heightDelta(float x, float z) {
    if (g_delta.empty() || g_ops.empty()) return 0.0f;
    float fx = clampf((x + kHalf) / kCell, 0.0f, float(kV) - 1.001f), fz = clampf((z + kHalf) / kCell, 0.0f, float(kV) - 1.001f);
    int i = int(fx), j = int(fz);
    float tx = fx - float(i), tz = fz - float(j);
    const float* d = &g_delta[size_t(j) * kV + i];
    return lerpf(lerpf(d[0], d[1], tx), lerpf(d[kV], d[kV + 1], tx), tz);
}

int paintAt(float x, float z) {
    if (g_paint.empty() || g_ops.empty()) return 0;
    int i = int(clampf(std::floor((x + kHalf) / kCell + 0.5f), 0.0f, float(kV - 1)));
    int j = int(clampf(std::floor((z + kHalf) / kCell + 0.5f), 0.0f, float(kV - 1)));
    return g_paint[size_t(j) * kV + i];
}

void dab(const Op& o, float x, float z, Rect& dirty) {
    if (g_delta.empty()) return;
    const float r = o.radius;
    const int i0 = std::max(0, int(std::floor((x - r + kHalf) / kCell))), i1 = std::min(kV - 1, int(std::ceil((x + r + kHalf) / kCell)));
    const int j0 = std::max(0, int(std::floor((z - r + kHalf) / kCell))), j1 = std::min(kV - 1, int(std::ceil((z + r + kHalf) / kCell)));
    auto total = [](int i, int j) {
        i = std::max(0, std::min(kV - 1, i)); j = std::max(0, std::min(kV - 1, j));
        return g_base[size_t(j) * kV + i] + g_delta[size_t(j) * kV + i];
    };
    for (int j = j0; j <= j1; ++j) {
        for (int i = i0; i <= i1; ++i) {
            const float d = std::hypot(vpos(i) - x, vpos(j) - z);
            if (d >= r) continue;
            const float f = 1.0f - smoothstepf(0.0f, r, d);
            const size_t q = size_t(j) * kV + i;
            float& dl = g_delta[q];
            switch (o.tool) {
                case kRaise: dl += o.strength * 0.5f * f; break;
                case kLower: dl -= o.strength * 0.5f * f; break;
                case kMountain: dl += o.height * f; break;
                case kFlatten: dl += (o.height - (g_base[q] + dl)) * f * 0.5f; break;
                case kSmooth: {
                    float avg = (total(i - 1, j) + total(i + 1, j) + total(i, j - 1) + total(i, j + 1)) * 0.25f;
                    dl += (avg - (g_base[q] + dl)) * f * 0.5f;
                    break;
                }
                case kGrass: g_paint[q] = 1; break;
                case kSand: g_paint[q] = 2; break;
                case kRock: g_paint[q] = 3; break;
                case kTrail: g_paint[q] = 4; break;
                default: g_paint[q] = 0; break;
            }
            dl = clampf(dl, -80.0f, 150.0f);
        }
    }
    dirty.add(x, z, r + 4.0f);
}

void commit(const Op& op) { g_ops.push_back(op); }
int count() { return int(g_ops.size()); }

bool undo(Rect& dirty) {
    if (g_ops.empty()) return false;
    dirty = boundsOf(g_ops.back());
    g_ops.pop_back();
    replayAll();
    return true;
}

void clearAll(Rect& dirty) {
    for (const Op& o : g_ops) dirty.merge(boundsOf(o));
    g_ops.clear();
    replayAll();
}

std::string toText() {
    std::string s;
    char b[256];
    s += "===== ALTERACOES DO MAPA (Painel debug do jogo) =====\n";
    s += "jogo: Battle Royale 3D (battle-royale-main)\n\n";
    s += "MAPA: 1280m x 1280m, centro em (0,0). x = leste(+)/oeste(-), z = sul(+)/norte(-), y = altura em metros. Nivel do mar: y=0 (abaixo de 0 e agua).\n";
    s += "BASE: terreno original do jogo = World::baseHeight(x,z), SEM as alteracoes abaixo. Aplicar as alteracoes NA ORDEM (#1, #2, ...), cada uma sobre o resultado da anterior.\n";
    s += "REGRA GERAL: para cada ponto (x,z) da lista, afeta todo vertice do terreno (grade de 2,5m) a distancia d < raio. falloff = 1 - smoothstep(0, raio, d).\n";
    s += "  SUBIR:      y += intensidade * 0.5 * falloff        (por ponto)\n";
    s += "  BAIXAR:     y -= intensidade * 0.5 * falloff        (por ponto)\n";
    s += "  MONTANHA:   y += altura * falloff                   (1 ponto; altura negativa = cratera/vale)\n";
    s += "  APLANAR:    y += (altura - y) * falloff * 0.5       (por ponto; altura = altura alvo)\n";
    s += "  SUAVIZAR:   y += (media_dos_4_vizinhos - y) * falloff * 0.5 (por ponto)\n";
    s += "  GRAMA/AREIA/ROCHA/TRILHA: cor do chao = esse tipo em todo vertice com d < raio (sobrepoe a cor automatica); LIMPAR_COR volta ao automatico.\n";
    s += "  Casas, arvores e pedras devem ser reposicionadas na nova altura do chao.\n\n";
    snprintf(b, sizeof b, "TOTAL DE ALTERACOES: %d\n\n", int(g_ops.size()));
    s += b;
    int n = 0;
    for (const Op& o : g_ops) {
        ++n;
        snprintf(b, sizeof b, "#%d %s raio=%.1f intensidade=%.1f altura=%.1f pontos=", n, kNames[o.tool], o.radius, o.strength, o.height);
        s += b;
        for (size_t i = 0; i + 1 < o.pts.size(); i += 2) {
            snprintf(b, sizeof b, "(%.1f,%.1f) ", o.pts[i], o.pts[i + 1]);
            s += b;
        }
        s += "\n";
        Rect r = boundsOf(o);
        snprintf(b, sizeof b, "   area: x %.0f..%.0f, z %.0f..%.0f (%d pontos)\n\n", r.x0 + o.radius + 4.0f, r.x1 - o.radius - 4.0f, r.z0 + o.radius + 4.0f,
                 r.z1 - o.radius - 4.0f, int(o.pts.size() / 2));
        s += b;
    }
    s += "===== FIM =====\n";
    return s;
}

bool saveFile(const std::string& path) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    std::string t = toText();
    bool ok = fwrite(t.data(), 1, t.size(), f) == t.size();
    fclose(f);
    return ok;
}

bool loadFile(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    std::string all;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) all.append(buf, n);
    fclose(f);
    init();
    g_ops.clear();
    size_t pos = 0;
    while (pos < all.size()) {
        size_t e = all.find('\n', pos);
        if (e == std::string::npos) e = all.size();
        std::string line = all.substr(pos, e - pos);
        pos = e + 1;
        if (line.size() < 4 || line[0] != '#' || !std::isdigit(static_cast<unsigned char>(line[1]))) continue;
        size_t sp = line.find(' ');
        if (sp == std::string::npos) continue;
        size_t sp2 = line.find(' ', sp + 1);
        std::string name = line.substr(sp + 1, sp2 == std::string::npos ? std::string::npos : sp2 - sp - 1);
        int tool = -1;
        for (int t = 0; t < kToolCount; ++t) if (name == kNames[t]) tool = t;
        if (tool < 0) continue;
        Op o;
        o.tool = tool;
        auto num = [&](const char* key, float def) {
            const char* p = strstr(line.c_str(), key);
            return p ? float(atof(p + strlen(key))) : def;
        };
        o.radius = num("raio=", 20.0f); o.strength = num("intensidade=", 1.0f); o.height = num("altura=", 15.0f);
        const char* p = strstr(line.c_str(), "pontos=");
        while (p && (p = strchr(p, '('))) {
            float x, z;
            if (sscanf(p, "(%f,%f)", &x, &z) == 2) { o.pts.push_back(x); o.pts.push_back(z); }
            ++p;
        }
        if (o.pts.empty()) continue;
        g_ops.push_back(o);
    }
    replayAll();
    return true;
}

}  // namespace mapedit
}  // namespace br
