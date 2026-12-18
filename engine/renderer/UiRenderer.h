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
    float imageAspect(int tex) const { const Texture* t = texOf(tex); return t && t->height() ? float(t->width()) / float(t->height()) : (tex == 0 ? 1.78f : 1.0f); }
    // telas de carregamento: 2 = fundo da abertura do jogo, 3 = fundo do inicio da partida, 4 = logo (RGBA), 5 = mapa (so em image())
    bool loadLoadingAssets();            // abertura: fundo + logo
    bool loadMatchLoadingImage();        // fundo do carregamento da partida
    void releaseLoadingImage(int tex);   // libera a memoria de video (2 ou 3)
    void clear(int width, int height, float r, float g, float b);
    void image(int tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1, const Color& tint, float radius = 0.0f);
    void icon(int id, float cx, float cy, float size, const Color& tint);
    // icone de patente (assets/rank/*.png, tier 0..7); false se o PNG nao estiver no pacote
    bool rankIcon(int tier, float cx, float cy, float size, float alpha = 1.0f);

private:
    void flushText();
    void quad(int mode, float cx, float cy, float r, const Color& c, float ring);
    void glyph(float x, float y, float s, int code, const Color& c);
    static int nextCode(const std::string& s, size_t& i);

    Shader shader_;
    GLint uScreen_ = -1, uCenter_ = -1, uHalf_ = -1, uMode_ = -1, uColor_ = -1, uRing_ = -1, uAA_ = -1, uTex_ = -1, uExt_ = -1, uRad_ = -1, uUV_ = -1;
    const Texture* texOf(int tex) const { return tex == 0 ? &bg_ : tex == 1 ? &icons_ : tex == 2 ? &loadStart_ : tex == 3 ? &loadMatch_ : tex == 4 ? &logo_ : nullptr; }
    Texture font_, bg_, icons_, loadStart_, loadMatch_, logo_;
    Texture rank_[8];   // emblemas das patentes (assets/rank/)
    Shader textShader_;
    GLuint textVao_ = 0, textVbo_ = 0;
    std::vector<float> glyphs_;   // texto acumulado (12 floats por letra), desenhado de uma vez em flushText()
    int lobbyLoaded_ = 0;
    GLint uTextScreen_ = -1, uTextTex_ = -1;
    GLuint vao_ = 0, minimapTex_ = 0;
    float sw_ = 1, sh_ = 1;
};

}  // namespace br
