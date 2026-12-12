#include "renderer/Texture.h"
#include <vector>
#include "core/Log.h"
#include "platform/Assets.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "third_party/stb_image.h"

namespace br {

bool Texture::load(const char* assetName, float r0, float r1) {
    std::vector<uint8_t> file;
    if (!assets::read(assetName, file)) return false;
    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory(file.data(), int(file.size()), &w, &h, &comp, 3);
    if (!px) { LOGE("Texture: falha ao decodificar %s: %s", assetName, stbi_failure_reason()); return false; }

    int y0 = int(clampf(r0, 0, 1) * float(h)), y1 = int(clampf(r1, 0, 1) * float(h));
    if (y1 <= y0) y1 = y0 + 1;
    double sum[3] = {0, 0, 0};
    for (int y = y0; y < y1 && y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < 3; ++c) sum[c] += px[(size_t(y) * w + x) * 3 + c];
    const double n = double(y1 - y0) * double(w) * 255.0;
    horizonColor = Vec3(float(sum[0] / n), float(sum[1] / n), float(sum[2] / n));

    GLint maxSize = 2048;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
    std::vector<unsigned char> small;
    const unsigned char* upload = px;
    int uw = w, uh = h;
    while (uw > maxSize || uh > maxSize) {  // reduz pela metade se o aparelho nao suporta o tamanho
        int nw = uw / 2, nh = uh / 2;
        std::vector<unsigned char> next(size_t(nw) * nh * 3);
        for (int y = 0; y < nh; ++y)
            for (int x = 0; x < nw; ++x)
                for (int c = 0; c < 3; ++c) {
                    int a = upload[(size_t(2 * y) * uw + 2 * x) * 3 + c], b = upload[(size_t(2 * y) * uw + 2 * x + 1) * 3 + c];
                    int d = upload[(size_t(2 * y + 1) * uw + 2 * x) * 3 + c], e = upload[(size_t(2 * y + 1) * uw + 2 * x + 1) * 3 + c];
                    next[(size_t(y) * nw + x) * 3 + c] = static_cast<unsigned char>((a + b + d + e + 2) / 4);
                }
        small.swap(next);
        upload = small.data();
        uw = nw; uh = nh;
    }

    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, uw, uh, 0, GL_RGB, GL_UNSIGNED_BYTE, upload);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);          // 360 graus: envolve na horizontal
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    stbi_image_free(px);
    width = uw; height = uh;
    LOGI("Texture %s: %dx%d (fog %.2f %.2f %.2f)", assetName, uw, uh, horizonColor.x, horizonColor.y, horizonColor.z);
    return true;
}

void Texture::destroy() {
    if (id) glDeleteTextures(1, &id);
    id = 0;
}

}  // namespace br
