#pragma once
#include <cstdint>
#include <vector>
#include "math/Math.h"

namespace br {

enum Category { kTree = 0, kPalm, kRock, kBush, kHouse, kGrass, kFlower, kFern, kMushroom, kLog, kCategoryCount };
inline constexpr int kVariantCount[kCategoryCount] = {4, 2, 4, 2, 3, 2, 3, 2, 2, 2};

// Dimensoes das casas (usadas pelo modelo e pela colisao). Casas ocas, SEM porta: o vao da entrada fica na frente (+z local).
inline constexpr float kHouseHalfW[3] = {3.0f, 3.6f, 2.5f};
inline constexpr float kHouseHalfD[3] = {2.6f, 3.0f, 2.4f};
inline constexpr float kHouseWall[3] = {2.6f, 3.0f, 2.4f};
inline constexpr float kHouseWallT = 0.28f;      // espessura das paredes
inline constexpr float kHouseDoorHalfW = 0.70f;  // metade da largura do vao da entrada
inline constexpr float kHouseFloorY = 0.3f;      // altura do piso no modelo (origem do modelo = base da fundacao)

struct Placement {
    int category;
    int variant;
    Vec3 pos;
    float yaw;
    float scale;
    Vec3 tint;
};

struct CircleCollider { float x, z, r, y0, y1; };
struct BoxCollider { float x, z, hx, hz, yaw, y0, y1; };
struct PathSegment { float x0, z0, x1, z1; };
struct Village { float x, z; };
struct Canopy { float x, y, z, r; };  // esfera aproximada da copa de uma arvore (so usada p/ a camera nao entrar nela)
// Ponto de loot dentro de uma casa (armas/equipamentos): posicao no mundo. A coleta ainda nao esta implementada.
struct LootSpot { Vec3 pos; int house; };

// Mundo: ilha gerada proceduralmente (terreno, vilas, vegetacao, pedras, casas)
class World {
public:
    static constexpr float kSize = 1280.0f;             // lado do mapa em metros (centrado em 0,0); antes 640
    static constexpr float kScale = kSize / 640.0f;     // fator de escala em relacao ao mapa original

    static float height(float x, float z);       // altura final (terreno base + plataformas planas sob as casas)
    static float baseHeight(float x, float z);   // so o terreno procedural
    static float slope(float x, float z);

    void generate(uint32_t seed);

    // Cor do chao (areia, grama, rocha, trilha, sombra de objetos)
    Vec3 terrainColor(float x, float z, float h, float slope) const;

    const std::vector<Placement>& props() const { return props_; }
    const std::vector<CircleCollider>& circles() const { return circles_; }
    const std::vector<BoxCollider>& boxes() const { return boxes_; }
    const std::vector<Village>& villages() const { return villages_; }
    const std::vector<LootSpot>& lootSpots() const { return lootSpots_; }

    // Puxa a camera para perto do alvo se uma parede estiver no caminho (para nao ficar "do lado de fora" da casa).
    void clipCamera(const Vec3& target, Vec3& camPos) const;
    Vec3 spawn() const { return spawn_; }

private:
    struct Occ { float x, z, r; };
    struct Caster { float x, z, r, strength; };

    float pathFactor(float x, float z) const;
    float shadowAt(float x, float z) const;
    bool isFree(float x, float z, float r) const;
    void addOcc(float x, float z, float r);
    void addCaster(float x, float z, float r, float strength);
    void buildCasterGrid();
    void addProp(int cat, int var, float x, float z, float yOffset, float yaw, float scale, const Vec3& tint);

    std::vector<Placement> props_;
    std::vector<CircleCollider> circles_;
    std::vector<BoxCollider> boxes_;
    std::vector<PathSegment> paths_;
    std::vector<Village> villages_;
    std::vector<LootSpot> lootSpots_;
    std::vector<Canopy> canopies_;
    std::vector<Occ> occ_;
    std::vector<Caster> casters_;
    std::vector<std::vector<int>> occGrid_;
    std::vector<std::vector<int>> casterGrid_;
    Vec3 spawn_;
};

}  // namespace br
