#include "renderer/Texture.h"
#include <algorithm>
#include <cstring>
#include <cmath>
#include "core/Assets.h"
#include "core/Log.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "third_party/stb_image.h"

namespace br {

uint16_t floatToHalf(float f) {
    uint32_t x;
    std::memcpy(&x, &f, 4);
    uint32_t sign = (x >> 16) & 0x8000u;
    int32_t exp = int32_t((x >> 23) & 0xFF) - 127 + 15;
    uint32_t mant = x & 0x7FFFFFu;
    if (exp <= 0) {
        if (exp < -10) return uint16_t(sign);
        mant |= 0x800000u;
        uint32_t shift = uint32_t(14 - exp);
        uint32_t half = mant >> shift;
        if ((mant >> (shift - 1)) & 1u) ++half;  // arredonda
        return uint16_t(sign | half);
    }
    if (exp >= 31) return uint16_t(sign | 0x7C00u);
    uint32_t half = sign | (uint32_t(exp) << 10) | (mant >> 13);
    if (mant & 0x1000u) ++half;
    return uint16_t(half);
}

bool Texture::loadImage(const char* assetPath, int downscale, bool repeatU) {
    std::vector<uint8_t> file;
    if (!assets::read(assetPath, file)) return false;
    int w = 0, h = 0, comp = 0;
    stbi_uc* px = stbi_load_from_memory(file.data(), int(file.size()), &w, &h, &comp, 3);
    file.clear();
    file.shrink_to_fit();
    if (!px) { LOGE("Falha ao decodificar %s: %s", assetPath, stbi_failure_reason()); return false; }

    // cor media das 8 linhas logo acima do horizonte (cor da neblina combinando com o ceu)
    {
        int y0 = std::max(0, h * 1000 / 1056 - 8), y1 = std::min(h, h * 1000 / 1056 + 4);
        double sum[3] = {0, 0, 0};
        long cnt = 0;
        for (int y = y0; y < y1; ++y)
            for (int x = 0; x < w; x += 4) { const stbi_uc* p = px + (size_t(y) * w + x) * 3; sum[0] += p[0]; sum[1] += p[1]; sum[2] += p[2]; ++cnt; }
        if (cnt) for (int c = 0; c < 3; ++c) sample_[c] = float(sum[c] / double(cnt) / 255.0);
    }

    std::vector<uint8_t> small;
    const uint8_t* data = px;
    int dw = w, dh = h;
    if (downscale > 1) {
        dw = w / downscale; dh = h / downscale;
        small.resize(size_t(dw) * dh * 3);
        for (int y = 0; y < dh; ++y)
            for (int x = 0; x < dw; ++x) {
                int acc[3] = {0, 0, 0};
                for (int yy = 0; yy < downscale; ++yy)
                    for (int xx = 0; xx < downscale; ++xx) {
                        const stbi_uc* p = px + (size_t(y * downscale + yy) * w + (x * downscale + xx)) * 3;
                        acc[0] += p[0]; acc[1] += p[1]; acc[2] += p[2];
                    }
                int n = downscale * downscale;
                uint8_t* o = &small[(size_t(y) * dw + x) * 3];
                o[0] = uint8_t(acc[0] / n); o[1] = uint8_t(acc[1] / n); o[2] = uint8_t(acc[2] / n);
            }
        data = small.data();
    }

    destroy();
    glGenTextures(1, &id_);
    glBindTexture(GL_TEXTURE_2D, id_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, dw, dh, 0, GL_RGB, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeatU ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    stbi_image_free(px);
    w_ = dw; h_ = dh;
    LOGI("Textura %s: %dx%d (original %dx%d)", assetPath, dw, dh, w, h);
    return true;
}

bool Texture::loadImageRGBA(const char* assetPath) {
    std::vector<uint8_t> file;
    if (!assets::read(assetPath, file)) return false;
    int w = 0, h = 0, comp = 0;
    stbi_uc* px = stbi_load_from_memory(file.data(), int(file.size()), &w, &h, &comp, 4);
    if (!px) { LOGE("Falha ao decodificar %s: %s", assetPath, stbi_failure_reason()); return false; }
    destroy();
    glGenTextures(1, &id_);
    glBindTexture(GL_TEXTURE_2D, id_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    stbi_image_free(px);
    w_ = w; h_ = h;
    return true;
}

bool Texture::createHeightmap(const std::vector<float>& heights, int n) {
    if (int(heights.size()) < n * n) return false;
    std::vector<uint16_t> half(size_t(n) * n);
    for (size_t i = 0; i < half.size(); ++i) half[i] = floatToHalf(heights[i]);
    destroy();
    glGenTextures(1, &id_);
    glBindTexture(GL_TEXTURE_2D, id_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, n, n, 0, GL_RED, GL_HALF_FLOAT, half.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    w_ = h_ = n;
    return true;
}

void Texture::bind(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, id_);
}

void Texture::destroy() {
    if (id_) glDeleteTextures(1, &id_);
    id_ = 0;
    w_ = h_ = 0;
}

}  // namespace br
