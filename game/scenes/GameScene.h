#pragma once
#include <cstdint>
#include <vector>
#include "camera/Camera.h"
#include "camera/OrbitCamera.h"
#include "input/TouchControls.h"
#include "gameplay/Match.h"
#include "player/Player.h"
#include "renderer/Renderer.h"
#include "renderer/UiRenderer.h"
#include "world/World.h"

namespace br {

class GameScene {
public:
    bool init();      // cria os recursos de GPU (o mundo so e gerado uma vez)
    void shutdown();  // libera recursos de GPU
    void resize(int width, int height, float dp);
    void update(float dt);
    void render();

    TouchControls& controls() { return controls_; }

private:
    void buildMinimap();

    World world_;
    Player player_;
    OrbitCamera camera_;
    Renderer renderer_;
    UiRenderer ui_;
    TouchControls controls_;
    Match match_;
    float adaptTimer_ = 0.0f, adaptCooldown_ = 8.0f, fps_ = 60.0f, camDist_ = 2.3f, fov_ = 0.9f, shoulder_ = 0.55f, eye_ = 1.55f;
    std::vector<uint8_t> minimap_;
    int minimapSize_ = 0;
    bool worldReady_ = false;
    float time_ = 0.0f, dp_ = 1.0f;
    int width_ = 1, height_ = 1;
};

}  // namespace br
