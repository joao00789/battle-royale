#pragma once
#include <GLES3/gl3.h>
#include <cstdint>
#include <vector>
#include <string>
#include "renderer/Shader.h"
#include "renderer/Texture.h"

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
    void chevronDown(float cx, float cy, float r, const Color& c);
    void minimap(float cx, float cy, float r, float alpha);
    // retangulo com cantos arredondados (x,y = canto superior esquerdo); ring > 0 desenha so o contorno (largura em px)
    void rrect(float x, float y, float w, float h, float radius, const Color& c, float ring = 0.0f);
    // texto (UTF-8, Latin-1) com a fonte embutida; align: 0 esquerda, 1 centro, 2 direita. y = topo da linha.
    void text(float x, float y, float px, const std::string& s, const Color& c, int align = 0, bool shadow = true);
    float textWidth(const std::string& s, float px) const;

    // imagens da interface: 0 = fundo do lobby (lobby_bg.jpg), 1 = atlas de icones (ui_icons.png, 8 x 3 celulas)
    bool loadLobbyAssets();
    float imageAspect(int tex) const { return tex == 0 ? (bg_.height() ? float(bg_.width()) / float(bg_.height()) : 1.78f) : 1.0f; }
    void image(int tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1, const Color& tint, float radius = 0.0f);
    void icon(int id, float cx, float cy, float size, const Color& tint);

private:
    void flushText();
    void quad(int mode, float cx, float cy, float r, const Color& c, float ring);
    void glyph(float x, float y, float s, int code, const Color& c);
    static int nextCode(const std::string& s, size_t& i);

    Shader shader_;
    GLint uScreen_ = -1, uCenter_ = -1, uHalf_ = -1, uMode_ = -1, uColor_ = -1, uRing_ = -1, uAA_ = -1, uTex_ = -1, uExt_ = -1, uRad_ = -1, uUV_ = -1;
    Texture font_, bg_, icons_;
    Shader textShader_;
    GLuint textVao_ = 0, textVbo_ = 0;
    std::vector<float> glyphs_;   // texto acumulado (12 floats por letra), desenhado de uma vez em flushText()
    int lobbyLoaded_ = 0;
    GLint uTextScreen_ = -1, uTextTex_ = -1;
    GLuint vao_ = 0, minimapTex_ = 0;
    float sw_ = 1, sh_ = 1;
};

}  // namespace br
