// Teste offscreen no PC (Mesa/llvmpipe, OpenGL ES 3.0): roda o Renderer REAL do jogo e salva capturas de tela.
// Uso: offscreen_test <saida_prefixo> [largura altura]
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <vector>
#include "camera/OrbitCamera.h"
#include "player/Player.h"
#include "renderer/Renderer.h"
#include "world/World.h"

using namespace br;

static bool savePpm(const char* path, int w, int h) {
    std::vector<unsigned char> px(size_t(w) * h * 4);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    FILE* f = std::fopen(path, "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = h - 1; y >= 0; --y)
        for (int x = 0; x < w; ++x) std::fwrite(&px[(size_t(y) * w + x) * 4], 1, 3, f);
    std::fclose(f);
    return true;
}

int main(int argc, char** argv) {
    const char* prefix = argc > 1 ? argv[1] : "shot";
    int W = argc > 3 ? std::atoi(argv[2]) : 1280, H = argc > 3 ? std::atoi(argv[3]) : 720;

    auto getPlatformDisplay = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
    EGLDisplay dpy = getPlatformDisplay ? getPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr) : eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(dpy, nullptr, nullptr)) { std::fprintf(stderr, "EGL init falhou\n"); return 2; }
    eglBindAPI(EGL_OPENGL_ES_API);
    const EGLint cfgAttr[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
                              EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_NONE};
    EGLConfig cfg; EGLint n = 0;
    if (!eglChooseConfig(dpy, cfgAttr, &cfg, 1, &n) || n < 1) { std::fprintf(stderr, "sem config\n"); return 2; }
    const EGLint pbAttr[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE};
    EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pbAttr);
    const EGLint ctxAttr[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctxAttr);
    if (!eglMakeCurrent(dpy, surf, surf, ctx)) { std::fprintf(stderr, "makeCurrent falhou\n"); return 2; }
    std::fprintf(stderr, "GL_VERSION: %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));

    auto t0 = std::chrono::steady_clock::now();
    World world;
    world.generate(20261212u);
    auto t1 = std::chrono::steady_clock::now();
    Renderer r;
    if (!r.init(world)) { std::fprintf(stderr, "Renderer.init FALHOU\n"); return 3; }
    auto t2 = std::chrono::steady_clock::now();
    std::fprintf(stderr, "world.generate: %.2fs | renderer.init: %.2fs | props=%zu circles=%zu boxes=%zu vilas=%zu\n",
                 std::chrono::duration<float>(t1 - t0).count(), std::chrono::duration<float>(t2 - t1).count(),
                 world.props().size(), world.circles().size(), world.boxes().size(), world.villages().size());
    r.resize(W, H);

    struct View { const char* name; float px, pz, yaw, pitch, dist; int villageIdx; };
    // posicoes: spawn, perto de uma casa (olhando a porta/vao), costa, mar
    std::vector<View> views;
    Vec3 sp = world.spawn();
    views.push_back({"spawn", sp.x, sp.z, 0.6f, 0.30f, 7.0f, -1});
    // acha a primeira casa
    for (const Placement& p : world.props()) if (p.category == kHouse && p.variant == 0) {
        // fora da casa, olhando para o vao da entrada (camera atras do jogador, longe da casa)
        views.push_back({"casa", p.pos.x + std::sin(p.yaw) * 5.2f, p.pos.z + std::cos(p.yaw) * 5.2f, p.yaw, 0.22f, 6.0f, -1});
        // dentro da casa (camera encosta na parede e e puxada para perto do jogador)
        views.push_back({"interior", p.pos.x - std::sin(p.yaw) * 0.6f, p.pos.z - std::cos(p.yaw) * 0.6f, p.yaw + 3.14159f, 0.35f, 6.0f, -1});
        break;
    }
    { int k = 0; for (const Placement& p : world.props()) if (p.category == kTree && p.variant == 0 && ++k == 40) {
        views.push_back({"arvore", p.pos.x + 10.0f, p.pos.z + 4.0f, 1.2f, 0.30f, 6.0f, -1}); break; } }
    { int k = 0; for (const Placement& p : world.props()) if (p.category == kRock && p.variant == 3 && ++k == 3) {
        views.push_back({"pedra", p.pos.x + 5.0f, p.pos.z + 2.0f, 1.2f, 0.25f, 6.0f, -1}); break; } }
    // acha um ponto de costa (altura ~0.6) caminhando do spawn para fora
    for (float ang = 0; ang < 6.28f; ang += 0.3f) {
        bool found = false;
        for (float d = 20; d < 600; d += 2) {
            float x = std::cos(ang) * d, z = std::sin(ang) * d;
            if (World::height(x, z) < 0.0f) { views.push_back({"costa", x - std::cos(ang) * 4, z - std::sin(ang) * 4, std::atan2(-std::cos(ang), -std::sin(ang)) , 0.30f, 8.0f, -1}); found = true; break; }
        }
        if (found) break;
    }
    for (size_t i = 0; i < views.size(); ++i) {
        const View& v = views[i];
        Player pl; pl.reset(Vec3(v.px, World::height(v.px, v.pz), v.pz));
        OrbitCamera cam; cam.setYaw(v.yaw);
        for (int k = 0; k < 30; ++k) cam.update(0.033f, pl.pos, 0, 0, &world);
        CameraParams cp = cam.params();
        if (std::getenv("BR_DEBUG_NEAR")) {
            for (const Placement& pr : world.props()) {
                float dx = pr.pos.x - cp.pos.x, dz = pr.pos.z - cp.pos.z;
                if (dx * dx + dz * dz < 36.0f && pr.category != kGrass && pr.category != kFlower)
                    std::fprintf(stderr, "[%s] perto da camera: cat=%d var=%d dist=%.1f camY=%.1f propY=%.1f\n", v.name, pr.category, pr.variant, std::sqrt(dx * dx + dz * dz), cp.pos.y, pr.pos.y);
            }
        }
        for (int f = 0; f < 3; ++f) r.render(cp, pl.pos, pl.yaw, 2.0f + 0.1f * f);
        glFinish();
        char path[256]; std::snprintf(path, sizeof path, "%s_%s.ppm", prefix, v.name);
        savePpm(path, W, H);
        std::fprintf(stderr, "salvo %s\n", path);
    }
    // tempo de render (llvmpipe, so como indicativo relativo!)
    {
        Player pl; pl.reset(world.spawn());
        OrbitCamera cam; for (int k = 0; k < 30; ++k) cam.update(0.033f, pl.pos, 0, 0, &world);
        auto a = std::chrono::steady_clock::now();
        for (int f = 0; f < 20; ++f) r.render(cam.params(), pl.pos, pl.yaw, f * 0.03f);
        glFinish();
        auto b = std::chrono::steady_clock::now();
        std::fprintf(stderr, "render medio (CPU/llvmpipe, nao representa celular): %.1f ms\n", std::chrono::duration<float, std::milli>(b - a).count() / 20.0f);
    }
    GLenum e = glGetError();
    std::fprintf(stderr, "glGetError final: 0x%x\n", e);
    return 0;
}
