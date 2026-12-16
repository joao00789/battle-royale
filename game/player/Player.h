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
    bool swimming() const { return swimming_; }
    float verticalSpeed() const { return velY_; }
    float speedScale = 1.0f;   // 1 normal; <1 agachado

    static constexpr float kRadius = 0.4f;
    static constexpr float kHeight = 1.8f;

private:
    bool canStand(const World& w, float nx, float nz, float stepLen) const;
    void resolveCollisions(const World& w);

    float velY_ = 0.0f;
    float runBlend_ = 0.0f;   // 0 = andando, 1 = correndo (mistura suave da velocidade)
    bool swimming_ = false;
    bool climbing_ = false;   // saindo da agua: sobe suavemente ate a margem
    float swimTime_ = 0.0f;
    static constexpr float kSwimDepth = 1.15f;    // profundidade a partir da qual o jogador nada
    static constexpr float kFeetBelowSurface = 1.25f;  // nadando: pes abaixo da superficie (cabeca ~0,55 m acima)
    bool grounded_ = false;
    Vec3 spawn_;
};

}  // namespace br
