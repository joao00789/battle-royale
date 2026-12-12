#include <android/input.h>
#include <android_native_app_glue.h>
#include <chrono>
#include "core/Log.h"
#include "platform/EglContext.h"
#include "renderer/Renderer.h"

namespace {

struct App {
    br::EglContext egl;
    br::Renderer renderer;
    bool running = false;
    bool touching = false;
    float lastX = 0, lastY = 0;
};

void shutdownGraphics(App* a) {
    if (a->egl.valid()) a->renderer.shutdown();
    a->egl.shutdown();
    a->running = false;
}

void onCmd(android_app* app, int32_t cmd) {
    App* a = static_cast<App*>(app->userData);
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (app->window && a->egl.init(app->window) && a->renderer.init()) {
                a->renderer.resize(a->egl.width(), a->egl.height());
                a->running = true;
            } else {
                LOGE("Falha ao inicializar graficos");
                shutdownGraphics(a);
            }
            break;
        case APP_CMD_TERM_WINDOW:
            shutdownGraphics(a);
            break;
        case APP_CMD_WINDOW_RESIZED:
        case APP_CMD_CONFIG_CHANGED:
            break;
        default:
            break;
    }
}

int32_t onInput(android_app* app, AInputEvent* ev) {
    App* a = static_cast<App*>(app->userData);
    if (AInputEvent_getType(ev) != AINPUT_EVENT_TYPE_MOTION) return 0;
    float x = AMotionEvent_getX(ev, 0), y = AMotionEvent_getY(ev, 0);
    switch (AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK) {
        case AMOTION_EVENT_ACTION_DOWN:
            a->touching = true; a->lastX = x; a->lastY = y;
            break;
        case AMOTION_EVENT_ACTION_MOVE:
            if (a->touching) {
                a->renderer.orbit(-(x - a->lastX) * 0.005f, (y - a->lastY) * 0.005f);
                a->lastX = x; a->lastY = y;
            }
            break;
        case AMOTION_EVENT_ACTION_UP:
        case AMOTION_EVENT_ACTION_CANCEL:
            a->touching = false;
            break;
        default:
            break;
    }
    return 1;
}

}  // namespace

void android_main(android_app* app) {
    App state;
    app->userData = &state;
    app->onAppCmd = onCmd;
    app->onInputEvent = onInput;
    const auto start = std::chrono::steady_clock::now();

    while (!app->destroyRequested) {
        int events = 0;
        android_poll_source* source = nullptr;
        while (ALooper_pollAll(state.running ? 0 : -1, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) break;
        }
        if (app->destroyRequested) break;

        if (state.running) {
            float t = std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
            state.renderer.render(t);
            state.egl.swap();
        }
    }
    shutdownGraphics(&state);
}
