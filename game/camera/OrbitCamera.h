#pragma once
#include "camera/Camera.h"
#include "math/Math.h"
#include "world/World.h"

namespace br {

// Camera em terceira pessoa "por cima do ombro" (estilo Free Fire): orbita ao redor da cabeca do jogador, deslocada para o
// ombro direito (o personagem aparece a esquerda da mira). Colide com paredes de casas (puxa a camera para perto em vez de
// atravessar), nao passa do teto quando o jogador esta dentro de uma casa, e nunca entra no chao nem na agua.
class OrbitCamera {
public:
    void update(float dt, const World& world, const Vec3& playerPos, float deltaYaw, float deltaPitch);
    CameraParams params() const;
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }
    void setYaw(float y) { yaw_ = y; }
    void setPitch(float p) { pitch_ = clampf(p, -0.45f, 1.35f); }
    // soma direta ao yaw/pitch (puxao da mira assistida; mesmo sentido de yaw()/pitch())
    void addLook(float dyaw, float dpitch) { yaw_ += dyaw; pitch_ = clampf(pitch_ + dpitch, -0.45f, 1.35f); }
    void setDistance(float d) { dist_ = d; }          // distancia desejada (ja suavizada por quem chama)
    void setShoulder(float s) { shoulder_ = s; }      // deslocamento lateral para a direita (m); 0 = centralizado
    void setFov(float f) { fov_ = f; }                // campo de visao vertical (rad)
    void setEyeHeight(float h) { eye_ = h; }          // altura do pivo acima dos pes (m)
    bool insideHouse() const { return inside_; }
    float effectiveDistance() const { return curDist_; }

private:
    float fov_ = 1.0f, yaw_ = 0.0f, pitch_ = 0.30f, dist_ = 3.4f, shoulder_ = 0.55f, eye_ = 1.55f, curDist_ = 3.4f;
    Vec3 target_, pos_{0, 5, 6}, forward_{0, 0, -1}, lookAt_{0, 0, -20};
    bool first_ = true, inside_ = false;
};

}  // namespace br
