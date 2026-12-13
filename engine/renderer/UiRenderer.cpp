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
}  // namespace

bool UiRenderer::init() {
    if (!shader_.build(kUiVS, kUiFS)) return false;
    uScreen_ = shader_.uniform("uScreen"); uCenter_ = shader_.uniform("uCenter"); uHalf_ = shader_.uniform("uHalf");
    uMode_ = shader_.uniform("uMode"); uColor_ = shader_.uniform("uColor"); uRing_ = shader_.uniform("uRing");
    uAA_ = shader_.uniform("uAA"); uTex_ = shader_.uniform("uTex");
    glGenVertexArrays(1, &vao_);
    return true;
}

void UiRenderer::shutdown() {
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

void UiRenderer::disc(float cx, float cy, float r, const Color& c, float ring) { quad(0, cx, cy, r, c, ring); }
void UiRenderer::chevron(float cx, float cy, float r, const Color& c, bool dbl) { quad(dbl ? 2 : 1, cx, cy, r, c, 0.0f); }

void UiRenderer::minimap(float cx, float cy, float r, float alpha) {
    if (!minimapTex_) return;
    glBindTexture(GL_TEXTURE_2D, minimapTex_);
    quad(3, cx, cy, r, Color{1, 1, 1, alpha}, 0.0f);
}

}  // namespace br
