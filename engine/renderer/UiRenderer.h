#pragma once
#include <GLES3/gl3.h>
#include <cstdint>
#include <string>
#include <vector>
#include "renderer/Shader.h"

namespace br {

struct Color { float r, g, b, a; };

// Desenho 2D (HUD): discos, aneis, icones de seta e minimapa. Coordenadas em pixels.
class UiRenderer {
public:
    bool init();
    void shutdown();
    void setMinimap(const std::vector<uint8_t>& rgba, int size);
    void begin(int width, int height);
    void end();

    void disc(float cx, float cy, float r, const Color& c, float ring = 0.0f);
    void chevron(float cx, float cy, float r, const Color& c, bool doubleChevron);
    void minimap(float cx, float cy, float r, float alpha);

    // Retangulos e texto (fonte 5x7 so com maiusculas/numeros). Ficam em lote e sao desenhados em end(), por cima do resto.
    void rect(float x, float y, float w, float h, const Color& c);
    void text(float x, float y, float unit, const std::string& s, const Color& c);
    static float textWidth(const std::string& s, float unit) { return s.empty() ? 0.0f : (float(s.size()) * 6.0f - 1.0f) * unit; }

private:
    void quad(int mode, float cx, float cy, float r, const Color& c, float ring);

    Shader shader_, rectShader_;
    GLint uRectScreen_ = -1;
    GLuint rectVao_ = 0, rectVbo_ = 0;
    std::vector<float> rectVerts_;  // x, y, r, g, b, a por vertice
    GLint uScreen_ = -1, uCenter_ = -1, uHalf_ = -1, uMode_ = -1, uColor_ = -1, uRing_ = -1, uAA_ = -1, uTex_ = -1;
    GLuint vao_ = 0, minimapTex_ = 0;
    float sw_ = 1, sh_ = 1;
};

}  // namespace br
