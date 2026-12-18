#pragma once
#include "camera/Camera.h"
#include "character/CharacterRenderer.h"
#include "environment/SkyRenderer.h"
#include "math/Math.h"
#include "renderer/Mesh.h"
#include "renderer/Quality.h"
#include "renderer/Shader.h"
#include "vegetation/LeafParticles.h"
#include "vegetation/VegetationRenderer.h"
#include "water/WaterRenderer.h"
#include "world/TerrainRenderer.h"
#include "world/World.h"

namespace br {

// Renderizador forward em ordem: ceu (panorama anime) -> terreno (LOD) -> vegetacao/casas (instancing) -> jogador -> agua -> sombra.
// Cada modulo (SkyRenderer, TerrainRenderer, VegetationRenderer, WaterRenderer) cuida dos proprios recursos de GPU.
// Elementos extras da partida (todos opcionais): aviao, paraquedas, itens no chao e tracos de tiro.
struct SceneExtras {
    bool showPlayer = true;
    bool plane = false; Vec3 planePos; float planeYaw = 0.0f, propAngle = 0.0f;
    float canopy = 0.0f; Vec3 canopyPos; float canopyYaw = 0.0f;   // canopy > 0 desenha o paraquedas aberto na proporcao
    struct Loot { Vec3 pos; Vec3 tint; };
    std::vector<Loot> loot;
    struct Beam { Vec3 a, b; };
    std::vector<Beam> tracers;
    struct Bot { Vec3 pos; float yaw; const Animator* anim; Vec3 tint; };   // bots (cada um com o proprio esqueleto)
    std::vector<Bot> bots;
    bool zone = false; float zoneX = 0, zoneZ = 0, zoneR = 0;   // parede translucida da zona segura
};

class Renderer {
public:
    bool init(const World& world, Quality quality = Quality::Medium);   // tudo de uma vez
    // inicializacao em etapas (tela de carregamento): chame com stage = 0..kInitStages-1, em ordem
    static constexpr int kInitStages = 5;
    bool initStage(const World& world, Quality quality, int stage);
    void shutdown();
    void resize(int width, int height);
    void setQuality(Quality q);
    Quality quality() const { return quality_; }
    void render(const CameraParams& cam, const Vec3& playerPos, float playerYaw, float time, bool swimming = false, const SceneExtras* extras = nullptr);

    int width() const { return width_; }
    int height() const { return height_; }
    int lastDrawCalls() const { return vegetation_.lastDrawCalls() + terrain_.lastDrawn() + 4; }
    long long lastTriangles() const { return vegetation_.lastTriangles(); }
    long long categoryTriangles(int c) const { return vegetation_.categoryTriangles(c); }
    float farZ() const { return qs_.farZ; }
    CharacterRenderer& character() { return character_; }
    // lobby: limpa a tela, depois desenha so o personagem (animado) por cima do fundo 2D
    void beginLobbyFrame();
    void drawLobbyCharacter(const CameraParams& cam, float yaw);

private:
    struct Uniforms { GLint viewProj, time, lightDir, camPos, fogColor, fogStart, fogEnd, alpha; };
    static Uniforms locate(const Shader& s);
    void applyCommon(const Uniforms& u, const Mat4& viewProj, const CameraParams& cam, float time, const Vec3& fog) const;

    const World* world_ = nullptr;
    Quality quality_ = Quality::Medium;
    QualitySettings qs_{};
    Shader prop_, terrainShader_;
    Uniforms pu_{}, tu_{};
    SkyRenderer sky_;
    TerrainRenderer terrain_;
    VegetationRenderer vegetation_;
    WaterRenderer water_;
    LeafParticles leaves_;
    CharacterRenderer character_;
    float lastTime_ = -1.0f;
    Mesh playerMesh_, shadowMesh_, lootMesh_, beamMesh_, canopyMesh_, planeBody_, planeProp_[4], zoneMesh_;
    Vec3 propPivot_[4];
    bool planeOk_ = false;
    InstanceBuffer planeInst_[5], canopyInst_, lootInst_, beamInst_;
    InstanceBuffer playerInst_, shadowInst_, zoneInst_;
    int width_ = 1, height_ = 1;
};

}  // namespace br
