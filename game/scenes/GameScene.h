#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "camera/Camera.h"
#include "camera/OrbitCamera.h"
#include "input/TouchControls.h"
#include "gameplay/Match.h"
#include "lobby/Lobby.h"
#include "lobby/Profile.h"
#include "net/NetClient.h"
#include "net/NetConfig.h"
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
    // acesso para testes/ferramentas (harness)
    Match& match() { return match_; }
    Player& player() { return player_; }
    OrbitCamera& camera() { return camera_; }
    World& world() { return world_; }
    bool inLobby() const { return inLobby_; }
    bool loading() const { return loadMode_ != kLoadNone; }
    bool mapOpen() const { return mapOpen_; }
    Lobby& lobby() { return lobby_; }
    Profile& profile() { return profile_; }
    void startMatch();   // usado pelo botao JOGAR e pelo harness

private:
    void buildMinimap();
    void updateLobby(float dt);
    void renderLobby();
    void renderScene();
    void updateLoading(float dt);
    void bootStep();
    void matchStep();
    void beginMatchLoading();
    void drawLoadingFrame(int tex, float alpha);
    void handleMapTaps();
    void leaveMatch();
    void abortMatchLoading(const std::string& msg);
    void netPump(float dt);                       // recebe da rede: jogadores remotos + eventos
    void netSend(float dt, bool ran, const Vec3& muzzle);   // envia estado, tiros, acertos
    bool project(const Mat4& viewProj, const Vec3& p, float& x, float& y) const;

    World world_;
    Player player_;
    OrbitCamera camera_;
    Renderer renderer_;
    UiRenderer ui_;
    TouchControls controls_;
    Match match_;
    Lobby lobby_;
    Profile profile_;
    NetClient net_;
    ServerAddress srv_;
    bool online_ = false, netWasDead_ = false;
    float netPrevHealth_ = 100.0f;
    int netPrevKills_ = 0;
    enum LoadMode { kLoadNone = 0, kLoadBoot, kLoadMatch };
    int loadMode_ = kLoadBoot, loadStage_ = 0, tipIdx_ = 0, fadeTex_ = 2;
    float loadTime_ = 0.0f, loadTarget_ = 0.0f, loadShown_ = 0.0f, tipTimer_ = 0.0f, fadeAlpha_ = 0.0f;
    bool loadDrawn_ = false, loadFailed_ = false;
    bool mapOpen_ = false;
    bool inLobby_ = true, wasDead_ = false;
    float lobbyYaw_ = 0.0f, lobbyIdle_ = 0.0f;
    int lastKills_ = 0, lastHeads_ = 0;
    bool peeking_ = false, returning_ = false;
    float peekYaw_ = 0.0f, peekPitch_ = 0.0f;
    float lookRate_ = 0.0f;
    float adaptTimer_ = 0.0f, adaptCooldown_ = 8.0f, fps_ = 60.0f, camDist_ = 3.4f, fov_ = 0.95f, shoulder_ = 0.55f, eye_ = 1.55f;
    std::vector<uint8_t> minimap_;
    int minimapSize_ = 0;
    bool worldReady_ = false;
    float time_ = 0.0f, dp_ = 1.0f;
    int width_ = 1, height_ = 1;
};

}  // namespace br
