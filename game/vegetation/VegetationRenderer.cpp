#include "vegetation/VegetationRenderer.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include "assets/ProceduralModels.h"
#include "core/Log.h"
#include "math/Noise.h"

namespace br {

namespace {

constexpr float kCellSize = 48.0f;
constexpr int kCells = int(kWorldSize / kCellSize) + 1;  // 27
constexpr float kCellRadius = 56.0f;

// categorias pequenas que entram no controle de densidade da qualidade
bool isDetail(int c) {
    return c == kGrass || c == kTallGrass || c == kFlower || c == kFern || c == kMushroom || c == kGroundCover || c == kReed || c == kTropical;
}
bool isDoubleSided(int c) { return c != kRock && c != kHouse; }

float drawDist(int c, const QualitySettings& q) {
    float s = q.drawDistScale;
    switch (c) {
        case kTree: return std::min(420.0f * s, q.fogEnd * 0.92f);  // alem da neblina a arvore nem aparece
        case kPalm: return 380.0f * s;
        case kRock: return 280.0f * s;
        case kBush: return 170.0f * s;
        case kHouse: return 450.0f * s;
        case kGrass: return q.grassDist;
        case kTallGrass: return q.grassDist * 0.9f;
        case kFlower: return 75.0f * s;
        case kFern: return 95.0f * s;
        case kMushroom: return 55.0f * s;
        case kLog: return 170.0f * s;
        case kGroundCover: return 50.0f * s;
        case kTropical: return 150.0f * s;
        default: return 130.0f * s;
    }
}

Instance makeInstance(const Placement& p) {
    Mat4 m = Mat4::trs(p.pos, p.up, p.yaw, Vec3(p.scale, p.scale * p.squash, p.scale));
    Instance in;
    std::memcpy(in.m, m.m, sizeof(in.m));
    in.tint[0] = p.tint.x; in.tint[1] = p.tint.y; in.tint[2] = p.tint.z;
    in.pad = 0.0f;
    return in;
}

}  // namespace

bool VegetationRenderer::init(const World& world, Quality q) {
    world_ = &world;
    quality_ = q;
    qs_ = qualityPreset(q);
    for (int c = 0; c < kCategoryCount; ++c)
        for (int v = 0; v < kVariantCount[c]; ++v) {
            models_[c][v][0].upload(models::buildModel(c, v, 0));
            bool hasLod = c == kTree || c == kPalm || c == kBush;
            if (hasLod) models_[c][v][1].upload(models::buildModel(c, v, 1));
            if (c == kTree) { models_[c][v][2].upload(models::buildModel(c, v, 2)); models_[c][v][3].upload(models::buildModel(c, v, 3)); }
        }
    rebuildBatches();
    return true;
}

void VegetationRenderer::setQuality(Quality q) {
    quality_ = q;
    qs_ = qualityPreset(q);
    rebuildBatches();
}

void VegetationRenderer::rebuildBatches() {
    for (Batch& b : batches_) b.buf.destroy();
    batches_.clear();
    instances_ = 0;
    std::map<uint64_t, std::vector<Instance>> groups;
    const float half = World::kSize * 0.5f;
    const std::vector<Placement>& props = world_->props();
    for (size_t i = 0; i < props.size(); ++i) {
        const Placement& p = props[i];
        if (isDetail(p.category)) {
            float keep = float(hashU32(uint32_t(i) * 2654435761u) & 0xFFFFu) / 65535.0f;
            if (keep > qs_.vegetationDensity) continue;
        }
        if (p.category == kTree) {   // qualidade menor = menos arvores (so as copas mais distantes entre si somem; ainda ha floresta)
            float keep = float(hashU32(uint32_t(i) * 2246822519u + 7u) & 0xFFFFu) / 65535.0f;
            if (keep > 0.55f + 0.45f * qs_.vegetationDensity) continue;
        }
        int cx = std::max(0, std::min(kCells - 1, int((p.pos.x + half) / kCellSize)));
        int cz = std::max(0, std::min(kCells - 1, int((p.pos.z + half) / kCellSize)));
        uint64_t key = (uint64_t(p.category) << 48) | (uint64_t(p.variant) << 40) | (uint64_t(cx) << 20) | uint64_t(cz);
        groups[key].push_back(makeInstance(p));
    }
    for (auto& kv : groups) {
        Batch b;
        b.category = int(kv.first >> 48);
        b.variant = int((kv.first >> 40) & 0xFF);
        int cx = int((kv.first >> 20) & 0xFFFFF), cz = int(kv.first & 0xFFFFF);
        b.center = Vec3(-half + (float(cx) + 0.5f) * kCellSize, 6.0f, -half + (float(cz) + 0.5f) * kCellSize);
        b.buf.upload(kv.second);
        instances_ += kv.second.size();
        batches_.push_back(std::move(b));
    }
    LOGI("Vegetacao: %zu instancias em %zu lotes", instances_, batches_.size());
}

void VegetationRenderer::draw(const CameraParams& cam, const Frustum& frustum) {
    drawCalls_ = 0; tris_ = 0; for (long long& c : catTris_) c = 0;
    for (const Batch& b : batches_) {
        float dx = b.center.x - cam.pos.x, dz = b.center.z - cam.pos.z;
        float dist = std::sqrt(dx * dx + dz * dz);
        if (dist - kCellRadius > drawDist(b.category, qs_)) continue;
        if (!frustum.sphereVisible(b.center, kCellRadius)) continue;
        bool ds = isDoubleSided(b.category);
        if (ds == cull_) {  // cull_ = true significa culling ligado
            cull_ = !ds;
            if (cull_) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
        }
        int lod = 0;
        if (b.category == kTree) lod = dist > qs_.treeLodDist * 2.2f ? 3 : (dist > qs_.treeLodDist * 1.1f ? 2 : (dist > qs_.treeLodDist * 0.26f ? 1 : 0));
        else if (b.category == kPalm) lod = dist > qs_.treeLodDist ? 1 : 0;
        else if (b.category == kBush) lod = dist > qs_.treeLodDist * 0.7f ? 1 : 0;
        models_[b.category][b.variant][lod].draw(b.buf);
        tris_ += (long long)models_[b.category][b.variant][lod].indexCount() / 3 * b.buf.count();
        catTris_[b.category] += (long long)models_[b.category][b.variant][lod].indexCount() / 3 * b.buf.count();
        ++drawCalls_;
    }
    if (!cull_) { glEnable(GL_CULL_FACE); cull_ = true; }
}

void VegetationRenderer::shutdown() {
    for (auto& a : models_) for (auto& r : a) for (Mesh& m : r) m.destroy();
    for (Batch& b : batches_) b.buf.destroy();
    batches_.clear();
}

}  // namespace br
