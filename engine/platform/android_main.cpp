#include <android/configuration.h>
#include <android/input.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <chrono>
#include "core/Assets.h"
#include "core/Log.h"
#include "platform/EglContext.h"
#include "lobby/Account.h"
#include "scenes/GameScene.h"

namespace {

struct App {
    br::EglContext egl;
    br::GameScene scene;
    bool running = false;
};

float screenDp(android_app* app) {
    int32_t density = app->config ? AConfiguration_getDensity(app->config) : 0;
    if (density <= 0 || density >= 0xfffe) density = 400;  // valor tipico de celular
    return float(density) / 160.0f;
}

// Esconde barras do sistema (tela cheia imersiva)
void setImmersive(android_app* app) {
    JavaVM* vm = app->activity->vm;
    JNIEnv* env = nullptr;
    if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return;
    jobject activity = app->activity->clazz;
    jclass activityCls = env->GetObjectClass(activity);
    jmethodID getWindow = env->GetMethodID(activityCls, "getWindow", "()Landroid/view/Window;");
    jobject window = getWindow ? env->CallObjectMethod(activity, getWindow) : nullptr;
    if (window) {
        jclass windowCls = env->GetObjectClass(window);
        jmethodID getDecor = env->GetMethodID(windowCls, "getDecorView", "()Landroid/view/View;");
        jobject decor = getDecor ? env->CallObjectMethod(window, getDecor) : nullptr;
        if (decor) {
            jclass viewCls = env->GetObjectClass(decor);
            jmethodID setVis = env->GetMethodID(viewCls, "setSystemUiVisibility", "(I)V");
            // LAYOUT_STABLE | LAYOUT_HIDE_NAVIGATION | LAYOUT_FULLSCREEN | HIDE_NAVIGATION | FULLSCREEN | IMMERSIVE_STICKY
            if (setVis) env->CallVoidMethod(decor, setVis, 0x100 | 0x200 | 0x400 | 0x2 | 0x4 | 0x1000);
        }
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    vm->DetachCurrentThread();
}

void shutdownGraphics(App* a) {
    if (a->egl.valid()) a->scene.shutdown();
    a->egl.shutdown();
    a->running = false;
}

void onCmd(android_app* app, int32_t cmd) {
    App* a = static_cast<App*>(app->userData);
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (app->window && a->egl.init(app->window) && (br::assets::setAndroidManager(app->activity->assetManager), br::assets::setWritableDir(app->activity->internalDataPath ? app->activity->internalDataPath : "."), a->scene.init())) {
                br::Account::setJavaVm(app->activity->vm, app->activity->clazz);
                a->scene.resize(a->egl.width(), a->egl.height(), screenDp(app));
                a->running = true;
            } else {
                LOGE("Falha ao inicializar graficos/cena");
                shutdownGraphics(a);
            }
            break;
        case APP_CMD_TERM_WINDOW:
            shutdownGraphics(a);
            break;
        case APP_CMD_GAINED_FOCUS:
            setImmersive(app);
            break;
        case APP_CMD_LOST_FOCUS:
            a->scene.controls().cancelAll();
            break;
        default:
            break;
    }
}

int32_t onInput(android_app* app, AInputEvent* ev) {
    App* a = static_cast<App*>(app->userData);
    if (AInputEvent_getType(ev) != AINPUT_EVENT_TYPE_MOTION || !a->running) return 0;
    const int32_t action = AMotionEvent_getAction(ev);
    const int32_t type = action & AMOTION_EVENT_ACTION_MASK;
    const size_t index = size_t((action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
    br::TouchControls& tc = a->scene.controls();
    switch (type) {
        case AMOTION_EVENT_ACTION_DOWN:
        case AMOTION_EVENT_ACTION_POINTER_DOWN:
            tc.onDown(AMotionEvent_getPointerId(ev, index), AMotionEvent_getX(ev, index), AMotionEvent_getY(ev, index));
            break;
        case AMOTION_EVENT_ACTION_MOVE:
            for (size_t i = 0; i < AMotionEvent_getPointerCount(ev); ++i)
                tc.onMove(AMotionEvent_getPointerId(ev, i), AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i));
            break;
        case AMOTION_EVENT_ACTION_UP:
        case AMOTION_EVENT_ACTION_POINTER_UP:
            tc.onUp(AMotionEvent_getPointerId(ev, index));
            break;
        case AMOTION_EVENT_ACTION_CANCEL:
            tc.cancelAll();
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

    auto last = std::chrono::steady_clock::now();
    while (!app->destroyRequested) {
        int events = 0;
        android_poll_source* source = nullptr;
        while (ALooper_pollAll(state.running ? 0 : -1, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) break;
        }
        if (app->destroyRequested) break;

        if (state.running) {
            auto now = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now - last).count();
            last = now;
            if (dt > 0.05f) dt = 0.05f;
            state.scene.update(dt);
            state.scene.render();
            state.egl.swap();
        } else {
            last = std::chrono::steady_clock::now();
        }
    }
    shutdownGraphics(&state);
}
