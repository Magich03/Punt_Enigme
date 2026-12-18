#include <android_native_app_glue.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cstdio>
#include "touch_controls.h"

namespace
{
constexpr const char *Tag = "Portal2Android";
struct AndroidWindow
{
    android_app *app = nullptr;
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface surface = EGL_NO_SURFACE;
    bool focused = false;
    bool reported = false;
    int width = 0, height = 0;
    unsigned frames = 0;
    portal2_android::TouchControls touch;

    void Destroy()
    {
        if (display != EGL_NO_DISPLAY)
        {
            eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            if (surface != EGL_NO_SURFACE) eglDestroySurface(display, surface);
            if (context != EGL_NO_CONTEXT) eglDestroyContext(display, context);
            eglTerminate(display);
        }
        display = EGL_NO_DISPLAY;
        context = EGL_NO_CONTEXT;
        surface = EGL_NO_SURFACE;
        width = height = 0;
    }

    bool Create()
    {
        Destroy();
        if (!app->window) return false;
        display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (display == EGL_NO_DISPLAY || !eglInitialize(display, nullptr, nullptr)) return Fail("initialize");
        if (!eglBindAPI(EGL_OPENGL_ES_API)) return Fail("bind API");
        const EGLint attributes[] = { EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_RED_SIZE, 8,
            EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
            EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE };
        EGLConfig config;
        EGLint count = 0;
        if (!eglChooseConfig(display, attributes, &config, 1, &count) || !count) return Fail("choose config");
        EGLint format = 0;
        eglGetConfigAttrib(display, config, EGL_NATIVE_VISUAL_ID, &format);
        ANativeWindow_setBuffersGeometry(app->window, 0, 0, format);
        surface = eglCreateWindowSurface(display, config, app->window, nullptr);
        const EGLint contextAttributes[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
        context = eglCreateContext(display, config, EGL_NO_CONTEXT, contextAttributes);
        if (surface == EGL_NO_SURFACE || context == EGL_NO_CONTEXT ||
            !eglMakeCurrent(display, surface, surface, context)) return Fail("create context/surface");
        eglSwapInterval(display, 1);
        reported = false;
        __android_log_print(ANDROID_LOG_INFO, Tag, "EGL ready: %s / %s", glGetString(GL_RENDERER), glGetString(GL_VERSION));
        return true;
    }

    bool Fail(const char *operation)
    {
        __android_log_print(ANDROID_LOG_ERROR, Tag, "EGL %s failed: 0x%x", operation, eglGetError());
        Destroy();
        return false;
    }

    void Draw()
    {
        eglQuerySurface(display, surface, EGL_WIDTH, &width);
        eglQuerySurface(display, surface, EGL_HEIGHT, &height);
        glViewport(0, 0, width, height);
        glDisable(GL_SCISSOR_TEST);
        glClearColor(0.04f, 0.08f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);
        glScissor(width / 8, height / 3, width / 4, height / 3);
        glClearColor(0.05f, 0.4f, 1.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glScissor(width * 5 / 8, height / 3, width / 4, height / 3);
        glClearColor(1.0f, 0.4f, 0.05f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
        glEnable(GL_SCISSOR_TEST);
        for (const auto &button : portal2_android::TouchButtons)
        {
            const bool pressed = (touch.State().buttons & button.button) != 0;
            glScissor(static_cast<int>((button.x - 0.05f) * width),
                static_cast<int>((1.0f - button.y - 0.08f) * height), width / 10, height * 16 / 100);
            glClearColor(pressed ? 1.0f : 0.3f, pressed ? 0.8f : 0.3f, 0.3f, 1);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        glScissor(static_cast<int>((0.18f + touch.State().side * 0.09f) * width),
            static_cast<int>((0.22f + touch.State().forward * 0.16f) * height), width / 30, height / 15);
        glClearColor(0.7f, 0.7f, 0.7f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
        if (!reported)
        {
            unsigned char pixel[4] = {};
            glReadPixels(width / 4, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            const GLenum error = glGetError();
            __android_log_print(ANDROID_LOG_INFO, Tag, "framebuffer %dx%d probe=%u,%u,%u,%u GLerror=0x%x",
                width, height, pixel[0], pixel[1], pixel[2], pixel[3], error);
            reported = true;
        }
        if (!eglSwapBuffers(display, surface))
        {
            const EGLint error = eglGetError();
            __android_log_print(ANDROID_LOG_ERROR, Tag, "EGL swap failed: 0x%x", error);
            if (error == EGL_CONTEXT_LOST || error == EGL_BAD_SURFACE) Create();
            else Destroy();
        }
        else if (++frames == 120) __android_log_print(ANDROID_LOG_INFO, Tag, "120 frames presented");
    }
};

void Command(android_app *app, int32_t command)
{
    auto &window = *static_cast<AndroidWindow *>(app->userData);
    switch (command)
    {
    case APP_CMD_INIT_WINDOW: window.Create(); break;
    case APP_CMD_TERM_WINDOW: window.touch.Reset(); window.Destroy(); break;
    case APP_CMD_GAINED_FOCUS: window.focused = true; break;
    case APP_CMD_LOST_FOCUS: window.focused = false; break;
    case APP_CMD_PAUSE: window.focused = false; break;
    default: break;
    }
    if (!window.focused) window.touch.Reset();
    __android_log_print(ANDROID_LOG_INFO, Tag, "lifecycle command=%d focused=%d surface=%d", command,
        window.focused, window.surface != EGL_NO_SURFACE);
}

int32_t Input(android_app *app, AInputEvent *event)
{
    auto &window = *static_cast<AndroidWindow *>(app->userData);
    if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION || window.width <= 0 || window.height <= 0) return 0;
    const int action = AMotionEvent_getAction(event);
    const int kind = action & AMOTION_EVENT_ACTION_MASK;
    const size_t index = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    const size_t count = AMotionEvent_getPointerCount(event);
    if (kind == AMOTION_EVENT_ACTION_CANCEL) window.touch.Reset();
    else if (kind == AMOTION_EVENT_ACTION_MOVE)
    {
        for (size_t i = 0; i < count; ++i)
            window.touch.Move(AMotionEvent_getPointerId(event, i), AMotionEvent_getX(event, i) / window.width,
                AMotionEvent_getY(event, i) / window.height);
    }
    else if (index < count)
    {
        const int id = AMotionEvent_getPointerId(event, index);
        if (kind == AMOTION_EVENT_ACTION_DOWN || kind == AMOTION_EVENT_ACTION_POINTER_DOWN)
            window.touch.Down(id, AMotionEvent_getX(event, index) / window.width, AMotionEvent_getY(event, index) / window.height);
        else if (kind == AMOTION_EVENT_ACTION_UP || kind == AMOTION_EVENT_ACTION_POINTER_UP)
            window.touch.Up(id);
    }
    if (kind != AMOTION_EVENT_ACTION_MOVE)
        __android_log_print(ANDROID_LOG_INFO, Tag, "touch action=%d buttons=0x%x", kind, window.touch.State().buttons);
    return 1;
}
}

extern "C" void android_main(android_app *app)
{
    AndroidWindow window;
    window.app = app;
    app->userData = &window;
    app->onAppCmd = Command;
    app->onInputEvent = Input;
    while (!app->destroyRequested)
    {
        const bool active = window.focused && window.surface != EGL_NO_SURFACE;
        android_poll_source *source = nullptr;
        int events = 0;
        const int result = ALooper_pollOnce(active ? 0 : -1, nullptr, &events, reinterpret_cast<void **>(&source));
        if (result >= 0 && source) source->process(app, source);
        if (!app->destroyRequested && window.focused && window.surface != EGL_NO_SURFACE) window.Draw();
    }
    window.Destroy();
}
