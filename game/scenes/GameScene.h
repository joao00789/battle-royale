#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "camera/Camera.h"
#include "camera/OrbitCamera.h"
#include "debug/DebugPanel.h"
#include "input/TouchControls.h"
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

    // Toques: o painel debug tem prioridade; o que ele nao usar vai para os controles do jogo
    void onTouchDown(int id, float x, float y);
    void onTouchMove(int id, float x, float y);
    void onTouchUp(int id);
    void cancelTouches();

    // Pasta onde o .txt do mapa e salvo/lido e funcao que abre o "compartilhar" do Android (definidas em android_main)
    void setDataDir(const std::string& dir) { dataDir_ = dir; }
    std::function<void(const std::string&)> shareText;

    TouchControls& controls() { return controls_; }

private:
    void buildMinimap();

    World world_;
    Player player_;
    OrbitCamera camera_;
    Renderer renderer_;
    UiRenderer ui_;
    TouchControls controls_;
    DebugPanel debug_;
    std::string dataDir_;
    std::vector<uint8_t> minimap_;
    int minimapSize_ = 0;
    bool worldReady_ = false;
    float time_ = 0.0f, dp_ = 1.0f;
    int width_ = 1, height_ = 1;
};

}  // namespace br
