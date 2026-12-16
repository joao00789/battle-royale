#pragma once
#include <GLES3/gl3.h>
#include <cstdint>
#include <vector>

namespace br {

// Textura 2D do motor. Dois usos: imagem (PNG empacotado) e mapa de alturas em ponto flutuante (R16F).
class Texture {
public:
    // Carrega PNG/JPG do pacote de assets. downscale = 1, 2, 4... (reduz na CPU por media de blocos, para economizar memoria).
    // Gera mipmaps e usa filtro trilinear. repeatU: true repete na horizontal (panorama equiretangular).
    bool loadImage(const char* assetPath, int downscale, bool repeatU);
    // PNG com transparencia (icones da interface): RGBA, mipmaps, borda clamp.
    bool loadImageRGBA(const char* assetPath);
    // Mapa de alturas: n x n valores (metros) -> textura R16F com filtro bilinear e borda "clamp".
    bool createHeightmap(const std::vector<float>& heights, int n);
    void bind(int unit) const;
    void destroy();
    bool valid() const { return id_ != 0; }
    int width() const { return w_; }
    int height() const { return h_; }
    // Cor media (RGB 0..1) de uma faixa de linhas da imagem original recem-carregada (usada para a cor da neblina).
    const float* lastSampleRGB() const { return sample_; }

private:
    GLuint id_ = 0;
    int w_ = 0, h_ = 0;
    float sample_[3] = {0.7f, 0.85f, 1.0f};
};

uint16_t floatToHalf(float f);

}  // namespace br
