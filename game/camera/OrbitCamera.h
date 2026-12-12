#pragma once
#include "camera/Camera.h"
#include "world/World.h"
#include "math/Math.h"

namespace br {

// Camera em terceira pessoa que orbita ao redor do jogador.
class OrbitCamera {
public:
    void update(float dt, const Vec3& playerPos, float deltaYaw, float deltaPitch, const World* world = nullptr);
    CameraParams params() const;
    float yaw() const { return yaw_; }
    void setYaw(float y) { yaw_ = y; }
    // Painel debug: afasta/aproxima a camera (e inclina para ver o mapa de cima quando longe)
    void zoomBy(float factor);

private:
    float yaw_ = 0.0f, pitch_ = 0.38f, dist_ = 6.5f;
    Vec3 target_, pos_{0, 5, 6};
    bool first_ = true;
};

}  // namespace br
