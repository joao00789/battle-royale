#include "shaders/Shaders.h"

namespace br {
namespace shaders {

// ------------------------------------------------------------------ objetos (arvores, pedras, casas, grama...)
const char* const kPropVS = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
layout(location = 3) in float aSway;
layout(location = 4) in vec4 aM0;
layout(location = 5) in vec4 aM1;
layout(location = 6) in vec4 aM2;
layout(location = 7) in vec4 aM3;
layout(location = 8) in vec3 aTint;
uniform mat4 uViewProj;
uniform float uTime;
out vec3 vNormal;
out vec3 vColor;
out vec3 vWorld;
void main() {
    mat4 model = mat4(aM0, aM1, aM2, aM3);
    vec4 world = model * vec4(aPos, 1.0);
    // vento: fase depende da posicao do objeto (nao balanca tudo junto); movimento pequeno
    vec3 origin = aM3.xyz;
    float ph = uTime * 1.5 + origin.x * 0.21 + origin.z * 0.17 + world.x * 0.35 + world.z * 0.27;
    float gust = 0.65 + 0.35 * sin(uTime * 0.45 + origin.x * 0.02);
    world.x += sin(ph) * 0.085 * aSway * gust;
    world.z += cos(ph * 0.9 + 1.3) * 0.065 * aSway * gust;
    world.y += sin(ph * 1.7) * 0.02 * aSway;
    // tremulo das folhas: cada ponto da copa vibra um pouco fora de fase (aumenta com o peso de vento)
    float fl = sin(uTime * 3.3 + dot(aPos, vec3(3.1, 2.3, 4.3)) + origin.x) * 0.032 * aSway * gust;
    world.x += fl; world.z -= fl * 0.7; world.y += fl * 0.5;
    vNormal = mat3(model) * aNormal;
    vColor = aColor * aTint;
    vWorld = world.xyz;
    gl_Position = uViewProj * world;
}
)";

const char* const kPropFS = R"(#version 300 es
precision highp float;
in vec3 vNormal;
in vec3 vColor;
in vec3 vWorld;
uniform vec3 uLightDir;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;
uniform float uAlpha;
out vec4 outColor;
void main() {
    vec3 N = normalize(vNormal);
    float ndl = dot(N, -uLightDir);
    // tres faixas: sombra azulada, meio-tom, luz quente (bordas suaves, como pintura de fundo de animacao)
    float mid = smoothstep(-0.38, -0.12, ndl);
    float lit = smoothstep(0.05, 0.22, ndl);
    vec3 shadowC = vec3(0.50, 0.58, 0.84);
    vec3 midC = vec3(0.80, 0.84, 0.94);
    vec3 litC = vec3(1.14, 1.06, 0.90);
    vec3 light = mix(shadowC, mix(midC, litC, lit), mid);
    // luz de ceu: topos mais claros
    light *= mix(0.92, 1.06, N.y * 0.5 + 0.5);
    vec3 col = vColor * light;
    vec3 V = normalize(uCamPos - vWorld);
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    col += rim * 0.08 * vec3(1.0, 0.95, 0.8) * lit;
    float fog = smoothstep(uFogStart, uFogEnd, length(vWorld - uCamPos));
    col = mix(col, uFogColor, fog);
    outColor = vec4(col, uAlpha);
}
)";

// ------------------------------------------------------------------ terreno
const char* const kTerrainVS = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
uniform mat4 uViewProj;
out vec3 vNormal;
out vec3 vColor;
out vec3 vWorld;
void main() {
    vNormal = aNormal;
    vColor = aColor;
    vWorld = aPos;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

const char* const kTerrainFS = R"(#version 300 es
precision highp float;
in vec3 vNormal;
in vec3 vColor;
in vec3 vWorld;
uniform vec3 uLightDir;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;
out vec4 outColor;
float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x), mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}
void main() {
    vec3 N = normalize(vNormal);
    float ndl = dot(N, -uLightDir);
    float mid = smoothstep(-0.5, -0.1, ndl);
    float lit = smoothstep(0.0, 0.30, ndl);
    vec3 light = mix(vec3(0.62, 0.70, 0.90), mix(vec3(0.86, 0.90, 0.96), vec3(1.10, 1.04, 0.92), lit), mid);
    // manchas de pincel no chao (so perto da camera, para nao cintilar ao longe)
    float d = length(vWorld - uCamPos);
    float near = 1.0 - smoothstep(30.0, 110.0, d);
    float n1 = vnoise(vWorld.xz * 0.9), n2 = vnoise(vWorld.xz * 3.1 + 7.0);
    float paint = (n1 - 0.5) * 0.14 + (n2 - 0.5) * 0.07;
    vec3 col = vColor * light * (1.0 + paint * near);
    float fog = smoothstep(uFogStart, uFogEnd, d);
    col = mix(col, uFogColor, fog);
    outColor = vec4(col, 1.0);
}
)";

// ------------------------------------------------------------------ ceu (panorama equiretangular do pacote)
const char* const kSkyVS = R"(#version 300 es
out vec2 vNdc;
void main() {
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vNdc = p;
    gl_Position = vec4(p, 0.999, 1.0);
}
)";

const char* const kSkyFS = R"(#version 300 es
precision highp float;
in vec2 vNdc;
uniform vec3 uFwd;
uniform vec3 uRight;
uniform vec3 uUp;
uniform vec2 uTan;
uniform float uTime;
uniform vec3 uFogColor;
uniform sampler2D uSky;
out vec4 outColor;
void main() {
    vec3 dir = normalize(uFwd + uRight * (vNdc.x * uTan.x) + uUp * (vNdc.y * uTan.y));
    float lon = atan(dir.z, dir.x) * 0.15915494 + 0.5 + uTime * 0.0012;  // nuvens andam bem devagar
    float lat = asin(clamp(dir.y, -1.0, 1.0));
    // a textura guarda so a metade de cima do panorama (1056 das 2048 linhas)
    float v = (0.5 - lat * 0.31830989) * (2048.0 / 1056.0);
    vec3 sky = textureLod(uSky, vec2(lon, min(v, 0.999)), 0.0).rgb;
    float h = smoothstep(-0.04, 0.03, dir.y);
    vec3 col = mix(uFogColor, sky, h);
    outColor = vec4(col, 1.0);
}
)";

// ------------------------------------------------------------------ agua (estilo desenho)
const char* const kWaterVS = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aFlow;
uniform mat4 uViewProj;
uniform float uTime;
uniform vec2 uOffset;        // deslocamento da malha (oceano acompanha a camera)
uniform vec3 uHm;            // mapa de alturas: x0, 1/celula, n
uniform sampler2D uHeightTex;
uniform vec4 uWave;          // amplitude, frequencia, velocidade, velocidade do fluxo
uniform vec3 uCamPos;
out vec3 vWorld;
out float vBaseY;
out vec2 vFlow;
const vec2 D1 = vec2(0.80, 0.60);
const vec2 D2 = vec2(-0.50, 0.866);
const vec2 D3 = vec2(0.95, -0.31);
float waveH(vec2 xz, float t) {
    float f = uWave.y, s = uWave.z;
    return 0.50 * sin(dot(xz, D1) * f + t * s)
         + 0.30 * sin(dot(xz, D2) * f * 1.73 + t * s * 1.31)
         + 0.20 * sin(dot(xz, D3) * f * 2.91 + t * s * 1.77);
}
void main() {
    vec3 p = aPos;
    p.xz += uOffset;
    vec2 q = p.xz - aFlow * uWave.w * uTime;      // rios: o padrao anda na direcao da correnteza
    vec2 uv = ((p.xz - uHm.x) * uHm.y + 0.5) / uHm.z;
    float depth = p.y - textureLod(uHeightTex, uv, 0.0).r;
    float shore = smoothstep(0.0, 2.5, depth);             // ondas morrem perto da margem
    float far = 1.0 - smoothstep(60.0, 220.0, length(p.xz - uCamPos.xz));
    vBaseY = p.y;
    p.y += waveH(q, uTime) * uWave.x * shore * far;
    p.y += 0.03;                                            // folga: evita z-fighting com a areia na linha d'agua
    vWorld = p;
    vFlow = aFlow;
    gl_Position = uViewProj * vec4(p, 1.0);
}
)";

const char* const kWaterFS = R"(#version 300 es
precision highp float;
in vec3 vWorld;
in float vBaseY;
in vec2 vFlow;
uniform float uTime;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;
uniform vec3 uHm;
uniform sampler2D uHeightTex;
uniform sampler2D uSky;
uniform vec4 uWave;
uniform vec3 uShallow;
uniform vec3 uMid;
uniform vec3 uDeep;
uniform vec4 uStyle;         // profundidade maxima, largura da espuma, opacidade rasa, opacidade funda
uniform vec2 uToggles;       // reflexo do ceu, detalhes (linhas de onda)
out vec4 outColor;
const vec2 D1 = vec2(0.80, 0.60);
const vec2 D2 = vec2(-0.50, 0.866);
const vec2 D3 = vec2(0.95, -0.31);

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
float vnoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x), mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}
// gradiente analitico das mesmas ondas do vertex shader (normais animadas sem textura)
vec2 waveGrad(vec2 xz, float t) {
    float f = uWave.y, s = uWave.z;
    vec2 g = 0.50 * f * cos(dot(xz, D1) * f + t * s) * D1
           + 0.30 * f * 1.73 * cos(dot(xz, D2) * f * 1.73 + t * s * 1.31) * D2
           + 0.20 * f * 2.91 * cos(dot(xz, D3) * f * 2.91 + t * s * 1.77) * D3;
    return g;
}
void main() {
    vec2 uv = ((vWorld.xz - uHm.x) * uHm.y + 0.5) / uHm.z;
    float terr = texture(uHeightTex, uv).r;
    float depth = vBaseY - terr;                 // profundidade real, por pixel
    if (depth < -0.02) discard;
    depth = max(depth, 0.0);

    float t = clamp(depth / uStyle.x, 0.0, 1.0);
    // faixas de cor com bordas suaves: parece pintado, nao um degradê de plastico
    float bands = 5.0;
    float tq = (floor(t * bands) + smoothstep(0.30, 0.70, fract(t * bands))) / bands;
    tq = mix(t, tq, 0.65);
    vec3 col = mix(uShallow, uMid, smoothstep(0.0, 0.40, tq));
    col = mix(col, uDeep, smoothstep(0.32, 1.0, tq));

    vec2 xz = vWorld.xz - vFlow * uWave.w * uTime;
    vec3 V = normalize(uCamPos - vWorld);
    vec2 g = waveGrad(xz, uTime) * uWave.x;
    vec3 n = normalize(vec3(-g.x * 2.5, 1.0, -g.y * 2.5));

    float fres = pow(1.0 - max(dot(n, V), 0.0), 3.0);
    float shade = 0.5 + 0.5 * dot(n, -uLightDir);

    // reflexo estilizado do ceu (mesma textura do ceu, borrada)
    if (uToggles.x > 0.5) {
        vec3 R = reflect(-V, n);
        R.y = abs(R.y) + 0.05;
        R = normalize(R);
        float lon = atan(R.z, R.x) * 0.15915494 + 0.5 + uTime * 0.0012;
        float v = (0.5 - asin(clamp(R.y, -1.0, 1.0)) * 0.31830989) * (2048.0 / 1056.0);
        vec3 sky = textureLod(uSky, vec2(lon, min(v, 0.999)), 2.5).rgb;
        float rf = smoothstep(0.18, 0.55, fres) * 0.65 + 0.06;
        col = mix(col, sky, rf);
    }
    col *= mix(0.92, 1.06, shade);

    // linhas de onda desenhadas (tracos brancos curvos) e brilhos do sol
    if (uToggles.y > 0.5) {
        vec2 w1 = xz * 0.33 + vec2(sin(xz.y * 0.21 + uTime * 0.30), cos(xz.x * 0.19 - uTime * 0.25)) * 1.4;
        float l = sin(w1.x * 2.1 + uTime * 0.55) * sin(w1.y * 2.4 - uTime * 0.45);
        float lines = smoothstep(0.78, 0.84, l) * (1.0 - 0.55 * t);
        col = mix(col, vec3(1.0), lines * 0.50);
        vec3 H = normalize(-uLightDir + V);
        float sp = pow(max(dot(n, H), 0.0), 140.0);
        col += vec3(1.0, 0.96, 0.80) * smoothstep(0.35, 0.60, sp) * 0.7;
    }

    // espuma da margem. Tudo aqui e SUAVE e estavel no tempo: ruido espacial estatico (sem rolar por pixel), limiares
    // alargados por fwidth(depth) (sem cintilacao/serrilhado) e fase do anel dependente so do tempo global.
    float fw = uStyle.y;
    float fwD = max(fwidth(depth), 1e-4);
    float nzS = vnoise(vWorld.xz * 0.20);                       // borda irregular, parada
    float nzT = vnoise(vWorld.xz * 0.35 + vec2(uTime * 0.03, uTime * 0.02));  // modulacao lenta do anel
    float breathe = 0.92 + 0.08 * sin(uTime * 0.9 + dot(vWorld.xz, vec2(0.045, 0.03)));
    float edge = fw * (0.55 + 0.55 * nzS) * breathe;
    float soft = max(edge * 0.22, fwD * 1.5);
    float foam = 1.0 - smoothstep(edge - soft, edge, depth);
    float ph = fract(uTime * 0.10 + nzS * 0.18);
    float ringD = fw * (1.3 + 1.3 * ph);
    float rsoft = max(fw * 0.26, fwD * 1.5);
    float ring = (1.0 - smoothstep(0.0, rsoft, abs(depth - ringD))) * (1.0 - ph) * 0.80 * smoothstep(0.25, 0.60, nzT);
    foam = clamp(max(foam, ring), 0.0, 1.0);
    col = mix(col, vec3(1.0, 1.0, 0.98), foam);

    float alpha = mix(uStyle.z, uStyle.w, smoothstep(0.0, 1.4, depth));
    alpha = max(alpha, foam * 0.95);
    alpha *= smoothstep(0.0, 0.10, depth + 0.02);   // borda macia: sem serrilhado na areia
    float fog = smoothstep(uFogStart, uFogEnd, length(vWorld - uCamPos));
    col = mix(col, uFogColor, fog);
    outColor = vec4(col, alpha);
}
)";

const char* const kLeafVS = R"(#version 300 es
layout(location = 0) in vec4 aPosSize;   // xyz = centro, w = tamanho
layout(location = 1) in vec4 aColPhase;  // rgb = cor, a = fase (giro)
uniform mat4 uViewProj;
uniform vec3 uRight;
uniform vec3 uUp;
uniform float uTime;
out vec2 vUV;
out vec3 vColor;
out vec3 vWorld;
void main() {
    vec2 c = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1)) * 2.0 - 1.0;
    vUV = c;
    float ph = aColPhase.a;
    // gira no plano da tela e "vira" (tumbling): a largura encolhe e volta
    float a = ph * 1.7 + uTime * 0.8;
    float flip = 0.25 + 0.75 * abs(cos(ph * 2.3 + uTime * 2.1));
    vec2 q = vec2(c.x * flip, c.y);
    vec2 r = vec2(q.x * cos(a) - q.y * sin(a), q.x * sin(a) + q.y * cos(a));
    vec3 world = aPosSize.xyz + (uRight * r.x + uUp * r.y) * aPosSize.w;
    vWorld = world;
    vColor = aColPhase.rgb * (0.82 + 0.18 * cos(ph * 2.3 + uTime * 2.1));  // brilha quando vira para a luz
    gl_Position = uViewProj * vec4(world, 1.0);
}
)";

const char* const kLeafFS = R"(#version 300 es
precision highp float;
in vec2 vUV;
in vec3 vColor;
in vec3 vWorld;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;
out vec4 outColor;
void main() {
    // forma de folha: elipse com ponta (formato de gota) e nervura central mais escura
    float y = vUV.y * 0.5 + 0.5;
    float wdt = sin(clamp(y, 0.0, 1.0) * 3.14159) * (1.0 - 0.35 * y);
    if (abs(vUV.x) > wdt * 0.95) discard;
    vec3 col = vColor;
    col *= 1.0 - 0.22 * smoothstep(0.10, 0.0, abs(vUV.x));
    float fog = smoothstep(uFogStart, uFogEnd, length(vWorld - uCamPos));
    outColor = vec4(mix(col, uFogColor, fog), 1.0);
}
)";

const char* const kSkinVS = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in uvec4 aJoints;
layout(location = 4) in vec4 aWeights;
uniform mat4 uViewProj;
uniform mat4 uModel;
uniform mat4 uBones[17];
out vec3 vNormal;
out vec2 vUV;
out vec3 vWorld;
void main() {
    mat4 skin = uBones[aJoints.x] * aWeights.x + uBones[aJoints.y] * aWeights.y + uBones[aJoints.z] * aWeights.z + uBones[aJoints.w] * aWeights.w;
    vec4 local = skin * vec4(aPos, 1.0);
    vec4 world = uModel * local;
    vNormal = mat3(uModel) * (mat3(skin) * aNormal);
    vUV = aUV;
    vWorld = world.xyz;
    gl_Position = uViewProj * world;
}
)";

const char* const kSkinFS = R"(#version 300 es
precision highp float;
in vec3 vNormal;
in vec2 vUV;
in vec3 vWorld;
uniform sampler2D uTex;
uniform vec3 uLightDir;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogEnd;
uniform vec3 uTint;
out vec4 outColor;
void main() {
    vec4 tx = texture(uTex, vUV);
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    float ndl = dot(N, -uLightDir);
    float mid = smoothstep(-0.38, -0.12, ndl);
    float lit = smoothstep(0.05, 0.22, ndl);
    vec3 light = mix(vec3(0.58, 0.64, 0.88), mix(vec3(0.84, 0.87, 0.95), vec3(1.10, 1.04, 0.92), lit), mid);
    vec3 col = tx.rgb * uTint * light;
    vec3 V = normalize(uCamPos - vWorld);
    col += pow(1.0 - max(dot(N, V), 0.0), 3.0) * 0.10 * vec3(1.0, 0.95, 0.85) * lit;
    float fog = smoothstep(uFogStart, uFogEnd, length(vWorld - uCamPos));
    outColor = vec4(mix(col, uFogColor, fog), 1.0);
}
)";

}  // namespace shaders
}  // namespace br
