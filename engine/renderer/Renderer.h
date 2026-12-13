#pragma once
#include "camera/Camera.h"
#include "environment/SkyRenderer.h"
#include "math/Math.h"
#include "renderer/Mesh.h"
#include "renderer/Quality.h"
#include "renderer/Shader.h"
#include "vegetation/VegetationRenderer.h"
#include "water/WaterRenderer.h"
#include "world/TerrainRenderer.h"
#include "world/World.h"

namespace br {

// Renderizador forward em ordem: ceu (panorama anime) -> terreno (LOD) -> vegetacao/casas (instancing) -> jogador -> agua -> sombra.
// Cada modulo (SkyRenderer, TerrainRenderer, VegetationRenderer, WaterRenderer) cuida dos proprios recursos de GPU.
class Renderer {
public:
    bool init(const World& world, Quality quality = Quality::Medium);
    void shutdown();
    void resize(int width, int height);
    void setQuality(Quality q);
    Quality quality() const { return quality_; }
    void render(const CameraParams& cam, const Vec3& playerPos, float playerYaw, float time);

    int width() const { return width_; }
    int height() const { return height_; }
    int lastDrawCalls() const { return vegetation_.lastDrawCalls() + terrain_.lastDrawn() + 4; }
    float farZ() const { return qs_.farZ; }

private:
    struct Uniforms { GLint viewProj, time, lightDir, camPos, fogColor, fogStart, fogEnd, alpha; };
    static Uniforms locate(const Shader& s);
    void applyCommon(const Uniforms& u, const Mat4& viewProj, const CameraParams& cam, float time, const Vec3& fog) const;

    const World* world_ = nullptr;
    Quality quality_ = Quality::Medium;
    QualitySettings qs_{};
    Shader prop_, terrainShader_;
    Uniforms pu_{}, tu_{};
    SkyRenderer sky_;
    TerrainRenderer terrain_;
    VegetationRenderer vegetation_;
    WaterRenderer water_;
    Mesh playerMesh_, shadowMesh_;
    InstanceBuffer playerInst_, shadowInst_;
    int width_ = 1, height_ = 1;
};

}  // namespace br
