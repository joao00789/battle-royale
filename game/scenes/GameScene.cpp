#include "scenes/GameScene.h"
#include <algorithm>
#include <cmath>
#include "character/CharacterRenderer.h"
#include "core/Log.h"
#include "hud/Hud.h"

namespace br {

bool GameScene::init() {
    if (!worldReady_) {
        world_.generate(20261212u);
        player_.reset(world_.spawn());
        camera_.setYaw(world_.spawnYaw());  // comeca na area de demonstracao (lago + vegetacao + vila)
        match_.init(world_);
        worldReady_ = true;
        LOGI("Mundo gerado: %zu objetos, %zu vilas", world_.props().size(), world_.villages().size());
    }
    if (!renderer_.init(world_, Quality::Medium)) return false;
    if (!ui_.init()) return false;
    ui_.loadLobbyAssets();
    profile_.load();
    controls_.setLobbyMode(inLobby_);
    controls_.loadLayout();  // posicoes salvas dos botoes (pasta gravavel ja definida)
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
    lobby_.resize(width, height);
}

void GameScene::buildMinimap() {
    const int N = 160;
    minimapSize_ = N;
    minimap_.assign(size_t(N) * N * 4, 255);
    const float half = World::kSize * 0.5f;
    for (int j = 0; j < N; ++j) {
        for (int i = 0; i < N; ++i) {
            float x = -half + (float(i) + 0.5f) / float(N) * World::kSize;
            float z = -half + (float(j) + 0.5f) / float(N) * World::kSize;
            float h = world_.terrainHeight(x, z);
            Vec3 c;
            if (h < 0.0f) c = lerp(Vec3(0.40f, 0.82f, 0.80f), Vec3(0.08f, 0.36f, 0.62f), smoothstepf(0.0f, 6.0f, -h));
            else c = world_.terrainColor(x, z, h, world_.slopeAt(x, z));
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

bool GameScene::project(const Mat4& m, const Vec3& p, float& x, float& y) const {
    float cx = m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12];
    float cy = m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13];
    float cw = m.m[3] * p.x + m.m[7] * p.y + m.m[11] * p.z + m.m[15];
    if (cw < 0.2f) return false;
    x = (cx / cw * 0.5f + 0.5f) * float(width_);
    y = (1.0f - (cy / cw * 0.5f + 0.5f)) * float(height_);
    return x > -80.0f && x < float(width_) + 80.0f && y > -80.0f && y < float(height_) + 80.0f;
}

void GameScene::startMatch() {
    profile_.save();
    match_.initWithLoadout(world_, profile_.loadout[0], profile_.loadout[1], Profile::modeBots(profile_.mode));
    player_.reset(world_.spawn());
    camera_.setYaw(world_.spawnYaw());
    peeking_ = returning_ = false;
    lastKills_ = lastHeads_ = 0; wasDead_ = false;
    inLobby_ = false;
    controls_.setLobbyMode(false);
    Animator& an = renderer_.character().anim();
    an.emote(Animator::kNoEmote); an.snap();
}

void GameScene::leaveMatch() {
    profile_.onMatchEnd();
    profile_.save();
    inLobby_ = true;
    lobby_.openPanel(Lobby::kPanelNone);
    controls_.setLobbyMode(true);
    renderer_.character().anim().snap();
}

void GameScene::updateLobby(float dt) {
    lobby_.update(dt);
    float x, y;
    while (controls_.takeTap(x, y)) {
        int a = lobby_.tap(x, y, profile_);
        if (a == kLobbyPlay) { startMatch(); return; }
        if (a == kLobbySettings) controls_.openSettings();
    }
    float dx = controls_.takeLobbyDrag();
    if (controls_.lobbyHeld() && !controls_.settingsOpen() && dx != 0.0f) { lobbyYaw_ += dx * 0.012f; lobbyIdle_ = 0.0f; }
    else { lobbyIdle_ += dt; if (lobbyIdle_ > 2.0f) lobbyYaw_ += wrapAngle(0.0f - lobbyYaw_) * (1.0f - std::exp(-1.5f * dt)); }
    Animator& an = renderer_.character().anim();
    int e = lobby_.takeEmote();
    if (e >= 0) an.emote(e);
    AnimInput ai;   // parado, sem arma
    an.update(dt, ai);
}

void GameScene::update(float dt) {
    time_ += dt;
    if (inLobby_) { updateLobby(dt); return; }
    if (dt > 0.0f) fps_ += (1.0f / dt - fps_) * 0.05f;
    // qualidade adaptativa: se o FPS fica abaixo de 30 por 4 s seguidos, desce um nivel (nunca sobe sozinha)
    adaptTimer_ = fps_ < 30.0f ? adaptTimer_ + dt : 0.0f;
    adaptCooldown_ = std::max(0.0f, adaptCooldown_ - dt);
    if (adaptTimer_ > 4.0f && adaptCooldown_ <= 0.0f && renderer_.quality() != Quality::Low) {
        Quality q = renderer_.quality() == Quality::High ? Quality::Medium : Quality::Low;
        renderer_.setQuality(q);
        LOGI("FPS baixo (%.0f): qualidade reduzida para %d", fps_, int(q));
        match_.say(q == Quality::Low ? "Qualidade: Baixa (FPS baixo)" : "Qualidade: Média (FPS baixo)");
        adaptTimer_ = 0.0f; adaptCooldown_ = 12.0f; fps_ = 45.0f;
    }
    if (controls_.takeLeaveRequest()) { leaveMatch(); return; }
    TouchState in = controls_.consume();
    if (controls_.settingsOpen()) { Hud::updateVisibility(controls_, match_); return; }   // ajustes abertos: jogo pausado
    const GameSettings& gs = controls_.settings();
    const bool playing = match_.phase == Phase::Playing || match_.phase == Phase::Dead;
    const int scope = match_.activeScope();
    const bool aimNow = playing && match_.currentWeapon() != kNoWeapon && (in.fire || match_.scoped);
    const bool scopeFP = scope >= kScope2x;   // 2x, 4x e AWM: visao pela luneta (primeira pessoa)
    float wantDist = match_.phase == Phase::Plane ? 30.0f : (match_.phase == Phase::Freefall ? 8.5f : (match_.phase == Phase::Parachute ? 9.5f : (scopeFP ? 0.05f : (scope == kScopeRedDot ? 2.1f : (aimNow ? 2.4f : 3.4f)))));
    float wantShoulder = playing ? (scopeFP ? 0.0f : (aimNow ? 0.62f : 0.50f)) : 0.0f;
    float wantEye = !playing ? 1.4f : (player_.swimming() ? 1.3f : (match_.prone ? 0.55f : (match_.crouching ? 1.05f : 1.55f)));
    float kk = 1.0f - std::exp(-6.0f * dt);
    camDist_ += (wantDist - camDist_) * kk;
    shoulder_ += (wantShoulder - shoulder_) * kk;
    eye_ += (wantEye - eye_) * kk;
    float wantFov = !playing ? 1.0f : (scope != kScopeNone ? 2.0f * std::atan(std::tan(0.45f) / kScopeMag[scope]) : (aimNow ? 0.85f : 0.95f));
    fov_ += (wantFov - fov_) * (1.0f - std::exp(-14.0f * dt));
    camera_.setFov(fov_);
    camera_.setDistance(camDist_);
    camera_.setShoulder(shoulder_);
    camera_.setEyeHeight(eye_);
    Vec3 target = match_.phase == Phase::Plane ? match_.planePos : match_.playerPosition(player_);
    // olhadinha: camera livre ao redor do personagem (ele nao gira); ao soltar a camera volta para onde estava
    if (in.peek && !peeking_ && match_.phase == Phase::Playing) { peeking_ = true; returning_ = false; peekYaw_ = camera_.yaw(); peekPitch_ = camera_.pitch(); }
    if (!in.peek && peeking_) { peeking_ = false; returning_ = true; }
    if (match_.phase != Phase::Playing) peeking_ = returning_ = false;
    if (returning_) {
        if (std::fabs(in.lookDX) + std::fabs(in.lookDY) > 4.0f) returning_ = false;
        else {
            float k = 1.0f - std::exp(-16.0f * dt), ey = wrapAngle(peekYaw_ - camera_.yaw());
            camera_.setYaw(camera_.yaw() + ey * k);
            camera_.setPitch(camera_.pitch() + (peekPitch_ - camera_.pitch()) * k);
            if (std::fabs(ey) < 0.01f) returning_ = false;
        }
    }
    // sensibilidade 0-200 por tipo de mira (100 = padrao). Com luneta o giro tambem acompanha o zoom (mesmo movimento do dedo = mesmo movimento na tela)
    int sk = peeking_ ? kSensPeek : (scope == kScopeAwm ? kSensAwm : scope == kScope4x ? kSens4x : scope == kScope2x ? kSens2x : scope == kScopeRedDot ? kSensRedDot : kSensGeneral);
    float sens = gs.sensFactor(sk);
    if (scope != kScopeNone && !peeking_) sens *= std::tan(fov_ * 0.5f) / std::tan(0.45f);
    camera_.update(dt, world_, target, in.lookDX / dp_ * 0.0075f * sens, in.lookDY / dp_ * 0.0055f * sens);
    lookRate_ = std::hypot(in.lookDX, in.lookDY) / dp_ / std::max(dt, 1e-4f);
    CameraParams cp = camera_.params();
    CharacterRenderer& ch = renderer_.character();
    Vec3 mm = ch.anim().muzzleModel();
    Vec3 muzzle = Vec3(0, 0, 0);
    {
        Mat4 cm = CharacterRenderer::modelMatrix(player_.pos, player_.yaw);
        muzzle = Vec3(cm.m[0] * mm.x + cm.m[4] * mm.y + cm.m[8] * mm.z + cm.m[12], cm.m[1] * mm.x + cm.m[5] * mm.y + cm.m[9] * mm.z + cm.m[13],
                      cm.m[2] * mm.x + cm.m[6] * mm.y + cm.m[10] * mm.z + cm.m[14]);
    }
    match_.update(dt, in, peeking_ ? peekYaw_ : camera_.yaw(), cp.pos, cp.forward, muzzle, player_, world_);
    if (match_.assistActive) {   // puxaozinho da mira assistida (fraco se o jogador esta arrastando rapido a camera)
        float f = lookRate_ > 700.0f ? 0.35f : 1.0f;
        camera_.addLook(match_.assistYaw * f, match_.assistPitch * f);
    }
    // perfil: abates/cabecas/morte desta partida
    if (match_.kills > lastKills_) {
        int dk = match_.kills - lastKills_, dh = std::min(dk, match_.headshots - lastHeads_);
        for (int i = 0; i < dk; ++i) profile_.onKill(i < dh);
        lastKills_ = match_.kills; lastHeads_ = match_.headshots; profile_.save();
    }
    if (match_.phase == Phase::Dead && !wasDead_) { profile_.onDeath(); profile_.save(); }
    wasDead_ = match_.phase == Phase::Dead;
    Animator& an = ch.anim();
    an.update(dt, match_.animInput(player_));
    if (match_.firedNow) an.fire();
    if (match_.reloadNow) an.reload();
    Hud::updateVisibility(controls_, match_);
}

void GameScene::renderLobby() {
    renderer_.beginLobbyFrame();
    ui_.begin(width_, height_);
    lobby_.drawBackground(ui_);
    ui_.end();
    // camera do lobby: o personagem (em 0,0,0) cai em cima da plataforma do fundo
    float fx, fy, ppm;
    lobby_.anchor(fx, fy, ppm);
    const float fov = 0.5f, visH = float(height_) / ppm, D = visH / (2.0f * std::tan(fov * 0.5f));
    Vec3 eye((float(width_) * 0.5f - fx) / ppm, (fy - float(height_) * 0.5f) / ppm, D);
    CameraParams cp;
    cp.pos = eye; cp.forward = Vec3(0, 0, -1); cp.right = Vec3(1, 0, 0); cp.up = Vec3(0, 1, 0); cp.fovY = fov;
    cp.view = Mat4::lookAt(eye, eye + Vec3(0, 0, -1), Vec3(0, 1, 0));
    renderer_.drawLobbyCharacter(cp, lobbyYaw_);
    ui_.begin(width_, height_);
    lobby_.draw(ui_, profile_, time_);
    if (controls_.settingsOpen()) Hud::drawSettingsPanel(ui_, controls_);
    ui_.end();
}

void GameScene::render() {
    if (inLobby_) { renderLobby(); return; }
    SceneExtras ex;
    ex.showPlayer = match_.phase != Phase::Plane && !(match_.phase == Phase::Playing && camDist_ < 0.5f);   // luneta: sem o corpo na frente da camera
    {
        static const Vec3 tints[6] = {{1.0f, 0.62f, 0.55f}, {0.62f, 0.85f, 1.0f}, {0.75f, 1.0f, 0.62f}, {1.0f, 0.9f, 0.5f}, {0.88f, 0.68f, 1.0f}, {0.7f, 0.7f, 0.74f}};
        for (const Bot& b : match_.bots) if (b.alive || b.deadT < 5.0f) ex.bots.push_back({b.body.pos, b.body.yaw, &b.anim, tints[b.id % 6]});
    }
    if (match_.phase == Phase::Plane) { ex.plane = true; ex.planePos = match_.planePos; ex.planeYaw = match_.planeYaw; ex.propAngle = match_.propAngle; }
    else if (match_.phase == Phase::Freefall || match_.phase == Phase::Parachute) {
        // o aviao continua seguindo a rota depois que o jogador pula
        ex.plane = true; ex.planePos = match_.planePos; ex.planeYaw = match_.planeYaw; ex.propAngle = match_.propAngle;
    }
    if (match_.phase == Phase::Parachute) { ex.canopy = match_.canopy; ex.canopyPos = match_.airPos; ex.canopyYaw = match_.airYaw; }
    static const Vec3 tints[kItemTypeCount] = {{0.95f, 0.60f, 0.25f}, {0.95f, 0.30f, 0.25f}, {0.90f, 0.45f, 0.80f}, {0.55f, 0.30f, 0.95f}, {0.98f, 0.88f, 0.30f}, {0.35f, 0.90f, 0.45f}, {0.40f, 0.65f, 1.0f}};
    for (const LootItem& l : match_.loot) if (!l.taken) ex.loot.push_back({l.pos, tints[l.type]});
    for (const Tracer& t : match_.tracers) ex.tracers.push_back({t.a, t.b});
    const bool playing = match_.phase == Phase::Playing;
    Vec3 pos = match_.playerPosition(player_);
    CameraParams cp = camera_.params();
    renderer_.render(cp, pos, match_.playerYaw(player_), time_, playing && player_.swimming(), &ex);

    ui_.begin(width_, height_);
    // minimapa (canto superior esquerdo)
    const float R = 58.0f * dp_, cx = 14.0f * dp_ + R, cy = 14.0f * dp_ + R;
    ui_.disc(cx, cy, R + 3.0f * dp_, Color{0, 0, 0, 0.35f});
    ui_.minimap(cx, cy, R, 0.92f);
    ui_.disc(cx, cy, R, Color{1, 1, 1, 0.8f}, 0.03f);
    float mx = cx - R + (pos.x / World::kSize + 0.5f) * 2.0f * R;
    float my = cy - R + (pos.z / World::kSize + 0.5f) * 2.0f * R;
    float yaw = match_.playerYaw(player_);
    ui_.disc(mx, my, 5.0f * dp_, Color{1, 1, 1, 1});
    ui_.disc(mx, my, 5.0f * dp_, Color{0.9f, 0.2f, 0.15f, 1}, 0.45f);
    ui_.disc(mx + std::sin(yaw) * 9.0f * dp_, my + std::cos(yaw) * 9.0f * dp_, 2.6f * dp_, Color{1, 0.9f, 0.2f, 1});
    if (match_.phase != Phase::Playing) {  // rota do aviao no minimapa
        float px = cx - R + (match_.planePos.x / World::kSize + 0.5f) * 2.0f * R, pz = cy - R + (match_.planePos.z / World::kSize + 0.5f) * 2.0f * R;
        if (std::hypot(px - cx, pz - cy) < R) ui_.disc(px, pz, 4.0f * dp_, Color{1, 0.8f, 0.1f, 1});
    }
    float heading = std::atan2(cp.forward.x, -cp.forward.z);
    float alt = match_.phase == Phase::Plane ? match_.planePos.y : match_.altitudeAboveGround(world_);
    HudExtras hx;
    hx.scope = match_.activeScope();
    hx.scopeBlend = clampf(1.0f - (camDist_ - 0.05f) / 0.7f, 0.0f, 1.0f);
    {
        Mat4 proj = Mat4::perspective(cp.fovY, float(width_) / float(height_), cp.nearZ, 500.0f);
        Mat4 vp = proj * cp.view;
        float sx, sy;
        if (playing) {
            for (const Bot& b : match_.bots) {
                if (!b.alive) continue;
                float dx = b.body.pos.x - cp.pos.x, dz = b.body.pos.z - cp.pos.z, d = std::hypot(dx, dz);
                if (d > 90.0f) continue;
                if (project(vp, b.body.pos + Vec3(0, b.headY() + 0.42f, 0), sx, sy)) hx.labels.push_back({sx, sy, b.health / 100.0f, b.id, clampf(26.0f / std::max(d, 6.0f), 0.55f, 1.0f)});
            }
            for (const DamagePop& p : match_.pops) {
                float age = 1.0f - p.life / 0.95f;
                if (project(vp, p.pos + Vec3(0, age * 0.9f, 0), sx, sy)) hx.pops.push_back({sx + p.dx * 60.0f * dp_, sy, p.dmg, p.head, clampf(p.life * 3.0f, 0.0f, 1.0f), (p.head ? 1.25f : 1.0f) * (1.0f + 0.35f * std::max(0.0f, 1.0f - age * 6.0f))});
            }
        }
    }
    Hud::draw(ui_, controls_, match_, player_, pos, heading, fps_, alt, &hx);
    ui_.end();
}

}  // namespace br
