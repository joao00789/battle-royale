#pragma once
#include <vector>
#include "camera/Camera.h"
#include "math/Math.h"
#include "renderer/Mesh.h"
#include "renderer/Shader.h"
#include "world/TerrainMesh.h"
#include "world/World.h"

namespace br {

// Renderizador Forward: ceu, terreno em blocos, props instanciados por celula (com culling),
// agua com espuma, jogador. Sombreamento "toon" suave com vento nas folhas e gramas.
class Renderer {
public:
    bool init(const World& world);
    void shutdown();
    void resize(int width, int height);
    void render(const CameraParams& cam, const Vec3& playerPos, float playerYaw, float time);

    int width() const { return width_; }
    int height() const { return height_; }

private:
    struct Chunk { Mesh mesh; Vec3 center; float radius; };
    struct Batch { int category; int variant; Vec3 center; InstanceBuffer buf; };
    struct WorldUniforms { GLint viewProj, time, lightDir, camPos, fogColor, fogStart, fogEnd, alpha; };

    void drawSky(const CameraParams& cam, float time);
    void drawWater(const Mat4& viewProj, const CameraParams& cam, float time);
    void setCull(bool enabled);

    Shader world_, water_, sky_;
    WorldUniforms wu_{};
    GLint waterViewProj_ = -1, waterTime_ = -1, waterCam_ = -1, waterLight_ = -1, waterFog_ = -1;
    GLint skyFwd_ = -1, skyRight_ = -1, skyUp_ = -1, skyTan_ = -1, skySun_ = -1, skyTime_ = -1, skyFog_ = -1;

    Mesh models_[kCategoryCount][4];
    Mesh playerMesh_, shadowMesh_;
    std::vector<Chunk> chunks_;
    std::vector<Batch> batches_;
    InstanceBuffer identity_, playerInst_, shadowInst_;
    GLuint waterVao_ = 0, waterVbo_ = 0, waterIbo_ = 0, emptyVao_ = 0;
    GLsizei waterIndexCount_ = 0;
    bool cullEnabled_ = true;
    int width_ = 1, height_ = 1;
};

}  // namespace br
