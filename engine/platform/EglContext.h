#pragma once
#include <EGL/egl.h>
#include <android/native_window.h>

namespace br {

// Cria e gerencia o contexto EGL / OpenGL ES 3.0 para uma janela Android.
class EglContext {
public:
    bool init(ANativeWindow* window);
    void shutdown();
    void swap();
    bool valid() const { return surface_ != EGL_NO_SURFACE; }
    int width() const { return width_; }
    int height() const { return height_; }

private:
    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLSurface surface_ = EGL_NO_SURFACE;
    EGLContext context_ = EGL_NO_CONTEXT;
    int width_ = 0, height_ = 0;
};

}  // namespace br
