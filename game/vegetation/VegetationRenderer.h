#pragma once
#include <vector>
#include "camera/Camera.h"
#include "math/Math.h"
#include "renderer/Mesh.h"
#include "renderer/Quality.h"
#include "world/World.h"

namespace br {

// Desenha arvores, pedras, casas, grama, flores... com instancing: um draw call por (categoria, variante, celula de 48 m).
// Culling por distancia e por frustum, LOD de malha (arvores/palmeiras/arbustos), e densidade por qualidade.
// O shader (objetos) e seus uniformes sao preparados pelo Renderer antes de chamar draw().
class VegetationRenderer {
public:
    bool init(const World& world, Quality q);
    void setQuality(Quality q);  // refaz os lotes com a nova densidade (barato; nao recria as malhas)
    void shutdown();
    void draw(const CameraParams& cam, const Frustum& frustum);
    int lastDrawCalls() const { return drawCalls_; }
    size_t instanceCount() const { return instances_; }
    long long lastTriangles() const { return tris_; }
    long long categoryTriangles(int c) const { return catTris_[c]; }

private:
    struct Batch { int category, variant; Vec3 center; InstanceBuffer buf; };
    void rebuildBatches();

    const World* world_ = nullptr;
    Quality quality_ = Quality::Medium;
    QualitySettings qs_{};
    Mesh models_[kCategoryCount][kMaxVariants][4];
    std::vector<Batch> batches_;
    bool cull_ = true;
    int drawCalls_ = 0;
    long long tris_ = 0, catTris_[kCategoryCount] = {};
    size_t instances_ = 0;
};

}  // namespace br
