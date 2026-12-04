#include <jni.h>
#include <string>
#include <vector>
#include <cmath>
#include <GLES3/gl3.h>
#include "TscInterpreter.h"
#include "HudSystem.h"
#include "DppParser.h"

static HudSystem g_hud;
static DppHeaderInfo g_buzzDpp;
static DppHeaderInfo g_advenDpp;
static int g_screenW = 1280;
static int g_screenH = 720;
static float g_touchX = -1.0f;
static float g_touchY = -1.0f;
static bool g_isTouching = false;
static std::string g_activeButton = "NONE";
static float g_rotAngle = 0.0f;
static float g_camDist = 2.8f;

static GLuint g_prog = 0;
static GLuint g_vbo = 0;

static const char* kVertShader = R"(#version 300 es
layout(location = 0) in vec3 aPos;
uniform float uAngle;
uniform float uAspect;
uniform float uDist;
out float vDepth;
void main() {
    float c = cos(uAngle);
    float s = sin(uAngle);
    vec3 p = vec3(aPos.x * c - aPos.z * s, aPos.y, aPos.x * s + aPos.z * c);
    p.z += uDist;
    vDepth = p.z;
    gl_Position = vec4(p.x / (p.z * uAspect), p.y / p.z, (p.z - 0.1) / 100.0, 1.0);
    gl_PointSize = 3.5;
}
)";

static const char* kFragShader = R"(#version 300 es
precision mediump float;
in float vDepth;
out vec4 fragColor;
void main() {
    float shade = clamp(1.4 - (vDepth * 0.22), 0.25, 1.0);
    fragColor = vec4(0.25 * shade, 0.95 * shade, 0.55 * shade, 1.0);
}
)";

static GLuint CompileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    return s;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_startEngine(
        JNIEnv* env, jobject, jstring usrdirPath) {
    const char* path = env->GetStringUTFChars(usrdirPath, nullptr);
    std::string base(path);

    TscInterpreter engine(base);
    bool initOk = engine.ExecuteFile("Init.tsc");
    g_hud.LoadFromTsc(base + "/ResGame.tsc");

    g_buzzDpp = DppParser::LoadAndDecompress(base + "/DATAS/BUZZST.DPP", 12000);
    g_advenDpp = DppParser::LoadAndDecompress(base + "/WORLD/ADVEN1.DPP", 12000);

    env->ReleaseStringUTFChars(usrdirPath, path);

    std::string status =
        "Engine: " + g_buzzDpp.versionBanner +
        "\nBUZZST.DPP: " + std::to_string(g_buzzDpp.fileSize / 1024) + " KB -> Unpacked: " +
        std::to_string(g_buzzDpp.decompressedSize / 1024) + " KB (" +
        std::to_string(g_buzzDpp.vertices.size() / 3) + " vertex)" +
        "\nADVEN1.DPP: " + std::to_string(g_advenDpp.fileSize / 1024) + " KB -> Unpacked: " +
        std::to_string(g_advenDpp.decompressedSize / 1024) + " KB (" +
        std::to_string(g_advenDpp.vertices.size() / 3) + " vertex)";
    return env->NewStringUTF(status.c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_onTouchInput(
        JNIEnv* env, jobject, jfloat x, jfloat y, jboolean down) {
    g_isTouching = down;
    if (down && g_screenW > 0 && g_screenH > 0) {
        g_touchX = x / static_cast<float>(g_screenW);
        g_touchY = y / static_cast<float>(g_screenH);
        g_rotAngle += 0.06f;
    } else {
        g_touchX = -1.0f;
        g_touchY = -1.0f;
        g_activeButton = "NONE";
    }
    return env->NewStringUTF(g_activeButton.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_onSurfaceCreated(JNIEnv*, jobject) {
    glClearColor(0.06f, 0.10f, 0.18f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    GLuint vs = CompileShader(GL_VERTEX_SHADER, kVertShader);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, kFragShader);
    g_prog = glCreateProgram();
    glAttachShader(g_prog, vs);
    glAttachShader(g_prog, fs);
    glLinkProgram(g_prog);
    glGenBuffers(1, &g_vbo);
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_onSurfaceChanged(JNIEnv*, jobject, jint w, jint h) {
    g_screenW = w;
    g_screenH = h;
    glViewport(0, 0, w, h);
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_onDrawFrame(JNIEnv*, jobject) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const auto& activeVerts = !g_buzzDpp.vertices.empty() ? g_buzzDpp.vertices : g_advenDpp.vertices;

    if (g_prog != 0 && !activeVerts.empty()) {
        glUseProgram(g_prog);
        g_rotAngle += 0.012f;
        float aspect = (g_screenH > 0) ? static_cast<float>(g_screenW) / g_screenH : 1.77f;
        glUniform1f(glGetUniformLocation(g_prog, "uAngle"), g_rotAngle);
        glUniform1f(glGetUniformLocation(g_prog, "uAspect"), aspect);
        glUniform1f(glGetUniformLocation(g_prog, "uDist"), g_camDist);

        glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     activeVerts.size() * sizeof(float),
                     activeVerts.data(), GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(activeVerts.size() / 3));
    }

    // Render HUD & VirtualPad
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_SCISSOR_TEST);
    if (!g_isTouching) g_activeButton = "NONE";

    for (const auto& pair : g_hud.dialogs) {
        const auto& dlg = pair.second;
        if (dlg.name != "Dialog_VirtualPad" &&
            dlg.name != "Dialog_PlayerIconeLeft" &&
            dlg.name != "Dialog_PlayerEnergyLeft" &&
            dlg.name != "Dialog_StarItems") continue;

        for (const auto& w : dlg.widgets) {
            if (w.x < 0.0f || w.w <= 0.0f || w.h <= 0.0f) continue;

            bool hit = g_isTouching &&
                       (g_touchX >= w.x && g_touchX <= (w.x + w.w)) &&
                       (g_touchY >= w.y && g_touchY <= (w.y + w.h));

            if (hit && dlg.name == "Dialog_VirtualPad") {
                g_activeButton = w.name;
                if (w.name == "LeftStick") g_camDist = std::max(1.2f, g_camDist - 0.05f);
                if (w.name == "RightStick") g_camDist = std::min(8.0f, g_camDist + 0.05f);
            }

            int px = static_cast<int>(w.x * g_screenW);
            int py = static_cast<int>((1.0f - (w.y + w.h)) * g_screenH);
            int pw = static_cast<int>(w.w * g_screenW);
            int ph = static_cast<int>(w.h * g_screenH);

            glScissor(px, py, pw, ph);
            if (hit) {
                glClearColor(0.15f, 0.90f, 0.35f, 1.0f);
            } else if (dlg.name == "Dialog_VirtualPad") {
                glClearColor(0.20f, 0.65f, 0.95f, 1.0f);
            } else {
                glClearColor(0.95f, 0.75f, 0.15f, 1.0f);
            }
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.06f, 0.10f, 0.18f, 1.0f);
}
