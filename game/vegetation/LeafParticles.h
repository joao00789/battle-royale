#pragma once
#include <vector>
#include "camera/Camera.h"
#include "math/Math.h"
#include "renderer/Shader.h"
#include "world/World.h"

namespace br {

// Folhas/petalas caindo das copas das arvores proximas da camera, balancadas pelo mesmo vento das arvores.
// CPU: pool fixo (quantidade depende da qualidade); GPU: um unico draw instanciado de quads com forma de folha (alpha test).
class LeafParticles {
public:
    bool init(const World& world, int maxParticles);
    void shutdown();
    void update(float dt, const Vec3& camPos);
    void draw(const Mat4& viewProj, const CameraParams& cam, float time, const Vec3& fog, float fogStart, float fogEnd);
    int aliveCount() const { return int(alive_); }
    void setMax(int n) { max_ = n; if (alive_ > size_t(n)) alive_ = size_t(n), parts_.resize(alive_); }

private:
    struct P { Vec3 pos; float vy, size, phase, spin, life, tumble; Vec3 color; };
    void refreshTrees(const Vec3& cam);
    void spawn();
    float rnd();

    const World* world_ = nullptr;
    int max_ = 60;
    std::vector<P> parts_;
    size_t alive_ = 0;
    struct TreeRef { Vec3 pos; float scale; int variant; };
    std::vector<TreeRef> allTrees_, nearTrees_;
    float refreshTimer_ = 0.0f, time_ = 0.0f, spawnAcc_ = 0.0f;
    Vec3 lastCam_{1e9f, 0, 1e9f};
    uint32_t seed_ = 12345u;
    Shader shader_;
    GLuint vao_ = 0, vbo_ = 0;
    std::vector<float> gpu_;
};

}  // namespace br
