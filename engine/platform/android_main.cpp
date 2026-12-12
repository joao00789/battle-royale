#include <android/configuration.h>
#include <android/input.h>
#include <android_native_app_glue.h>
#include <jni.h>
#include <chrono>
#include <string>
#include "core/Log.h"
#include "platform/Assets.h"
#include "platform/EglContext.h"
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

// Abre o "compartilhar" do Android com o texto (da para salvar em Arquivos, mandar por WhatsApp, copiar, etc.)
void shareText(android_app* app, const std::string& text) {
    JavaVM* vm = app->activity->vm;
    JNIEnv* env = nullptr;
    if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env) return;
    jclass intentCls = env->FindClass("android/content/Intent");
    jmethodID ctor = env->GetMethodID(intentCls, "<init>", "(Ljava/lang/String;)V");
    jobject intent = env->NewObject(intentCls, ctor, env->NewStringUTF("android.intent.action.SEND"));
    jmethodID setType = env->GetMethodID(intentCls, "setType", "(Ljava/lang/String;)Landroid/content/Intent;");
    env->CallObjectMethod(intent, setType, env->NewStringUTF("text/plain"));
    jmethodID putExtra = env->GetMethodID(intentCls, "putExtra", "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/Intent;");
    env->CallObjectMethod(intent, putExtra, env->NewStringUTF("android.intent.extra.SUBJECT"), env->NewStringUTF("mapa-alteracoes.txt"));
    env->CallObjectMethod(intent, putExtra, env->NewStringUTF("android.intent.extra.TEXT"), env->NewStringUTF(text.c_str()));
    jmethodID chooserFn = env->GetStaticMethodID(intentCls, "createChooser", "(Landroid/content/Intent;Ljava/lang/CharSequence;)Landroid/content/Intent;");
    jobject chooser = env->CallStaticObjectMethod(intentCls, chooserFn, intent, env->NewStringUTF("Enviar alteracoes do mapa"));
    jobject activity = app->activity->clazz;
    jmethodID start = env->GetMethodID(env->GetObjectClass(activity), "startActivity", "(Landroid/content/Intent;)V");
    if (chooser && start) env->CallVoidMethod(activity, start, chooser);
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
            if (app->window && a->egl.init(app->window) && a->scene.init()) {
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
            a->scene.cancelTouches();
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
    br::GameScene& sc = a->scene;
    switch (type) {
        case AMOTION_EVENT_ACTION_DOWN:
        case AMOTION_EVENT_ACTION_POINTER_DOWN:
            sc.onTouchDown(AMotionEvent_getPointerId(ev, index), AMotionEvent_getX(ev, index), AMotionEvent_getY(ev, index));
            break;
        case AMOTION_EVENT_ACTION_MOVE:
            for (size_t i = 0; i < AMotionEvent_getPointerCount(ev); ++i)
                sc.onTouchMove(AMotionEvent_getPointerId(ev, i), AMotionEvent_getX(ev, i), AMotionEvent_getY(ev, i));
            break;
        case AMOTION_EVENT_ACTION_UP:
        case AMOTION_EVENT_ACTION_POINTER_UP:
            sc.onTouchUp(AMotionEvent_getPointerId(ev, index));
            break;
        case AMOTION_EVENT_ACTION_CANCEL:
            sc.cancelTouches();
            break;
        default:
            break;
    }
    return 1;
}

}  // namespace

void android_main(android_app* app) {
    App state;
    br::assets::setAndroidManager(app->activity->assetManager);
    app->userData = &state;
    app->onAppCmd = onCmd;
    app->onInputEvent = onInput;

    // pasta do .txt do mapa: preferimos a pasta externa do app (Android/data/<pacote>/files)
    const char* dir = app->activity->externalDataPath ? app->activity->externalDataPath : app->activity->internalDataPath;
    if (dir) state.scene.setDataDir(dir);
    state.scene.shareText = [app](const std::string& t) { shareText(app, t); };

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
