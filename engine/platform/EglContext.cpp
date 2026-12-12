#include "platform/EglContext.h"
#include "core/Log.h"
#include <GLES3/gl3.h>

namespace br {

static bool chooseConfig(EGLDisplay d, int depthBits, EGLConfig& out) {
    const EGLint attribs[] = {
        EGL_RENDERABLE_TYPE, 0x0040 /* EGL_OPENGL_ES3_BIT */,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 0,
        EGL_DEPTH_SIZE, depthBits,
        EGL_NONE};
    EGLint n = 0;
    return eglChooseConfig(d, attribs, &out, 1, &n) && n > 0;
}

bool EglContext::init(ANativeWindow* window) {
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display_ == EGL_NO_DISPLAY || !eglInitialize(display_, nullptr, nullptr)) {
        LOGE("EGL: falha ao inicializar o display");
        return false;
    }

    EGLConfig config = nullptr;
    if (!chooseConfig(display_, 24, config) && !chooseConfig(display_, 16, config)) {
        LOGE("EGL: nenhuma configuracao OpenGL ES 3.0 disponivel");
        shutdown();
        return false;
    }

    EGLint format = 0;
    eglGetConfigAttrib(display_, config, EGL_NATIVE_VISUAL_ID, &format);
    ANativeWindow_setBuffersGeometry(window, 0, 0, format);

    surface_ = eglCreateWindowSurface(display_, config, window, nullptr);
    const EGLint ctxAttribs[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, config, EGL_NO_CONTEXT, ctxAttribs);
    if (surface_ == EGL_NO_SURFACE || context_ == EGL_NO_CONTEXT) {
        LOGE("EGL: falha ao criar surface/contexto (erro 0x%x)", eglGetError());
        shutdown();
        return false;
    }
    if (!eglMakeCurrent(display_, surface_, surface_, context_)) {
        LOGE("EGL: eglMakeCurrent falhou (erro 0x%x)", eglGetError());
        shutdown();
        return false;
    }

    eglQuerySurface(display_, surface_, EGL_WIDTH, &width_);
    eglQuerySurface(display_, surface_, EGL_HEIGHT, &height_);
    LOGI("GL_VERSION: %s", reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    LOGI("GL_RENDERER: %s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    LOGI("Surface: %dx%d", width_, height_);
    return true;
}

void EglContext::shutdown() {
    if (display_ != EGL_NO_DISPLAY) {
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (context_ != EGL_NO_CONTEXT) eglDestroyContext(display_, context_);
        if (surface_ != EGL_NO_SURFACE) eglDestroySurface(display_, surface_);
        eglTerminate(display_);
    }
    display_ = EGL_NO_DISPLAY;
    surface_ = EGL_NO_SURFACE;
    context_ = EGL_NO_CONTEXT;
    width_ = height_ = 0;
}

void EglContext::swap() {
    if (display_ != EGL_NO_DISPLAY && surface_ != EGL_NO_SURFACE) eglSwapBuffers(display_, surface_);
}

}  // namespace br
