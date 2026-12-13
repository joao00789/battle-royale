#pragma once
#include <vector>
#include "math/Math.h"
#include "math/Noise.h"
#include "renderer/MeshBuilder.h"

namespace br {
namespace models {

inline Vec3 C(float r, float g, float b) { return Vec3(r, g, b); }

// Paleta de folhagem em 4 tons: sombra, meio, luz e realce amarelo-limao (estilo animacao japonesa)
struct FoliagePalette { Vec3 dark, mid, light, high; };

inline Vec3 foliageColor(const FoliagePalette& p, float t) {
    t = clampf(t, 0.0f, 1.0f);
    if (t < 0.40f) return lerp(p.dark, p.mid, t / 0.40f);
    if (t < 0.72f) return lerp(p.mid, p.light, (t - 0.40f) / 0.32f);
    return lerp(p.light, p.high, (t - 0.72f) / 0.28f);
}

// Volume de folhagem: miolo fechado (sem buracos) + cartoes de folha em formato de recorte que dao a silhueta irregular.
// lod 0 = completo, 1 = simples (so miolo + poucas folhas). sway: peso do vento.
void addFoliagePuff(Builder& b, Rng& rng, const Vec3& center, const Vec3& radii, const FoliagePalette& pal,
                    int lod, float cardSize, float swayScale, float yBase, float yTop);

// colisor circular local (sem escala), derivado da malha
struct ColliderCircle { float x, z, r, top; };

MeshData broadleafTree(int variant, int lod);
MeshData palmTree(int variant, int lod);
MeshData rock(int variant, std::vector<ColliderCircle>* colliders = nullptr);
MeshData bush(int variant, int lod);
MeshData fern(int variant);
MeshData mushroom(int variant);
MeshData fallenLog(int variant, float* halfLen = nullptr, float* radius = nullptr);
MeshData grassTuft(int variant);
MeshData tallGrass(int variant);
MeshData flower(int variant);
MeshData groundCover(int variant);
MeshData tropicalPlant(int variant);
MeshData reed(int variant);
MeshData house(int variant);

}  // namespace models
}  // namespace br
