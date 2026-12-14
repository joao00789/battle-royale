#include "assets/BrmModels.h"
#include <cstring>
#include <string>
#include <vector>
#include "core/Assets.h"
#include "core/Log.h"

namespace br {
namespace models {

namespace {
const char* kNames[kGlbTreeCount] = {"redonda", "pinheiro", "rosa", "salgueiro"};

#pragma pack(push, 1)
struct PackedVertex { float p[3]; int8_t n[3]; uint8_t sway; uint8_t c[3]; uint8_t pad; };
#pragma pack(pop)
static_assert(sizeof(PackedVertex) == 20, "formato .brm");

struct Cache { bool tried = false, ok = false; std::vector<MeshData> lods; };
Cache g_cache[kGlbTreeCount];

bool parseBrm(const char* path, std::vector<MeshData>& out) {
    std::vector<uint8_t> f;
    if (!assets::read(path, f) || f.size() < 8 || std::memcmp(f.data(), "BRM1", 4) != 0) return false;
    uint32_t nl; std::memcpy(&nl, f.data() + 4, 4);
    size_t off = 8;
    for (uint32_t l = 0; l < nl; ++l) {
        if (off + 8 > f.size()) return false;
        uint32_t nv, ni; std::memcpy(&nv, f.data() + off, 4); std::memcpy(&ni, f.data() + off + 4, 4); off += 8;
        if (off + size_t(nv) * 20 + size_t(ni) * 2 > f.size()) return false;
        MeshData m;
        m.vertices.resize(nv);
        for (uint32_t i = 0; i < nv; ++i) {
            PackedVertex pv; std::memcpy(&pv, f.data() + off + size_t(i) * 20, 20);
            Vertex& o = m.vertices[i];
            o.px = pv.p[0]; o.py = pv.p[1]; o.pz = pv.p[2];
            o.nx = pv.n[0] / 127.0f; o.ny = pv.n[1] / 127.0f; o.nz = pv.n[2] / 127.0f;
            o.r = pv.c[0] / 255.0f; o.g = pv.c[1] / 255.0f; o.b = pv.c[2] / 255.0f;
            o.sway = pv.sway / 63.75f;
        }
        off += size_t(nv) * 20;
        m.indices.resize(ni);
        for (uint32_t i = 0; i < ni; ++i) { uint16_t x; std::memcpy(&x, f.data() + off + size_t(i) * 2, 2); m.indices[i] = x; }
        off += size_t(ni) * 2;
        out.push_back(std::move(m));
    }
    return !out.empty();
}

void load(int v) {
    Cache& c = g_cache[v];
    c.tried = true;
    std::string path = std::string("models/tree_") + kNames[v] + ".brm";
    c.ok = parseBrm(path.c_str(), c.lods);
    if (!c.ok) LOGI("Arvore GLB ausente: %s (usando arvore procedural)", path.c_str());
}
}  // namespace

bool loadPlaneParts(std::vector<MeshData>& parts) { return parseBrm("models/plane.brm", parts); }

bool loadGlbTree(int variant, int lod, MeshData& out) {
    int v = ((variant % kGlbTreeCount) + kGlbTreeCount) % kGlbTreeCount;
    if (!g_cache[v].tried) load(v);
    if (!g_cache[v].ok) return false;
    int l = lod < int(g_cache[v].lods.size()) ? lod : int(g_cache[v].lods.size()) - 1;
    out = g_cache[v].lods[l];
    return true;
}

}  // namespace models
}  // namespace br
