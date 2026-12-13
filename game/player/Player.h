#pragma once
#include "math/Math.h"
#include "world/World.h"

namespace br {

// Jogador em forma de capsula: gravidade, pulo, corrida, colisao com terreno, agua,
// arvores, pedras e casas.
class Player {
public:
    Vec3 pos;           // pes da capsula
    float yaw = 0.0f;   // frente = (sin yaw, 0, cos yaw)

    void reset(const Vec3& p);
    void update(float dt, float moveX, float moveY, float camYaw, bool jump, bool run, const World& world);
    bool grounded() const { return grounded_; }

    static constexpr float kRadius = 0.4f;
    static constexpr float kHeight = 1.8f;

private:
    bool canStand(const World& w, float nx, float nz, float stepLen) const;
    void resolveCollisions(const World& w);

    float velY_ = 0.0f;
    bool grounded_ = false;
    Vec3 spawn_;
};

}  // namespace br
