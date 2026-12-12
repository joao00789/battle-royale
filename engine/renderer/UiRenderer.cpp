#include "renderer/UiRenderer.h"

namespace br {

namespace {
const char* kUiVS = R"(#version 300 es
uniform vec2 uScreen;
uniform vec2 uCenter;
uniform float uHalf;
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
    } else if (uMode == 1 || uMode == 2) {
        vec2 p = vec2(vLocal.x, -vLocal.y);
        float d = min(seg(p, vec2(-0.45, -0.05), vec2(0.0, 0.40)), seg(p, vec2(0.0, 0.40), vec2(0.45, -0.05)));
        if (uMode == 2) {
            d = min(d, min(seg(p, vec2(-0.45, -0.45), vec2(0.0, 0.0)), seg(p, vec2(0.0, 0.0), vec2(0.45, -0.45))));
        }
        float a = 1.0 - smoothstep(0.07, 0.11, d);
        outColor = vec4(uColor.rgb, uColor.a * a);
    } else {
        float a = 1.0 - smoothstep(1.0 - uAA, 1.0, r);
        vec4 t = texture(uTex, vLocal * 0.5 + 0.5);
        outColor = vec4(t.rgb, a * uColor.a);
    }
}
)";
const char* kRectVS = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aCol;
uniform vec2 uScreen;
out vec4 vCol;
void main() {
    vCol = aCol;
    gl_Position = vec4(aPos.x / uScreen.x * 2.0 - 1.0, 1.0 - aPos.y / uScreen.y * 2.0, 0.0, 1.0);
}
)";
const char* kRectFS = R"(#version 300 es
precision mediump float;
in vec4 vCol;
out vec4 outColor;
void main() { outColor = vCol; }
)";

// Fonte 5x7 classica: 5 colunas por caractere, bit 0 = linha de cima. ASCII 32 (espaco) ate 90 (Z).
const uint8_t kFont[59][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43}};
}  // namespace

bool UiRenderer::init() {
    if (!rectShader_.build(kRectVS, kRectFS)) return false;
    uRectScreen_ = rectShader_.uniform("uScreen");
    glGenVertexArrays(1, &rectVao_);
    glGenBuffers(1, &rectVbo_);
    glBindVertexArray(rectVao_);
    glBindBuffer(GL_ARRAY_BUFFER, rectVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));
    glBindVertexArray(0);

    if (!shader_.build(kUiVS, kUiFS)) return false;
    uScreen_ = shader_.uniform("uScreen"); uCenter_ = shader_.uniform("uCenter"); uHalf_ = shader_.uniform("uHalf");
    uMode_ = shader_.uniform("uMode"); uColor_ = shader_.uniform("uColor"); uRing_ = shader_.uniform("uRing");
    uAA_ = shader_.uniform("uAA"); uTex_ = shader_.uniform("uTex");
    glGenVertexArrays(1, &vao_);
    return true;
}

void UiRenderer::shutdown() {
    if (rectVbo_) glDeleteBuffers(1, &rectVbo_);
    if (rectVao_) glDeleteVertexArrays(1, &rectVao_);
    rectVbo_ = rectVao_ = 0;
    rectShader_.destroy();
    if (minimapTex_) glDeleteTextures(1, &minimapTex_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    minimapTex_ = vao_ = 0;
    shader_.destroy();
}

void UiRenderer::setMinimap(const std::vector<uint8_t>& rgba, int size) {
    if (!minimapTex_) glGenTextures(1, &minimapTex_);
    glBindTexture(GL_TEXTURE_2D, minimapTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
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
    if (!rectVerts_.empty()) {
        rectShader_.use();
        glUniform2f(uRectScreen_, sw_, sh_);
        glBindVertexArray(rectVao_);
        glBindBuffer(GL_ARRAY_BUFFER, rectVbo_);
        glBufferData(GL_ARRAY_BUFFER, rectVerts_.size() * sizeof(float), rectVerts_.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, GLsizei(rectVerts_.size() / 6));
        rectVerts_.clear();
    }
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void UiRenderer::quad(int mode, float cx, float cy, float r, const Color& c, float ring) {
    glUniform1i(uMode_, mode);
    glUniform2f(uCenter_, cx, cy);
    glUniform1f(uHalf_, r);
    glUniform4f(uColor_, c.r, c.g, c.b, c.a);
    glUniform1f(uRing_, ring);
    glUniform1f(uAA_, 1.5f / r);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void UiRenderer::rect(float x, float y, float w, float h, const Color& c) {
    const float xs[6] = {x, x + w, x, x + w, x + w, x}, ys[6] = {y, y, y + h, y, y + h, y + h};
    for (int i = 0; i < 6; ++i) rectVerts_.insert(rectVerts_.end(), {xs[i], ys[i], c.r, c.g, c.b, c.a});
}

void UiRenderer::text(float x, float y, float unit, const std::string& s, const Color& c) {
    for (char ch : s) {
        int ic = (ch >= 'a' && ch <= 'z') ? ch - 32 : ch;
        if (ic == '_') ic = '-';
        if (ic < 32 || ic > 90) ic = '?';
        const uint8_t* g = kFont[ic - 32];
        for (int col = 0; col < 5; ++col) {
            int row = 0;
            while (row < 7) {  // junta pixels acesos seguidos na vertical em um retangulo so
                if (!(g[col] >> row & 1)) { ++row; continue; }
                int start = row;
                while (row < 7 && (g[col] >> row & 1)) ++row;
                rect(x + float(col) * unit, y + float(start) * unit, unit, float(row - start) * unit, c);
            }
        }
        x += 6.0f * unit;
    }
}

void UiRenderer::disc(float cx, float cy, float r, const Color& c, float ring) { quad(0, cx, cy, r, c, ring); }
void UiRenderer::chevron(float cx, float cy, float r, const Color& c, bool dbl) { quad(dbl ? 2 : 1, cx, cy, r, c, 0.0f); }

void UiRenderer::minimap(float cx, float cy, float r, float alpha) {
    if (!minimapTex_) return;
    glBindTexture(GL_TEXTURE_2D, minimapTex_);
    quad(3, cx, cy, r, Color{1, 1, 1, alpha}, 0.0f);
}

}  // namespace br
