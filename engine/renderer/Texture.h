#pragma once
#include <GLES3/gl3.h>
#include "math/Math.h"

namespace br {

// Textura 2D carregada de um PNG/JPG dos assets (decodificado com stb_image).
struct Texture {
    GLuint id = 0;
    int width = 0, height = 0;
    Vec3 horizonColor;  // media das cores numa faixa de linhas (usada como cor da nevoa)

    // rowFrac0..rowFrac1: faixa vertical (0 = topo, 1 = base) usada para calcular horizonColor.
    bool load(const char* assetName, float rowFrac0, float rowFrac1);
    void destroy();
};

}  // namespace br
