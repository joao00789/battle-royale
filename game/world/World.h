#pragma once
#include <cstdint>
#include <vector>
#include "math/Math.h"

namespace br {

enum Category { kTree = 0, kPalm, kRock, kBush, kHouse, kGrass, kFlower, kCategoryCount };
inline constexpr int kVariantCount[kCategoryCount] = {4, 2, 4, 2, 3, 2, 3};

// Dimensoes das casas (usadas pelo modelo e pela colisao)
inline constexpr float kHouseHalfW[3] = {3.0f, 3.6f, 2.5f};
inline constexpr float kHouseHalfD[3] = {2.6f, 3.0f, 2.4f};
inline constexpr float kHouseWall[3] = {2.6f, 3.0f, 2.4f};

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

// Mundo: ilha gerada proceduralmente (terreno, vilas, vegetacao, pedras, casas)
class World {
public:
    static constexpr float kSize = 640.0f;  // lado do mapa em metros (centrado em 0,0)

    static float height(float x, float z);
    static float slope(float x, float z);

    void generate(uint32_t seed);

    // Cor do chao (areia, grama, rocha, trilha, sombra de objetos)
    Vec3 terrainColor(float x, float z, float h, float slope) const;

    const std::vector<Placement>& props() const { return props_; }
    const std::vector<CircleCollider>& circles() const { return circles_; }
    const std::vector<BoxCollider>& boxes() const { return boxes_; }
    const std::vector<Village>& villages() const { return villages_; }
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
    std::vector<Occ> occ_;
    std::vector<Caster> casters_;
    std::vector<std::vector<int>> occGrid_;
    std::vector<std::vector<int>> casterGrid_;
    Vec3 spawn_;
};

}  // namespace br
