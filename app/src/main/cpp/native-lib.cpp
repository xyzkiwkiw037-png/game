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

static GLuint g_prog = 0;
static GLuint g_vbo = 0;

static const char* kVertShader = R"(#version 300 es
layout(location = 0) in vec3 aPos;
uniform float uAngle;
uniform float uAspect;
void main() {
    float c = cos(uAngle);
    float s = sin(uAngle);
    vec3 p = vec3(aPos.x * c - aPos.z * s, aPos.y, aPos.x * s + aPos.z * c);
    p.z += 2.5;
    gl_Position = vec4(p.x / (p.z * uAspect), p.y / p.z, (p.z - 0.1) / 100.0, 1.0);
    gl_PointSize = 3.0;
}
)";

static const char* kFragShader = R"(#version 300 es
precision mediump float;
out vec4 fragColor;
void main() {
    fragColor = vec4(0.35, 1.0, 0.55, 1.0);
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

    g_buzzDpp = DppParser::InspectAndExtractPreview(base + "/DATAS/BUZZST.DPP", 2500);
    g_advenDpp = DppParser::InspectAndExtractPreview(base + "/WORLD/ADVEN1.DPP", 2500);

    env->ReleaseStringUTFChars(usrdirPath, path);

    std::string status =
        "Init.tsc: " + std::string(initOk ? "OK" : "GAGAL") +
        " | BUZZST.DPP (" + std::to_string(g_buzzDpp.fileSize / 1024) + " KB): " + g_buzzDpp.magicHex +
        "\nADVEN1.DPP (" + std::to_string(g_advenDpp.fileSize / 1024) + " KB): " + g_advenDpp.magicHex +
        "\nVertex 3D terdeteksi: " + std::to_string(g_buzzDpp.extractedVertices.size() / 3);
    return env->NewStringUTF(status.c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_onTouchInput(
        JNIEnv* env, jobject, jfloat x, jfloat y, jboolean down) {
    g_isTouching = down;
    if (down && g_screenW > 0 && g_screenH > 0) {
        g_touchX = x / static_cast<float>(g_screenW);
        g_touchY = y / static_cast<float>(g_screenH);
        g_rotAngle += 0.08f;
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

    // 1. Render Point-Cloud / Mesh 3D dari BUZZST.DPP di tengah layar
    if (g_prog != 0 && !g_buzzDpp.extractedVertices.empty()) {
        glUseProgram(g_prog);
        g_rotAngle += 0.015f;
        float aspect = (g_screenH > 0) ? static_cast<float>(g_screenW) / g_screenH : 1.77f;
        glUniform1f(glGetUniformLocation(g_prog, "uAngle"), g_rotAngle);
        glUniform1f(glGetUniformLocation(g_prog, "uAspect"), aspect);

        glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     g_buzzDpp.extractedVertices.size() * sizeof(float),
                     g_buzzDpp.extractedVertices.data(), GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(g_buzzDpp.extractedVertices.size() / 3));
    }

    // 2. Render HUD & VirtualPad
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
    glClearColor(0.06f, 0.10f, 0.18f, 1.0f);
}
