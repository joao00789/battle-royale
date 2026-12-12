#include "scenes/GameScene.h"
#include <cmath>
#include "core/Log.h"
#include "world/MapEdit.h"

namespace br {

bool GameScene::init() {
    if (!worldReady_) {
        mapedit::init();  // grade base do editor de mapa
        if (!dataDir_.empty() && mapedit::loadFile(dataDir_ + "/mapa-alteracoes.txt"))
            LOGI("Mapa: %d alteracoes carregadas de %s", mapedit::count(), dataDir_.c_str());
        world_.generate(20261212u);
        player_.reset(world_.spawn());
        if (!world_.villages().empty()) {
            // camera inicial olhando na direcao do centro da vila
            const Village& v = world_.villages()[0];
            camera_.setYaw(std::atan2(player_.pos.x - v.x, player_.pos.z - v.z));
        }
        worldReady_ = true;
        LOGI("Mundo gerado: %zu objetos, %zu vilas", world_.props().size(), world_.villages().size());
    }
    if (!renderer_.init(world_)) return false;
    if (!ui_.init()) return false;
    buildMinimap();
    return true;
}

void GameScene::shutdown() {
    ui_.shutdown();
    renderer_.shutdown();
}

void GameScene::resize(int width, int height, float dp) {
    width_ = width; height_ = height; dp_ = dp;
    renderer_.resize(width, height);
    controls_.setScreen(width, height, dp);
    debug_.setScreen(width, height, dp);
}

void GameScene::onTouchDown(int id, float x, float y) { if (!debug_.onDown(id, x, y)) controls_.onDown(id, x, y); }
void GameScene::onTouchMove(int id, float x, float y) { if (!debug_.onMove(id, x, y)) controls_.onMove(id, x, y); }
void GameScene::onTouchUp(int id) { if (!debug_.onUp(id)) controls_.onUp(id); }
void GameScene::cancelTouches() { debug_.cancelAll(); controls_.cancelAll(); }

void GameScene::buildMinimap() {
    const int N = 224;
    minimapSize_ = N;
    minimap_.assign(size_t(N) * N * 4, 255);
    const float half = World::kSize * 0.5f;
    for (int j = 0; j < N; ++j) {
        for (int i = 0; i < N; ++i) {
            float x = -half + (float(i) + 0.5f) / float(N) * World::kSize;
            float z = -half + (float(j) + 0.5f) / float(N) * World::kSize;
            float h = World::height(x, z);
            Vec3 c;
            if (h < 0.0f) c = lerp(Vec3(0.40f, 0.82f, 0.80f), Vec3(0.08f, 0.36f, 0.62f), smoothstepf(0.0f, 6.0f, -h));
            else c = world_.terrainColor(x, z, h, World::slope(x, z));
            uint8_t* px = &minimap_[(size_t(j) * N + i) * 4];
            px[0] = uint8_t(clampf(c.x, 0, 1) * 255.0f);
            px[1] = uint8_t(clampf(c.y, 0, 1) * 255.0f);
            px[2] = uint8_t(clampf(c.z, 0, 1) * 255.0f);
        }
    }
    for (const Placement& p : world_.props()) {
        if (p.category != kHouse) continue;
        int i = int((p.pos.x + half) / World::kSize * float(N)), j = int((p.pos.z + half) / World::kSize * float(N));
        for (int dj = -1; dj <= 1; ++dj)
            for (int di = -1; di <= 1; ++di) {
                int ii = i + di, jj = j + dj;
                if (ii < 0 || jj < 0 || ii >= N || jj >= N) continue;
                uint8_t* px = &minimap_[(size_t(jj) * N + ii) * 4];
                px[0] = 214; px[1] = 72; px[2] = 56;
            }
    }
    ui_.setMinimap(minimap_, N);
}

void GameScene::update(float dt) {
    time_ += dt;
    TouchState in = controls_.consume();
    camera_.update(dt, player_.pos, in.lookDX / dp_ * 0.0075f, in.lookDY / dp_ * 0.0055f, &world_);
    player_.flying = debug_.flying();
    player_.speedMul = debug_.speedMul();
    player_.flyVert = std::max(-1.0f, std::min(1.0f, debug_.flyVert() + (player_.flying && in.jump ? 1.0f : 0.0f)));
    player_.update(dt, in.moveX, in.moveY, camera_.yaw(), in.jump, in.run, world_);

    // ---- painel debug (editor de mapa) ----
    debug_.update(dt);
    if (debug_.yawDir() != 0.0f) camera_.setYaw(camera_.yaw() + debug_.yawDir() * 1.6f * dt);
    if (debug_.zoomDir() != 0.0f) camera_.zoomBy(std::exp(debug_.zoomDir() * 1.2f * dt));
    debug_.setCamera(camera_.params());

    mapedit::Rect r;
    if (debug_.takeDirty(r)) renderer_.rebuildTerrain(world_, r.x0, r.z0, r.x1, r.z1);
    bool refresh = debug_.takeStrokeEnded();
    switch (debug_.takeAction()) {
        case DebugPanel::Action::Undo: {
            mapedit::Rect u;
            if (mapedit::undo(u)) { renderer_.rebuildTerrain(world_, u.x0, u.z0, u.x1, u.z1); refresh = true; debug_.setMessage("DESFEITO"); }
            else debug_.setMessage("NADA PARA DESFAZER");
            break;
        }
        case DebugPanel::Action::Clear: {
            mapedit::Rect u;
            mapedit::clearAll(u);
            if (u.valid()) renderer_.rebuildTerrain(world_, u.x0, u.z0, u.x1, u.z1);
            refresh = true;
            debug_.setMessage("MAPA ORIGINAL RESTAURADO");
            break;
        }
        case DebugPanel::Action::Save: {
            std::string path = dataDir_ + "/mapa-alteracoes.txt";
            debug_.setMessage(!dataDir_.empty() && mapedit::saveFile(path) ? "SALVO: " + path : "ERRO AO SALVAR O ARQUIVO");
            break;
        }
        case DebugPanel::Action::Share:
            if (shareText) { shareText(mapedit::toText()); debug_.setMessage("ABRINDO COMPARTILHAR..."); }
            break;
        default: break;
    }
    if (refresh) { renderer_.rebuildWater(); buildMinimap(); }
}

void GameScene::render() {
    renderer_.render(camera_.params(), player_.pos, player_.yaw, time_);

    ui_.begin(width_, height_);
    controls_.draw(ui_);

    // minimapa (canto superior esquerdo)
    const float R = 64.0f * dp_, cx = 20.0f * dp_ + R, cy = 20.0f * dp_ + R;
    ui_.disc(cx, cy, R + 3.0f * dp_, Color{0, 0, 0, 0.35f});
    ui_.minimap(cx, cy, R, 0.92f);
    ui_.disc(cx, cy, R, Color{1, 1, 1, 0.8f}, 0.03f);
    float mx = cx - R + (player_.pos.x / World::kSize + 0.5f) * 2.0f * R;
    float my = cy - R + (player_.pos.z / World::kSize + 0.5f) * 2.0f * R;
    ui_.disc(mx, my, 5.0f * dp_, Color{1, 1, 1, 1});
    ui_.disc(mx, my, 5.0f * dp_, Color{0.9f, 0.2f, 0.15f, 1}, 0.45f);
    ui_.disc(mx + std::sin(player_.yaw) * 9.0f * dp_, my + std::cos(player_.yaw) * 9.0f * dp_, 2.6f * dp_, Color{1, 0.9f, 0.2f, 1});
    debug_.draw(ui_);
    ui_.end();
}

}  // namespace br
