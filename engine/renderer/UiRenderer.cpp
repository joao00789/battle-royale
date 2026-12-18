#include "renderer/UiRenderer.h"
#include <cmath>
#include "hud/FontMetrics.h"

namespace br {

namespace {
const char* kUiVS = R"(#version 300 es
uniform vec2 uScreen;
uniform vec2 uCenter;
uniform vec2 uHalf;
out vec2 vLocal;
void main() {
    vec2 c = vec2(float(gl_VertexID & 1) * 2.0 - 1.0, float(gl_VertexID >> 1) * 2.0 - 1.0);
    vLocal = c;
    vec2 px = uCenter + c * uHalf;
    gl_Position = vec4(px.x / uScreen.x * 2.0 - 1.0, 1.0 - px.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";

const char* kUiFS = R"(#version 300 es
precision highp float;
in vec2 vLocal;
uniform int uMode;
uniform vec4 uColor;
uniform float uRing;
uniform float uAA;
uniform sampler2D uTex;
uniform vec2 uHalf;
uniform float uRad;
uniform vec4 uUV;
out vec4 outColor;
float seg(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    return length(pa - ba * h);
}
void main() {
    float r = length(vLocal);
    if (uMode == 0) {
        float a = 1.0 - smoothstep(1.0 - uAA, 1.0, r);
        if (uRing > 0.0) a *= smoothstep(1.0 - uRing - uAA, 1.0 - uRing, r);
        outColor = vec4(uColor.rgb, uColor.a * a);
    } else if (uMode == 1 || uMode == 2 || uMode == 6) {
        vec2 p = vec2(vLocal.x, uMode == 6 ? vLocal.y : -vLocal.y);
        float d = min(seg(p, vec2(-0.45, -0.05), vec2(0.0, 0.40)), seg(p, vec2(0.0, 0.40), vec2(0.45, -0.05)));
        if (uMode == 2) {
            d = min(d, min(seg(p, vec2(-0.45, -0.45), vec2(0.0, 0.0)), seg(p, vec2(0.0, 0.0), vec2(0.45, -0.45))));
        }
        float a = 1.0 - smoothstep(0.07, 0.11, d);
        outColor = vec4(uColor.rgb, uColor.a * a);
    } else if (uMode == 4) {
        vec2 p = vLocal * uHalf;
        vec2 q = abs(p) - (uHalf - vec2(uRad));
        float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - uRad;
        float a = 1.0 - smoothstep(-0.75, 0.75, d);
        if (uRing > 0.0) a *= smoothstep(-uRing - 0.75, -uRing + 0.75, d);
        outColor = vec4(uColor.rgb, uColor.a * a);
    } else if (uMode == 7) {
        vec2 uv = mix(uUV.xy, uUV.zw, vLocal * 0.5 + 0.5);
        vec4 t = texture(uTex, uv);
        vec2 p = vLocal * uHalf;
        vec2 q = abs(p) - (uHalf - vec2(uRad));
        float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - uRad;
        float a = uRad > 0.0 ? 1.0 - smoothstep(-0.75, 0.75, d) : 1.0;
        outColor = vec4(t.rgb * uColor.rgb, t.a * uColor.a * a);
    } else if (uMode == 5) {
        vec2 uv = mix(uUV.xy, uUV.zw, vLocal * 0.5 + 0.5);
        float a = texture(uTex, uv).r;
        outColor = vec4(uColor.rgb, uColor.a * smoothstep(0.30, 0.70, a));
    } else {
        float a = 1.0 - smoothstep(1.0 - uAA, 1.0, r);
        vec4 t = texture(uTex, vLocal * 0.5 + 0.5);
        outColor = vec4(t.rgb, a * uColor.a);
    }
}
)";
const char* kTextVS = R"(#version 300 es
layout(location = 0) in vec4 aRect;   // cx, cy, hx, hy (pixels)
layout(location = 1) in vec4 aUV;
layout(location = 2) in vec4 aCol;
uniform vec2 uScreen;
out vec2 vUV;
out vec4 vCol;
void main() {
    vec2 c = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
    vUV = mix(aUV.xy, aUV.zw, c);
    vCol = aCol;
    vec2 px = aRect.xy + (c * 2.0 - 1.0) * aRect.zw;
    gl_Position = vec4(px.x / uScreen.x * 2.0 - 1.0, 1.0 - px.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";
const char* kTextFS = R"(#version 300 es
precision mediump float;
in vec2 vUV;
in vec4 vCol;
uniform sampler2D uTex;
out vec4 outColor;
void main() {
    float a = texture(uTex, vUV).r;
    outColor = vec4(vCol.rgb, vCol.a * smoothstep(0.30, 0.70, a));
}
)";
}  // namespace

bool UiRenderer::init() {
    if (!shader_.build(kUiVS, kUiFS)) return false;
    uScreen_ = shader_.uniform("uScreen"); uCenter_ = shader_.uniform("uCenter"); uHalf_ = shader_.uniform("uHalf");
    uMode_ = shader_.uniform("uMode"); uColor_ = shader_.uniform("uColor"); uRing_ = shader_.uniform("uRing");
    uAA_ = shader_.uniform("uAA"); uTex_ = shader_.uniform("uTex");
    uRad_ = shader_.uniform("uRad"); uUV_ = shader_.uniform("uUV");
    font_.loadImage("ui_font.png", 1, false);
    glGenVertexArrays(1, &vao_);
    if (!textShader_.build(kTextVS, kTextFS)) return false;
    uTextScreen_ = textShader_.uniform("uScreen"); uTextTex_ = textShader_.uniform("uTex");
    glGenVertexArrays(1, &textVao_); glGenBuffers(1, &textVbo_);
    glBindVertexArray(textVao_);
    glBindBuffer(GL_ARRAY_BUFFER, textVbo_);
    for (int i = 0; i < 3; ++i) {
        glEnableVertexAttribArray(i); glVertexAttribPointer(i, 4, GL_FLOAT, GL_FALSE, 48, (void*)(size_t(i) * 16)); glVertexAttribDivisor(i, 1);
    }
    glBindVertexArray(0);
    return true;
}

void UiRenderer::shutdown() {
    font_.destroy(); bg_.destroy(); icons_.destroy(); loadStart_.destroy(); loadMatch_.destroy(); logo_.destroy();
    for (auto& t : rank_) t.destroy();
    lobbyLoaded_ = 0; textShader_.destroy();
    if (textVbo_) glDeleteBuffers(1, &textVbo_);
    if (textVao_) glDeleteVertexArrays(1, &textVao_);
    textVbo_ = textVao_ = 0;
    if (minimapTex_) glDeleteTextures(1, &minimapTex_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    minimapTex_ = vao_ = 0;
    shader_.destroy();
}

void UiRenderer::setMinimap(const std::vector<uint8_t>& rgba, int size) {
    if (!minimapTex_) glGenTextures(1, &minimapTex_);
    glBindTexture(GL_TEXTURE_2D, minimapTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void UiRenderer::begin(int width, int height) {
    sw_ = float(width);
    sh_ = float(height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    shader_.use();
    glUniform2f(uScreen_, sw_, sh_);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(uTex_, 0);
    glBindVertexArray(vao_);
}

void UiRenderer::end() {
    flushText();
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void UiRenderer::quad(int mode, float cx, float cy, float r, const Color& c, float ring) {
    flushText();
    glUniform1i(uMode_, mode);
    glUniform2f(uCenter_, cx, cy);
    glUniform2f(uHalf_, r, r);
    glUniform4f(uColor_, c.r, c.g, c.b, c.a);
    glUniform1f(uRing_, ring);
    glUniform1f(uAA_, 1.5f / r);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void UiRenderer::disc(float cx, float cy, float r, const Color& c, float ring) { quad(0, cx, cy, r, c, ring); }
void UiRenderer::chevron(float cx, float cy, float r, const Color& c, bool dbl) { quad(dbl ? 2 : 1, cx, cy, r, c, 0.0f); }
void UiRenderer::chevronDown(float cx, float cy, float r, const Color& c) { quad(6, cx, cy, r, c, 0.0f); }

bool UiRenderer::loadLobbyAssets() {
    if (lobbyLoaded_) return lobbyLoaded_ == 2;
    bool ok = bg_.loadImage("lobby_bg.jpg", 1, false);
    ok = icons_.loadImageRGBA("ui_icons.png") && ok;
    // emblemas de patente: opcionais (se faltarem, a UI usa o trofeu generico)
    static const char* kRankIcons[8] = {"rank/recruta.png", "rank/combatente.png", "rank/veterano.png",
                                        "rank/elite.png", "rank/mestre.png", "rank/lendario.png",
                                        "rank/soberano.png", "rank/imortal.png"};
    for (int i = 0; i < 8; ++i) rank_[i].loadImageRGBA(kRankIcons[i]);
    lobbyLoaded_ = ok ? 2 : 1;
    return ok;
}

void UiRenderer::image(int tex, float x, float y, float w, float h, float u0, float v0, float u1, float v1, const Color& tint, float radius) {
    flushText();
    if (tex == 5) { if (!minimapTex_) return; glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, minimapTex_); }
    else { const Texture* t = texOf(tex); if (!t || !t->valid()) return; t->bind(0); }
    glUniform1i(uMode_, 7);
    glUniform2f(uCenter_, x + w * 0.5f, y + h * 0.5f);
    glUniform2f(uHalf_, w * 0.5f, h * 0.5f);
    glUniform4f(uColor_, tint.r, tint.g, tint.b, tint.a);
    glUniform4f(uUV_, u0, v0, u1, v1);
    glUniform1f(uRad_, std::fmin(radius, std::fmin(w, h) * 0.5f));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

bool UiRenderer::loadLoadingAssets() {
    bool ok = loadStart_.loadImage("loading_start.jpg", 1, false);
    ok = logo_.loadImageRGBA("logo.png") && ok;
    return ok;
}

bool UiRenderer::loadMatchLoadingImage() { return loadMatch_.valid() || loadMatch_.loadImage("loading_match.jpg", 1, false); }

void UiRenderer::releaseLoadingImage(int tex) { if (tex == 2) loadStart_.destroy(); else if (tex == 3) loadMatch_.destroy(); }

void UiRenderer::clear(int width, int height, float r, float g, float b) {
    glViewport(0, 0, width, height);
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void UiRenderer::icon(int id, float cx, float cy, float size, const Color& tint) {
    const float cw = 1.0f / 8.0f, ch = 1.0f / 3.0f;
    float u0 = float(id % 8) * cw, v0 = float(id / 8) * ch;
    image(1, cx - size * 0.5f, cy - size * 0.5f, size, size, u0, v0, u0 + cw, v0 + ch, tint, 0.0f);
}

bool UiRenderer::rankIcon(int tier, float cx, float cy, float size, float alpha) {
    if (tier < 0 || tier >= 8 || !rank_[tier].valid()) return false;
    flushText();
    rank_[tier].bind(0);
    glUniform1i(uMode_, 7);
    glUniform2f(uCenter_, cx, cy);
    glUniform2f(uHalf_, size * 0.5f, size * 0.5f);
    glUniform4f(uColor_, 1.0f, 1.0f, 1.0f, alpha);
    glUniform4f(uUV_, 0.0f, 0.0f, 1.0f, 1.0f);
    glUniform1f(uRad_, 0.0f);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    return true;
}

void UiRenderer::minimap(float cx, float cy, float r, float alpha) {
    if (!minimapTex_) return;
    flushText();
    glBindTexture(GL_TEXTURE_2D, minimapTex_);
    quad(3, cx, cy, r, Color{1, 1, 1, alpha}, 0.0f);
}

}  // namespace br

namespace br {

void UiRenderer::rrect(float x, float y, float w, float h, float radius, const Color& c, float ring) {
    flushText();
    glUniform1i(uMode_, 4);
    glUniform2f(uCenter_, x + w * 0.5f, y + h * 0.5f);
    glUniform2f(uHalf_, w * 0.5f, h * 0.5f);
    glUniform4f(uColor_, c.r, c.g, c.b, c.a);
    glUniform1f(uRing_, ring);
    glUniform1f(uRad_, std::fmin(radius, std::fmin(w, h) * 0.5f));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

int UiRenderer::nextCode(const std::string& s, size_t& i) {
    unsigned char c = (unsigned char)s[i++];
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0 && i < s.size()) { int c2 = (unsigned char)s[i++] & 0x3F; return ((c & 0x1F) << 6) | c2; }
    while (i < s.size() && (((unsigned char)s[i]) & 0xC0) == 0x80) ++i;  // sequencias maiores: ignora
    return '?';
}

float UiRenderer::textWidth(const std::string& s, float px) const {
    float w = 0, k = px / 40.0f;
    for (size_t i = 0; i < s.size();) {
        int c = nextCode(s, i);
        if (c < hudfont::kFirst || c >= hudfont::kFirst + hudfont::kCount) c = '?';
        w += hudfont::kAdvance[c - hudfont::kFirst] * k;
    }
    return w;
}

void UiRenderer::glyph(float x, float y, float s, int code, const Color& c) {
    int i = code - hudfont::kFirst;
    const float cell = float(hudfont::kCell), W = float(hudfont::kCols) * cell, H = float((hudfont::kCount + hudfont::kCols - 1) / hudfont::kCols) * cell;
    float u0 = float(i % hudfont::kCols) * cell / W, v0 = float(i / hudfont::kCols) * cell / H;
    // recorta 1,5 texel de cada lado da celula (quadro e UV juntos, sem esticar): evita que a celula vizinha do atlas "vaze" nas letras pequenas
    const float in = 1.5f, k = 1.0f - 2.0f * in / cell;
    glyphs_.insert(glyphs_.end(), {x - 4.0f * s + cell * s * 0.5f, y - 2.0f * s + cell * s * 0.5f, cell * s * 0.5f * k, cell * s * 0.5f * k,
                                   u0 + in / W, v0 + in / H, u0 + (cell - in) / W, v0 + (cell - in) / H, c.r, c.g, c.b, c.a});
}

void UiRenderer::flushText() {
    if (glyphs_.empty()) return;
    textShader_.use();
    glUniform2f(uTextScreen_, sw_, sh_);
    glUniform1i(uTextTex_, 0);
    glActiveTexture(GL_TEXTURE0);
    font_.bind(0);
    glBindVertexArray(textVao_);
    glBindBuffer(GL_ARRAY_BUFFER, textVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(glyphs_.size() * sizeof(float)), glyphs_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, GLsizei(glyphs_.size() / 12));
    glyphs_.clear();
    shader_.use();
    glBindVertexArray(vao_);
}

void UiRenderer::text(float x, float y, float px, const std::string& str, const Color& c, int align, bool shadow) {
    if (!font_.valid() || str.empty()) return;
    float w = textWidth(str, px);
    float pen = align == 1 ? x - w * 0.5f : (align == 2 ? x - w : x);
    float k = px / 40.0f;
    for (int pass = shadow ? 0 : 1; pass < 2; ++pass) {
        float p = pen, o = pass == 0 ? px * 0.06f + 0.8f : 0.0f;
        Color cc = pass == 0 ? Color{0, 0, 0, c.a * 0.55f} : c;
        for (size_t i = 0; i < str.size();) {
            int code = nextCode(str, i);
            if (code < hudfont::kFirst || code >= hudfont::kFirst + hudfont::kCount) code = '?';
            if (code != ' ') glyph(p + o, y + o, k, code, cc);
            p += hudfont::kAdvance[code - hudfont::kFirst] * k;
        }
    }
}

}  // namespace br
