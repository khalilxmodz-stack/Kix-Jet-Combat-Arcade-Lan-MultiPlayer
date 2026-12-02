#include <android_native_app_glue.h>
#include <android/log.h>
#include <android/input.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <cmath>
#include <cstdint>
#include <cstring>

#define LOG_TAG "KIXJetCombat"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

struct Vec2 { float x, y; };

struct Mat4 {
    float v[16]{};
};

static Mat4 identity() {
    Mat4 m{};
    m.v[0] = m.v[5] = m.v[10] = m.v[15] = 1.0f;
    return m;
}

static Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int c = 0; c < 4; ++c)
        for (int row = 0; row < 4; ++row)
            for (int k = 0; k < 4; ++k)
                r.v[c * 4 + row] += a.v[k * 4 + row] * b.v[c * 4 + k];
    return r;
}

static Mat4 translation(float x, float y, float z) {
    Mat4 m = identity();
    m.v[12] = x; m.v[13] = y; m.v[14] = z;
    return m;
}

static Mat4 rotationX(float a) {
    Mat4 m = identity(); const float c = cosf(a), s = sinf(a);
    m.v[5] = c; m.v[6] = s; m.v[9] = -s; m.v[10] = c;
    return m;
}
static Mat4 rotationY(float a) {
    Mat4 m = identity(); const float c = cosf(a), s = sinf(a);
    m.v[0] = c; m.v[2] = -s; m.v[8] = s; m.v[10] = c;
    return m;
}
static Mat4 rotationZ(float a) {
    Mat4 m = identity(); const float c = cosf(a), s = sinf(a);
    m.v[0] = c; m.v[1] = s; m.v[4] = -s; m.v[5] = c;
    return m;
}

static Mat4 perspective(float fovy, float aspect, float nearZ, float farZ) {
    Mat4 m{};
    const float f = 1.0f / tanf(fovy * 0.5f);
    m.v[0] = f / aspect;
    m.v[5] = f;
    m.v[10] = (farZ + nearZ) / (nearZ - farZ);
    m.v[11] = -1.0f;
    m.v[14] = (2.0f * farZ * nearZ) / (nearZ - farZ);
    return m;
}

static const char* VERTEX_SHADER =
    "attribute vec3 aPosition; uniform mat4 uMVP; "
    "void main(){ gl_Position = uMVP * vec4(aPosition,1.0); }";
static const char* FRAGMENT_SHADER =
    "precision mediump float; uniform vec4 uColor; "
    "void main(){ gl_FragColor = uColor; }";

static GLuint compileShader(GLenum type, const char* source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0; glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512]{}; glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        LOGE("Shader compile failed: %s", log);
        glDeleteShader(shader); return 0;
    }
    return shader;
}

static GLuint createProgram() {
    GLuint vs = compileShader(GL_VERTEX_SHADER, VERTEX_SHADER);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, FRAGMENT_SHADER);
    if (!vs || !fs) return 0;
    GLuint p = glCreateProgram();
    glAttachShader(p, vs); glAttachShader(p, fs);
    glBindAttribLocation(p, 0, "aPosition");
    glLinkProgram(p);
    glDeleteShader(vs); glDeleteShader(fs);
    GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { glDeleteProgram(p); return 0; }
    return p;
}

// Simple low-poly jet, facing toward negative Z.
static const GLfloat JET_VERTICES[] = {
    // Fuselage
     0.00f, 0.00f,-2.20f,  -0.18f, 0.00f, 0.35f,   0.18f, 0.00f, 0.35f,
     0.00f, 0.12f,-1.35f,   0.00f, 0.00f,-2.20f,   0.18f, 0.00f, 0.35f,
     0.00f, 0.12f,-1.35f,  -0.18f, 0.00f, 0.35f,   0.00f, 0.00f,-2.20f,
    // Wings
    -0.12f,0.02f,-0.55f,  -1.75f,0.00f,0.55f,  -0.18f,0.00f,0.35f,
     0.12f,0.02f,-0.55f,   0.18f,0.00f,0.35f,   1.75f,0.00f,0.55f,
    // Tail wings
    -0.10f,0.02f,0.55f,  -0.72f,0.00f,1.25f,  -0.18f,0.00f,0.35f,
     0.10f,0.02f,0.55f,   0.18f,0.00f,0.35f,   0.72f,0.00f,1.25f,
    // Vertical fin
     0.00f,0.05f,0.15f,  0.00f,0.75f,0.95f,  0.00f,0.05f,1.10f
};

struct Engine {
    android_app* app = nullptr;
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    GLuint program = 0;
    GLint mvpLocation = -1;
    GLint colorLocation = -1;
    int width = 1, height = 1;
    bool initialized = false;
    bool touching = false;
    float anchorX = 0, anchorY = 0;
    float stickX = 0, stickY = 0;
    float pitch = 0, roll = 0, yaw = 0;
    float throttle = 0.68f;
};

static bool initDisplay(Engine& e) {
    e.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (e.display == EGL_NO_DISPLAY || !eglInitialize(e.display, nullptr, nullptr)) return false;

    const EGLint attrs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_DEPTH_SIZE, 16, EGL_NONE
    };
    EGLConfig config{}; EGLint count = 0;
    if (!eglChooseConfig(e.display, attrs, &config, 1, &count) || count == 0) return false;
    const EGLint contextAttrs[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    e.context = eglCreateContext(e.display, config, EGL_NO_CONTEXT, contextAttrs);
    e.surface = eglCreateWindowSurface(e.display, config, e.app->window, nullptr);
    if (e.context == EGL_NO_CONTEXT || e.surface == EGL_NO_SURFACE) return false;
    if (!eglMakeCurrent(e.display, e.surface, e.surface, e.context)) return false;

    eglQuerySurface(e.display, e.surface, EGL_WIDTH, &e.width);
    eglQuerySurface(e.display, e.surface, EGL_HEIGHT, &e.height);
    e.program = createProgram();
    if (!e.program) return false;
    e.mvpLocation = glGetUniformLocation(e.program, "uMVP");
    e.colorLocation = glGetUniformLocation(e.program, "uColor");
    glEnable(GL_DEPTH_TEST);
    glViewport(0, 0, e.width, e.height);
    e.initialized = true;
    return true;
}

static void shutdownDisplay(Engine& e) {
    e.initialized = false;
    if (e.display != EGL_NO_DISPLAY) {
        eglMakeCurrent(e.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (e.program) glDeleteProgram(e.program);
        if (e.surface != EGL_NO_SURFACE) eglDestroySurface(e.display, e.surface);
        if (e.context != EGL_NO_CONTEXT) eglDestroyContext(e.display, e.context);
        eglTerminate(e.display);
    }
    e.display = EGL_NO_DISPLAY; e.surface = EGL_NO_SURFACE; e.context = EGL_NO_CONTEXT;
    e.program = 0;
}

static void drawMesh(Engine& e, const GLfloat* vertices, int count,
                     const Mat4& mvp, float r, float g, float b, float a = 1.0f) {
    glUseProgram(e.program);
    glUniformMatrix4fv(e.mvpLocation, 1, GL_FALSE, mvp.v);
    glUniform4f(e.colorLocation, r, g, b, a);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, vertices);
    glDrawArrays(GL_TRIANGLES, 0, count);
    glDisableVertexAttribArray(0);
}

static void render(Engine& e) {
    if (!e.initialized || e.width <= 0 || e.height <= 0) return;
    const float dt = 1.0f / 60.0f;
    const float targetPitch = -e.stickY * 0.72f;
    const float targetRoll = -e.stickX * 0.95f;
    e.pitch += (targetPitch - e.pitch) * 3.0f * dt;
    e.roll += (targetRoll - e.roll) * 3.0f * dt;
    e.yaw += e.roll * 0.12f * dt;

    glViewport(0, 0, e.width, e.height);
    glClearColor(0.24f, 0.58f, 0.82f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    Mat4 proj = perspective(0.95f, (float)e.width / (float)e.height, 0.1f, 100.0f);
    Mat4 view = translation(0.0f, -1.15f, -7.2f);
    Mat4 model = multiply(rotationY(e.yaw), multiply(rotationZ(e.roll), rotationX(e.pitch)));
    Mat4 mvp = multiply(proj, multiply(view, model));
    drawMesh(e, JET_VERTICES, (int)(sizeof(JET_VERTICES) / sizeof(GLfloat) / 3),
             mvp, 0.78f, 0.82f, 0.86f);

    // Simple dark canopy.
    const GLfloat canopy[] = {
        -0.11f,0.12f,-1.15f, 0.11f,0.12f,-1.15f, 0.0f,0.27f,-0.72f
    };
    drawMesh(e, canopy, 3, mvp, 0.06f, 0.18f, 0.25f);

    eglSwapBuffers(e.display, e.surface);
}

static int32_t handleInput(android_app*, AInputEvent* event) {
    // The active Engine instance is stored in userData by the event callback wrapper.
    return 0;
}

static int32_t onInput(android_app* app, AInputEvent* event) {
    auto* e = static_cast<Engine*>(app->userData);
    if (!e || AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION) return 0;
    const int action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
    const float x = AMotionEvent_getX(event, 0);
    const float y = AMotionEvent_getY(event, 0);

    if (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_POINTER_DOWN) {
        e->touching = true; e->anchorX = x; e->anchorY = y;
        e->stickX = e->stickY = 0.0f;
    } else if (action == AMOTION_EVENT_ACTION_MOVE && e->touching) {
        const float scale = (float)(e->width < e->height ? e->width : e->height) * 0.30f;
        e->stickX = fmaxf(-1.0f, fminf(1.0f, (x - e->anchorX) / scale));
        e->stickY = fmaxf(-1.0f, fminf(1.0f, (y - e->anchorY) / scale));
    } else if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_CANCEL ||
               action == AMOTION_EVENT_ACTION_POINTER_UP) {
        e->touching = false; e->stickX = e->stickY = 0.0f;
    }
    return 1;
}

static void onAppCmd(android_app* app, int32_t cmd) {
    auto* e = static_cast<Engine*>(app->userData);
    if (!e) return;
    switch (cmd) {
        case APP_CMD_INIT_WINDOW:
            if (app->window && !e->initialized && !initDisplay(*e))
                LOGE("Failed to initialize EGL/OpenGL ES");
            break;
        case APP_CMD_TERM_WINDOW:
            shutdownDisplay(*e);
            break;
        default: break;
    }
}

void android_main(android_app* app) {
    app_dummy();
    Engine engine{}; engine.app = app;
    app->userData = &engine;
    app->onAppCmd = onAppCmd;
    app->onInputEvent = onInput;

    while (true) {
        int events = 0; android_poll_source* source = nullptr;
        while (ALooper_pollAll(engine.initialized ? 0 : -1, nullptr, &events,
                               reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(app, source);
            if (app->destroyRequested) { shutdownDisplay(engine); return; }
        }
        if (engine.initialized) render(engine);
    }
}
