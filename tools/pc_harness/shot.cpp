#include "gameplay/Match.h"
#include "camera/OrbitCamera.h"
#include "hud/Hud.h"
#include "scenes/GameScene.h"
#include "input/TouchControls.h"
#include "renderer/UiRenderer.h"
#include "character/Animator.h"
// Harness de teste no PC: roda o Renderer real do jogo (GLES 3.x via Mesa/llvmpipe) e salva capturas PNG.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <string>
#include <vector>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include "renderer/Renderer.h"
#include "world/World.h"
#include "core/Assets.h"
#include "net/NetClient.h"

using namespace br;

static CameraParams makeCam(Vec3 pos, Vec3 target, float fov = 1.0f) {
    CameraParams c;
    c.pos = pos;
    c.forward = normalize(target - pos);
    c.right = normalize(cross(c.forward, Vec3(0, 1, 0)));
    c.up = cross(c.right, c.forward);
    c.view = Mat4::lookAt(pos, target, Vec3(0, 1, 0));
    c.fovY = fov;
    return c;
}

static void save(const char* path, int w, int h) {
    std::vector<unsigned char> px(size_t(w) * h * 4), flip(size_t(w) * h * 4);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < h; ++y) std::memcpy(&flip[size_t(y) * w * 4], &px[size_t(h - 1 - y) * w * 4], size_t(w) * 4);
    for (size_t i = 3; i < flip.size(); i += 4) flip[i] = 255;
    stbi_write_png(path, w, h, 4, flip.data(), w * 4);
}

int main(int argc, char** argv) {
    std::string outDir = argc > 1 ? argv[1] : ".";
    const int W = 1280, H = 720;
    auto getPlat = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    EGLDisplay d = getPlat(0x31DD, EGL_DEFAULT_DISPLAY, nullptr);
    EGLint a, b;
    if (!eglInitialize(d, &a, &b)) { std::fprintf(stderr, "EGL init falhou\n"); return 1; }
    eglBindAPI(EGL_OPENGL_ES_API);
    EGLint ca[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
                   EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_NONE};
    EGLConfig cfg; EGLint n; eglChooseConfig(d, ca, &cfg, 1, &n);
    EGLint pa[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE};
    EGLSurface s = eglCreatePbufferSurface(d, cfg, pa);
    EGLint cx[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLContext c = eglCreateContext(d, cfg, EGL_NO_CONTEXT, cx);
    eglMakeCurrent(d, s, s, c);
    std::fprintf(stderr, "GL: %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));

    assets::setRootDir(getenv("BR_ASSETS") ? getenv("BR_ASSETS") : "android/app/src/main/assets");
    World world;
    auto t0 = std::chrono::steady_clock::now();
    world.generate(20261212u);
    auto t1 = std::chrono::steady_clock::now();
    std::fprintf(stderr, "world.generate: %.0f ms, %zu props, %zu circ, %zu box\n", std::chrono::duration<double, std::milli>(t1 - t0).count(), world.props().size(), world.circles().size(), world.boxes().size());
    Quality q = Quality::Medium;
    if (getenv("QUALITY")) q = Quality(atoi(getenv("QUALITY")));
    Renderer r;
    if (!r.init(world, q)) { std::fprintf(stderr, "renderer.init falhou\n"); return 2; }
    auto t2 = std::chrono::steady_clock::now();
    std::fprintf(stderr, "renderer.init: %.0f ms\n", std::chrono::duration<double, std::milli>(t2 - t1).count());
    r.resize(W, H);

    struct Shot { const char* name; Vec3 pos, target; float time; };
    std::vector<Shot> shots;
    Vec3 sp = world.spawn();
    Vec3 pl = sp;
    Vec3 dc = world.demoCenter(); dc.y = world.terrainHeight(dc.x, dc.z);
    auto lookDir = Vec3(std::sin(world.spawnYaw()), 0, std::cos(world.spawnYaw()));
    shots.push_back({"spawn", sp - lookDir * 6.5f + Vec3(0, 3.5f, 0), sp + lookDir * 10.0f + Vec3(0, 1.5f, 0), 1.0f});
    shots.push_back({"demo", dc + Vec3(0, 7, 22), dc + Vec3(-6, 1.5f, 0), 1.0f});
    shots.push_back({"demo2", dc + Vec3(-18, 3.0f, 8), dc + Vec3(6, 2.0f, -4), 1.0f});
    shots.push_back({"lake", dc + Vec3(-10, 2.2f, 0), dc + Vec3(-40, 0.3f, 0), 2.0f});
    Vec3 tree(0,0,0), rock(0,0,0); bool ht=false, hr=false;
    for (const Placement& p : world.props()) {
        if (p.category == kTree && p.variant == 0 && !ht && std::hypot(p.pos.x - sp.x, p.pos.z - sp.z) < 60) { tree = p.pos; ht = true; }
        if (p.category == kRock && !hr && std::hypot(p.pos.x - sp.x, p.pos.z - sp.z) < 60) { rock = p.pos; hr = true; }
    }
    shots.push_back({"tree", tree + Vec3(5, 2.5f, 7), tree + Vec3(0, 4.5f, 0), 1.0f});
    shots.push_back({"rock", rock + Vec3(3.5f, 1.8f, 4.0f), rock + Vec3(0, 0.6f, 0), 1.0f});
    if (!world.houses().empty()) {
        const HouseInfo& h = world.houses()[0];
        Vec3 hp(h.x, h.y, h.z), f(std::sin(h.yaw), 0, std::cos(h.yaw));
        shots.push_back({"houseFront", hp + f * 19.0f + Vec3(0, 4.5f, 0), hp + Vec3(0, 1.6f, 0), 1.0f});
        shots.push_back({"houseBack", hp - f * 18.0f + Vec3(6, 5.0f, 0), hp + Vec3(0, 2.0f, 0), 1.0f});
        shots.push_back({"houseSide", hp + Vec3(f.z, 0, -f.x) * 20.0f + Vec3(0, 6.0f, 0), hp + Vec3(0, 2.0f, 0), 1.0f});
        shots.push_back({"houseInside", hp + f * 1.0f + Vec3(0, 1.7f, 0), hp - f * 3.0f + Vec3(0, 1.0f, 0), 1.0f});
    }
    for (const HouseInfo& h : world.houses()) if (h.variant == 3) {
        Vec3 hp(h.x, h.y, h.z), f(std::sin(h.yaw), 0, std::cos(h.yaw)), r(f.z, 0, -f.x);
        shots.push_back({"houseL_top", hp + f * 22.0f + r * 10.0f + Vec3(0, 16.0f, 0), hp + Vec3(0, 1.5f, 0), 1.0f});
        shots.push_back({"houseL_stairs", hp + r * 17.0f - f * 3.0f + Vec3(0, 5.0f, 0), hp + r * 7.0f - f * 3.0f + Vec3(0, 1.8f, 0), 1.0f});
        shots.push_back({"houseL_back", hp - f * 20.0f + r * 6.0f + Vec3(0, 6.0f, 0), hp + Vec3(0, 2.0f, 0), 1.0f});
        float lx = -4.3f, lz = 4.6f;  // dentro da ala esquerda, olhando para o fundo
        Vec3 inP = hp + Vec3(std::cos(h.yaw) * lx + std::sin(h.yaw) * lz, 1.7f, -std::sin(h.yaw) * lx + std::cos(h.yaw) * lz);
        shots.push_back({"houseL_inside", inP, inP - f * 6.0f - Vec3(0, 0.6f, 0) + r * 3.0f, 1.0f});
        break;
    }
    Vec3 beach(0,0,0);
    for (int ang = 0; ang < 360 && beach.y == 0; ang += 5)
        for (float rr = 20; rr < 600; rr += 2) {
            float x = sp.x + std::cos(ang * 0.01745f) * rr, z = sp.z + std::sin(ang * 0.01745f) * rr;
            if (world.terrainHeight(x, z) < 0.35f && std::fabs(x) < 600 && std::fabs(z) < 600) { beach = Vec3(x, world.terrainHeight(x, z), z); break; }
        }
    Vec3 bdir = normalize(Vec3(beach.x - sp.x, 0, beach.z - sp.z));
    shots.push_back({"beach", beach - bdir * 9.0f + Vec3(0, 2.8f, 0), beach + bdir * 8.0f, 2.0f});
    for (int k = 0; k < 3; ++k) {
        static const char* nm[3] = {"beachT0", "beachT1", "beachT2"};
        shots.push_back({nm[k], beach - bdir * 9.0f + Vec3(0, 2.8f, 0), beach + bdir * 8.0f, 2.0f + 0.0333f * float(k)});
    }
    shots.push_back({"sea", beach - bdir * 3.0f + Vec3(0, 1.8f, 0), beach + bdir * 60.0f + Vec3(0, 1.0f, 0), 3.0f});
    shots.push_back({"overview", Vec3(0, 330, -520), Vec3(0, 0, 0), 1.0f});
    shots.push_back({"sky", sp + Vec3(0, 1.8f, 0), sp + Vec3(40, 25.0f, 20), 1.0f});

    // argumentos extras: nomes de shots a gerar
    for (const Shot& sh : shots) {
        if (argc > 2) { bool want = false; for (int i = 2; i < argc; ++i) if (!std::strcmp(argv[i], sh.name)) want = true; if (!want) continue; }
        CameraParams cam = makeCam(sh.pos, sh.target);
        for (int f = 0; f < 2; ++f) r.render(cam, Vec3(9999, 0, 9999), 0.0f, sh.time);  // jogador fora de cena
        glFinish();
        std::string p = outDir + "/" + sh.name + ".png";
        save(p.c_str(), W, H);
        std::fprintf(stderr, "salvo %s\n", p.c_str());
    }
    if (getenv("POSES")) {  // folha de poses do personagem (cada animacao assentada por 4 s simulados)
        struct PoseDef { const char* name; AnimInput in; int emote; bool reload; bool fire; };
        auto mk = [](float speed, bool grounded = true) { AnimInput a; a.speed = speed; a.grounded = grounded; return a; };
        std::vector<PoseDef> defs;
        { AnimInput a = mk(0); defs.push_back({"idle", a, 0, false, false}); }
        defs.push_back({"walk", mk(2.8f), 0, false, false});
        defs.push_back({"run", mk(4.2f), 0, false, false});
        { AnimInput a = mk(0); a.crouching = true; defs.push_back({"crouch", a, 0, false, false}); }
        { AnimInput a = mk(1.6f); a.crouching = true; defs.push_back({"crouchwalk", a, 0, false, false}); }
        { AnimInput a = mk(0); a.prone = true; defs.push_back({"prone", a, 0, false, false}); }
        { AnimInput a = mk(0.8f); a.prone = true; defs.push_back({"pronecrawl", a, 0, false, false}); }
        { AnimInput a = mk(0); a.prone = true; a.armed = true; a.aiming = true; defs.push_back({"proneaim", a, 0, false, false}); }
        { AnimInput a = mk(0); a.crouching = true; a.armed = true; a.aiming = true; defs.push_back({"crouchaim", a, 0, false, false}); }
        { AnimInput a = mk(2, false); a.vy = 1.0f; defs.push_back({"jumptop", a, 0, false, false}); }
        { AnimInput a = mk(2, false); a.vy = 4; defs.push_back({"jump", a, 0, false, false}); }
        { AnimInput a = mk(2, false); a.vy = -6; defs.push_back({"fall", a, 0, false, false}); }
        { AnimInput a = mk(2.8f); a.swimming = true; defs.push_back({"swim", a, 0, false, false}); }
        { AnimInput a = mk(0); a.swimming = true; defs.push_back({"swimidle", a, 0, false, false}); }
        { AnimInput a = mk(0); a.dead = true; defs.push_back({"dead", a, 0, false, false}); }
        { AnimInput a = mk(0, false); a.freefall = true; defs.push_back({"freefall", a, 0, false, false}); }
        { AnimInput a = mk(0, false); a.parachute = true; defs.push_back({"parachute", a, 0, false, false}); }
        { AnimInput a = mk(0); a.inPlane = true; defs.push_back({"plane", a, 0, false, false}); }
        { AnimInput a = mk(0); a.armed = true; defs.push_back({"armed", a, 0, false, false}); }
        { AnimInput a = mk(0); a.armed = true; a.aiming = true; defs.push_back({"aim", a, 0, false, false}); }
        { AnimInput a = mk(4.2f); a.armed = true; defs.push_back({"armedrun", a, 0, false, false}); }
        { AnimInput a = mk(0); a.armed = true; a.aiming = true; defs.push_back({"reload", a, 0, true, false}); }
        { AnimInput a = mk(0); defs.push_back({"wave", a, 1, false, false}); }
        { AnimInput a = mk(0); defs.push_back({"dance", a, 2, false, false}); }
        Vec3 fp = sp;
        for (const PoseDef& d : defs) {
            Animator& an = r.character().anim();
            an.emote(d.emote);
            an.snap();
            float tt = 0;
            for (int i = 0; i < 120; ++i) { an.update(1.0f / 30.0f, d.in); tt += 1.0f / 30.0f; if (d.reload && i == 80) an.reload(); }
            if (d.reload) for (int i = 0; i < 25; ++i) an.update(1.0f / 30.0f, d.in);
            Vec3 cp = fp + Vec3(2.4f, 1.3f, 3.0f), tg = fp + Vec3(0, 0.9f, 0);
            CameraParams cam = makeCam(cp, tg);
            for (int f = 0; f < 2; ++f) r.render(cam, fp, 0.0f, 1.0f);
            glFinish();
            std::string pth = outDir + "/pose_" + d.name + ".png";
            save(pth.c_str(), W, H);
        }
    }
    if (getenv("HUD")) {
        UiRenderer ui; ui.init();
        TouchControls tc; tc.setScreen(W, H, 1.6f);
        Match m; m.init(world); m.phase = Phase::Playing; m.weapon[1] = kRifle; m.mag[1] = 30; m.current = 1; m.mag[1] = 22; m.reserve = 64; m.armor = 60; m.health = 78; m.kills = 3; m.medkits = 2;
        m.say("Pegou: Fuzil"); m.say("Kit médico usado (+50)");
        Vec3 fp = world.demoCenter(); fp.y = world.terrainHeight(fp.x, fp.z) ;
        Animator& an = r.character().anim();
        AnimInput ai; ai.armed = true; ai.aiming = true; ai.speed = 0.0f;
        an.snap(); for (int i = 0; i < 60; ++i) an.update(1.0f / 30.0f, ai);
        Vec3 pp = fp + Vec3(-14, 0, 6); pp.y = world.groundHeight(pp.x, pp.z);
        auto frame = [&](const char* name, Phase ph, bool edit, float alt) {
            m.phase = ph; m.nearLoot = ph == Phase::Playing ? 0 : -1;
            if (m.nearLoot == 0 && m.loot.empty()) m.nearLoot = -1;
            if (ph == Phase::Plane) m.planePos = Vec3(pp.x, 150, pp.z);
            if (edit) { tc.onDown(1, tc.cx(kBtnEdit), tc.cy(kBtnEdit)); tc.onUp(1); }
            Hud::updateVisibility(tc, m);
            Vec3 cpos = pp + Vec3(3.2f, 2.4f, 4.6f), tg = pp + Vec3(0, 1.5f, 0);
            CameraParams cam = makeCam(cpos, tg);
            m.tracers.clear(); m.tracers.push_back({pp + Vec3(0.3f, 1.4f, 0.5f), pp + Vec3(-8, 1.6f, -30), 1.0f});
            SceneExtras ex; ex.showPlayer = ph != Phase::Plane; ex.tracers.push_back({pp + Vec3(0.3f, 1.4f, 0.4f), pp + Vec3(-6, 1.7f, -26)});
            if (ph == Phase::Plane) { ex.plane = true; ex.planePos = Vec3(pp.x, 150, pp.z); ex.planeYaw = 1.5707963f; cam = makeCam(Vec3(pp.x - 40, 160, pp.z + 22), Vec3(pp.x, 150, pp.z)); }
            for (int f = 0; f < 2; ++f) r.render(cam, pp, 0.0f, 1.0f, false, &ex);
            ui.begin(W, H);
            Player dummy;
            Hud::draw(ui, tc, m, dummy, pp, 0.6f, 58.0f, alt);
            ui.end();
            glFinish();
            save((outDir + "/" + name + ".png").c_str(), W, H);
        };
        frame("hud_play", Phase::Playing, false, 0);
        frame("hud_plane", Phase::Plane, false, 150);
        frame("hud_edit", Phase::Playing, true, 0);
    }
    if (getenv("CAM")) {
        const HouseInfo& h = world.houses()[0];
        Animator& an = r.character().anim();
        AnimInput ai; ai.armed = true; an.snap(); for (int i = 0; i < 40; ++i) an.update(1.0f / 30.0f, ai);
        struct C { const char* n; Vec3 pos; float yaw; float shoulder, dist; };
        Vec3 inside(h.x, h.y, h.z), outside(h.x + std::sin(h.yaw) * 17.0f, 0, h.z + std::cos(h.yaw) * 17.0f); outside.y = world.groundHeight(outside.x, outside.z);
        Vec3 door(h.x + std::sin(h.yaw) * 5.0f, h.y, h.z + std::cos(h.yaw) * 5.0f);
        C cs[] = {{"cam_inside_a", inside, h.yaw + 3.14159f, 0.55f, 3.3f}, {"cam_inside_b", inside, h.yaw + 1.2f, 0.55f, 3.3f}, {"cam_door", door, h.yaw, 0.55f, 3.3f}, {"cam_outside", outside, h.yaw + 3.14159f, 0.55f, 3.3f}};
        for (const C& c : cs) {
            OrbitCamera cam; cam.setDistance(2.3f); cam.setFov(0.9f); cam.setShoulder(c.shoulder); cam.setEyeHeight(1.55f); cam.setYaw(c.yaw);
            for (int i = 0; i < 120; ++i) cam.update(1 / 60.f, world, c.pos, 0.0f, 0.0f);
            SceneExtras ex;
            for (int f = 0; f < 2; ++f) r.render(cam.params(), c.pos, c.yaw + 3.14159f, 1.0f, false, &ex);
            glFinish(); save((outDir + "/" + c.n + ".png").c_str(), W, H);
        }
    }
    if (getenv("SCENE")) {   // cena completa (GameScene): bots, dano, miras, ajustes
        GameScene gs; gs.init(); gs.resize(W, H, 1.6f);
        {   // lobby: principal e abas
            auto lrun = [&](int n) { for (int i = 0; i < n; ++i) gs.update(1.0f / 60.0f); };
            auto lsnap = [&](const char* name) { for (int f = 0; f < 2; ++f) gs.render(); glFinish(); save((outDir + "/" + name + ".png").c_str(), W, H); };
            {   // carregamento da abertura (imagem 2)
                int f = 0, shots = 0;
                for (; gs.loading() && f < 3000; ++f) {
                    gs.update(1.0f / 60.0f); gs.render(); glFinish();
                    if ((f == 1 && shots == 0) || (f == 50 && shots == 1) || (f == 100 && shots == 2)) { save((outDir + "/ld_start_" + std::to_string(shots) + ".png").c_str(), W, H); ++shots; }
                }
                std::fprintf(stderr, "abertura: carregamento terminou em %d quadros (%.1f s simulados), loading=%d\n", f, f / 60.0f, int(gs.loading()));
                lsnap("ld_start_fade");
            }
            lrun(90); lsnap("lb_main");
            Lobby::Panel ps[] = {Lobby::kWeapons, Lobby::kVault, Lobby::kCharacter, Lobby::kProfile, Lobby::kMissions, Lobby::kShop};
            const char* pn[] = {"lb_armas", "lb_cofre", "lb_personagem", "lb_perfil", "lb_missoes", "lb_loja"};
            for (int i = 0; i < 6; ++i) { gs.lobby().openPanel(ps[i]); lrun(20); lsnap(pn[i]); }
            gs.lobby().openPanel(Lobby::kPanelNone);
            if (!getenv("ONLINE")) {   // modo ONLINE sem servidor: a tela de carregamento tenta conectar, falha e volta ao lobby com aviso
                gs.profile().mode = 3; lrun(5); lsnap("lb_online");
                float jx0 = W * 1500.0f / 1672.0f, jy0 = H * 835.0f / 941.0f;
                gs.controls().onDown(7, jx0, jy0); gs.controls().onUp(7);
                int f0 = 0, sh = 0;
                for (; (gs.loading() || f0 < 2) && f0 < 3000; ++f0) {
                    gs.update(1.0f / 60.0f); gs.render(); glFinish();
                    if (f0 == 60) save((outDir + "/ld_online_conectando.png").c_str(), W, H);
                    (void)sh;
                }
                std::fprintf(stderr, "online sem servidor: voltou ao lobby apos %d quadros (%.1f s), inLobby=%d (esperado 1), loading=%d (esperado 0)\n", f0, f0 / 60.0f, int(gs.inLobby()), int(gs.loading()));
                lrun(10); lsnap("lb_online_falha");
                gs.profile().mode = 0; lrun(2);
            }
            if (getenv("ONLINE")) {   // ponta a ponta: o jogo entra num servidor Node real (127.0.0.1:7777) junto com um 2o cliente
                NetClient other;
                other.connect("127.0.0.1", 7777, "Ana");
                for (int i = 0; i < 60 && other.state() != NetClient::State::Connected; ++i) { other.update(0.02f); usleep(20000); }
                std::fprintf(stderr, "[E2E] cliente Ana: conectado=%d id=%d\n", int(other.state() == NetClient::State::Connected), other.myId());
                gs.profile().mode = 3; lrun(3);
                gs.controls().onDown(7, W * 1500.0f / 1672.0f, H * 835.0f / 941.0f); gs.controls().onUp(7);
                int f1 = 0;
                for (; (gs.loading() || f1 < 2) && f1 < 3000; ++f1) { gs.update(1.0f / 60.0f); gs.render(); glFinish(); other.update(1.0f / 60.0f); usleep(4000); }
                Match& mm = gs.match();
                std::fprintf(stderr, "[E2E] jogo: carregou em %d quadros, inLobby=%d, online=%d, fase=%d (1=Playing?)\n", f1, int(gs.inLobby()), int(mm.online), int(mm.phase));
                // Ana fica 9 m na frente da camera do jogador, olhando para ele
                Vec3 pp = gs.player().pos; float cy = gs.camera().yaw();
                Vec3 fw(-std::sin(cy), 0, -std::cos(cy)); Vec3 ap = pp + fw * 9.0f; ap.y = gs.world().groundHeight(ap.x, ap.z);
                auto pumpFrames = [&](int n) { for (int i = 0; i < n; ++i) {
                    NetSelf ns; ns.pos = ap; ns.yaw = std::atan2(pp.x - ap.x, pp.z - ap.z); ns.weapon = 1; ns.aiming = true; ns.speed = 0.0f;
                    other.sendState(ns); other.update(1.0f / 60.0f); gs.update(1.0f / 60.0f); gs.render(); usleep(4000); } glFinish(); };
                pumpFrames(90);
                Bot* rb = mm.remoteBot(1, false);
                std::fprintf(stderr, "[E2E] jogador remoto visto no jogo: %d nome='%s' dist=%.1f m vida=%.0f alive=%d\n", int(rb != nullptr), rb ? rb->name.c_str() : "", rb ? std::hypot(rb->body.pos.x - pp.x, rb->body.pos.z - pp.z) : -1.0f, rb ? rb->health : -1.0f, rb ? int(rb->alive) : -1);
                save((outDir + "/on_match.png").c_str(), W, H);
                // Ana acerta voce: 30 de dano -> vida 70 vinda do servidor
                other.sendHit(2, 28, false, 1); pumpFrames(30);
                std::fprintf(stderr, "[E2E] apos 28 de dano da Ana: vida=%.0f (esperado 72)\n", mm.health);
                // voce acerta Ana (relato de acerto vai ao servidor): 20 de dano
                mm.netHits.push_back({1, 20, kRifle, false}); pumpFrames(30);
                NetEvent ev; int gotDmg = -1, gotHp = -1; while (other.pollEvent(ev)) if (ev.type == NetEvent::Damage) { gotDmg = ev.dmg; gotHp = ev.b; }
                std::fprintf(stderr, "[E2E] Ana recebeu dano=%d vida nova=%d (esperado 20 e 80)\n", gotDmg, gotHp);
                // Ana atira: o rastro aparece no jogo
                other.sendShot(1, ap + Vec3(0, 1.4f, 0), pp + Vec3(0, 1.2f, 0)); size_t tr0 = mm.tracers.size(); pumpFrames(6);
                std::fprintf(stderr, "[E2E] rastro do tiro da Ana apareceu: %d\n", int(mm.tracers.size() > tr0 || !mm.tracers.empty()));
                // Ana elimina voce (3 acertos de 28: 72 -> 44 -> 16 -> 0)
                for (int k = 0; k < 3; ++k) { usleep(250000); other.sendHit(2, 28, false, 1); pumpFrames(20); }
                std::fprintf(stderr, "[E2E] apos 3 acertos: fase=%d (esperado Dead=%d) vida=%.0f\n", int(mm.phase), int(Phase::Dead), mm.health);
                save((outDir + "/on_dead.png").c_str(), W, H);
                // sair da partida: Ana ve a saida
                gs.controls().onDown(5, 0, 0); gs.controls().onUp(5);   // nada: so garante que o toque nao quebra
                pumpFrames(3);
                other.disconnect();
                gs.profile().mode = 0;
                std::fprintf(stderr, "[E2E] fim\n");
                return 0;
            }
            // toca no JOGAR (canto inferior direito, como na imagem de referencia 1672x941)
            float jx = W * 1500.0f / 1672.0f, jy = H * 835.0f / 941.0f;
            gs.controls().onDown(7, jx, jy); gs.controls().onUp(7);
            int f = 0;
            for (; (gs.loading() || f < 2) && f < 3000; ++f) {
                gs.update(1.0f / 60.0f); gs.render(); glFinish();
                if (f == 40) save((outDir + "/ld_match_0.png").c_str(), W, H);
                if (f == 110) save((outDir + "/ld_match_1.png").c_str(), W, H);
            }
            std::fprintf(stderr, "partida: carregamento terminou em %d quadros (%.1f s), inLobby=%d (esperado 0)\n", f, f / 60.0f, int(gs.inLobby()));
        }
        Match& m = gs.match(); Player& pl = gs.player(); OrbitCamera& cam = gs.camera(); World& wd = gs.world();
        Vec3 sp = wd.demoCenter(); sp.y = wd.groundHeight(sp.x, sp.z);
        pl.reset(sp); m.phase = Phase::Playing; m.spawnBots(sp, wd); m.botsFrozen = true; m.botRespawn = false; m.botDamageScale = 0.0f;
        // bots em fila a frente do jogador (olhando para ele), a 12, 22 e 40 m
        float aim = -1.5707963f;  // yaw da camera olhando para +x
        auto face = [&](float yaw) { cam.setYaw(yaw); cam.setPitch(0.12f); };
        face(aim);
        Vec3 fwd(-std::sin(aim), 0, -std::cos(aim)), rgt(std::cos(aim), 0, -std::sin(aim));
        float dd[6] = {13.0f, 24.0f, 40.0f, 30.0f, 55.0f, 18.0f}, ss[6] = {0.0f, 2.5f, -3.0f, -9.0f, 7.0f, 6.5f};
        for (size_t i = 0; i < m.bots.size(); ++i) {
            Vec3 p = sp + fwd * dd[i] + rgt * ss[i]; p.y = wd.groundHeight(p.x, p.z);
            m.bots[i].body.reset(p); m.bots[i].body.yaw = std::atan2(sp.x - p.x, sp.z - p.z); m.bots[i].alive = true; m.bots[i].health = i == 0 ? 55.0f : 100.0f;
            m.bots[i].crouch = i == 1;
        }
        auto run = [&](int frames) { for (int i = 0; i < frames; ++i) gs.update(1.0f / 60.0f); };
        auto snap = [&](const char* name) { for (int f = 0; f < 2; ++f) gs.render(); glFinish(); save((outDir + "/" + name + ".png").c_str(), W, H); };
        run(60);
        Bot& b0 = m.bots[0];
        m.pops.push_back({b0.body.pos + Vec3(0.0f, 1.66f, 0), 56, true, 0.9f, 0.0f});
        m.pops.push_back({b0.body.pos + Vec3(0.2f, 1.2f, 0), 28, false, 0.7f, 0.3f});
        m.pops.push_back({m.bots[1].body.pos + Vec3(0.0f, 0.9f, 0), 19, false, 0.5f, -0.2f});
        m.hitMarker = 0.9f; m.hitMarkerHead = 0.9f;
        m.hurtT = 1.0f; m.hurtHeading = 2.2f;
        snap("sc_bots");
        m.pops.clear(); m.hitMarker = 0; m.hitMarkerHead = 0; m.hurtT = 0;
        m.scoped = true; m.scopeSel = 0; run(90); snap("sc_reddot");
        m.scopeSel = 1; run(90); snap("sc_2x");
        m.scopeSel = 2; run(90); snap("sc_4x");
        m.current = 1; run(90); snap("sc_awm");
        m.scoped = false; m.current = 0; run(60);
        m.botsFrozen = true; face(0.0f); run(30);
        gs.controls().onDown(9, gs.controls().cx(kBtnSprint), gs.controls().cy(kBtnSprint)); gs.controls().onUp(9); run(50);
        std::fprintf(stderr, "correr: sprinting=%d\n", int(m.sprinting)); snap("sc_run");
        gs.controls().onDown(10, 150.0f, 560.0f); gs.controls().onMove(10, 170.0f, 480.0f); run(30);   // analogico: para de correr
        std::fprintf(stderr, "apos analogico: sprinting=%d\n", int(m.sprinting)); gs.controls().onUp(10); run(30);
        {   // mapa grande: toque no minimapa -> abre; toque no mapa -> marca; fechar -> marcacao no minimapa/bussola/tela
            Match& mm = gs.match();
            face(aim); run(10);
            gs.controls().onDown(12, 72.0f * 1.6f, 72.0f * 1.6f); gs.controls().onUp(12); run(3);
            std::fprintf(stderr, "mapa: aberto=%d (esperado 1)\n", int(gs.mapOpen()));
            snap("sc_mapa");
            MapLayout L = Hud::mapLayout(float(W), float(H), 1.6f);
            float tx = L.x + L.s * 0.70f, ty = L.y + L.s * 0.42f;
            gs.controls().onDown(13, tx, ty); gs.controls().onUp(13); run(3);
            std::fprintf(stderr, "marcacao: %d em (%.0f, %.0f) dist %.0f m\n", int(mm.hasMarker), mm.markerX, mm.markerZ, mm.markerDistance(gs.player().pos));
            snap("sc_mapa_marcado");
            gs.controls().onDown(14, L.closeX, L.closeY); gs.controls().onUp(14); run(3);
            std::fprintf(stderr, "mapa fechado=%d, marcacao continua=%d\n", int(!gs.mapOpen()), int(mm.hasMarker));
            Vec3 d = Vec3(mm.markerX, 0, mm.markerZ) - gs.player().pos; face(std::atan2(-d.x, -d.z) + 0.25f); run(20);
            snap("sc_marcacao_hud");
            mm.clearMarker();
        }
        gs.controls().openSettings(); run(2); snap("sc_settings");
        gs.controls().onDown(1, 1.0f, 1.0f); gs.controls().onUp(1);
    }
    // benchmark simples (CPU software, so serve para comparar antes/depois)
    {
        CameraParams cam = makeCam(sp - lookDir * 6.5f + Vec3(0, 3.5f, 0), sp + lookDir * 10.0f + Vec3(0, 1.5f, 0));
        auto a0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 10; ++i) r.render(cam, pl, 0.0f, 1.0f);
        glFinish();
        auto a1 = std::chrono::steady_clock::now();
        std::fprintf(stderr, "draw calls aprox: %d | triangulos de vegetacao: %lld\n", r.lastDrawCalls(), r.lastTriangles()); for (int c = 0; c < kCategoryCount; ++c) std::fprintf(stderr, "  cat %d: %lld tris\n", c, r.categoryTriangles(c));
        std::fprintf(stderr, "render medio (llvmpipe, 1280x720): %.1f ms\n", std::chrono::duration<double, std::milli>(a1 - a0).count() / 10.0);
    }
    GLenum err = glGetError();
    std::fprintf(stderr, "glGetError final: 0x%x\n", err);
    r.shutdown();
    return 0;
}
