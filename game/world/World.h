#pragma once
#include <cstdint>
#include <vector>
#include "math/Math.h"
#include "vegetation/VegetationConfig.h"
#include "world/HouseSpec.h"
#include "world/TerrainFunction.h"

namespace br {

enum Category {
    kTree = 0, kPalm, kRock, kBush, kHouse, kGrass, kFlower, kFern, kMushroom, kLog, kTallGrass, kGroundCover,
    kTropical, kReed, kCategoryCount
};
inline constexpr int kMaxVariants = 8;
// arvores: 0 grande redonda, 1 alta estreita, 2 copa larga, 3 pequena, 4 tronco torto, 5 densa, 6 cerejeira
// rochas: 0 media com musgo, 1 baixa larga, 2 alta, 3 grupo, 4 pequena, 5 grande, 6 meio enterrada, 7 de margem
// toras: 0 inteira, 1 quebrada, 2 com musgo, 3 meio enterrada | grama: 0 baixa, 1 densa, 2 com florzinhas
// cobertura do chao: 0 folhas caidas, 1 galhos, 2 trevos, 3 pedrinhas com plantas | juncos: 0 junco, 1 vitoria-regia
inline constexpr int kVariantCount[kCategoryCount] = {4, 2, 8, 3, 4, 3, 3, 2, 3, 4, 2, 4, 2, 2};

struct Placement {
    int category;
    int variant;
    Vec3 pos;
    float yaw;
    float scale;
    Vec3 tint;
    Vec3 up = Vec3(0, 1, 0);  // eixo vertical do objeto (normal do terreno suavizada, quando apropriado)
    float squash = 1.0f;      // escala extra em Y
};

struct CircleCollider { float x, z, r, y0, y1; };
struct BoxCollider { float x, z, hx, hz, yaw, y0, y1; };
struct PathSegment { float x0, z0, x1, z1; };
struct Village { float x, z; };
struct HouseInfo { float x, z, y, yaw; int variant; };  // y = terreno aplainado sob a casa
struct LootSpot { Vec3 pos; int house; };
struct Pad { float x, z, inner, outer, level; };

// Mundo: ilha gerada proceduralmente (terreno, lagos e rios, vilas, vegetacao, pedras, casas).
// A grade de alturas (celulas de 2 m) e a fonte unica de verdade: o terreno desenhado, a agua,
// os objetos e o jogador usam os mesmos valores, entao nada flutua nem fica enterrado.
class World {
public:
    static constexpr float kSize = kWorldSize;
    static constexpr int kGridCells = 640;                       // celulas por lado
    static constexpr int kGridN = kGridCells + 1;                // vertices por lado
    static constexpr float kCell = kSize / float(kGridCells);    // 2 m

    // Altura exata (funcao). Usada para montar a grade; para consultas em tempo real use terrainHeight/groundHeight.
    static float height(float x, float z);

    void generate(uint32_t seed, const VegetationConfig& cfg = VegetationConfig());

    // ---- consultas rapidas (grade) ----
    float terrainHeight(float x, float z) const;   // mesma triangulacao da malha do terreno
    float groundHeight(float x, float z, float y = -1e9f) const;  // y = altura dos pes: so assim o telhado das casas em L conta como chao    // terreno ou piso de casa
    Vec3 normalAt(float x, float z) const;
    float slopeAt(float x, float z) const;
    const std::vector<float>& heightGrid() const { return grid_; }

    // Cor do chao (areia, grama, rocha, trilha, sombra de objetos)
    Vec3 terrainColor(float x, float z, float h, float slope) const;
    // distancia ate a agua (m): negativa dentro. Considera mar (y=0), lagos e rios. level = nivel da agua.
    float waterDistance(float x, float z, float h, float* level = nullptr) const;
    float pathFactor(float x, float z) const;

    const std::vector<Placement>& props() const { return props_; }
    const std::vector<CircleCollider>& circles() const { return circles_; }
    const std::vector<BoxCollider>& boxes() const { return boxes_; }
    // Colisores perto de (x,z): indices em circles()/boxes() (grade de 16 m, cada colisor registrado com 1 m de folga).
    // Muito mais rapido que varrer todos (tiros, IA dos bots, colisao).
    const std::vector<int>& nearCircles(float x, float z) const { return cellList(cellCircles_, x, z); }
    const std::vector<int>& nearBoxes(float x, float z) const { return cellList(cellBoxes_, x, z); }
    const std::vector<Village>& villages() const { return villages_; }
    const std::vector<HouseInfo>& houses() const { return houses_; }
    const std::vector<LootSpot>& lootSpots() const { return loot_; }
    Vec3 spawn() const { return spawn_; }
    float spawnYaw() const { return spawnYaw_; }   // direcao inicial da camera/jogador
    Vec3 demoCenter() const { return demoCenter_; }

    // ---- API de construcao (usada pelos modulos de distribuicao em vegetation/) ----
    bool isFree(float x, float z, float r) const;
    void addOcc(float x, float z, float r);
    void addCaster(float x, float z, float r, float strength);
    void addProp(const Placement& p);
    void addCircle(const CircleCollider& c) { circles_.push_back(c); }
    void addBox(const BoxCollider& b) { boxes_.push_back(b); }
    bool isBuildable(float x, float z, float radius) const;
    const VegetationConfig& config() const { return cfg_; }
    float forestAmount(float x, float z) const;

private:
    struct Occ { float x, z, r; };
    struct Caster { float x, z, r, strength; };

    void buildHeightGrid();
    void buildColliderGrid();
    const std::vector<int>& cellList(const std::vector<std::vector<int>>& g, float x, float z) const;
    float shadowAt(float x, float z) const;
    void buildCasterGrid();
    void placeVillagesAndHouses(uint32_t seed);
    void placeSpawn();

    std::vector<float> grid_;
    std::vector<Placement> props_;
    std::vector<CircleCollider> circles_;
    std::vector<BoxCollider> boxes_;
    std::vector<PathSegment> paths_;
    std::vector<Village> villages_;
    std::vector<HouseInfo> houses_;
    std::vector<LootSpot> loot_;
    std::vector<Occ> occ_;
    std::vector<Caster> casters_;
    std::vector<std::vector<int>> occGrid_;
    std::vector<std::vector<int>> cellCircles_, cellBoxes_;
    std::vector<std::vector<int>> casterGrid_;
    VegetationConfig cfg_;
    Vec3 spawn_, demoCenter_;
    float spawnYaw_ = 0.0f;
};

}  // namespace br
