#pragma once
#include <vector>
#include "math/Math.h"
#include "renderer/MeshData.h"

namespace br {

// Construtor de malhas na CPU (sem OpenGL): usado para gerar arvores, pedras, casas, etc.
class Builder {
public:
    MeshData data;

    uint32_t vertex(const Vec3& p, const Vec3& n, const Vec3& c, float sway = 0.0f);
    void tri(uint32_t a, uint32_t b, uint32_t c);
    void flatTri(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& col, float sway = 0.0f);
    void flatQuad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& col, float sway = 0.0f);
    void box(const Vec3& mn, const Vec3& mx, const Vec3& side, const Vec3& top);
    // Tubo ao longo de uma curva (troncos, galhos). Normais radiais.
    void tube(const std::vector<Vec3>& pts, const std::vector<float>& radii, int segments,
              const Vec3& colorStart, const Vec3& colorEnd, bool bands);
    // Folha em formato de pipa (2 triangulos). A normal e informada (suavizacao estilo anime).
    void leaf(const Vec3& base, const Vec3& dir, const Vec3& side, float len, float width, const Vec3& normal,
              const Vec3& colorBase, const Vec3& colorTip, float swayBase, float swayTip);
};

}  // namespace br
