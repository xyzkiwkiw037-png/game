#include <jni.h>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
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

static float g_yaw = 0.0f;
static float g_camX = 0.0f;
static float g_camZ = 3.2f;
static bool g_showWorld = true;

static GLuint g_prog = 0;
static GLuint g_vbo = 0;

static const char* kVertShader = R"(#version 300 es
layout(location = 0) in vec3 aPos;
uniform float uYaw;
uniform float uAspect;
uniform vec3 uCamOffset;
out vec3 vWorldPos;
void main() {
    float c = cos(uYaw);
    float s = sin(uYaw);
    vec3 p = vec3(aPos.x * c - aPos.z * s, aPos.y, aPos.x * s + aPos.z * c);
    p += uCamOffset;
    vWorldPos = p;
    gl_Position = vec4(p.x / (max(p.z, 0.15) * uAspect), p.y / max(p.z, 0.15), (p.z - 0.1) / 120.0, 1.0);
    gl_PointSize = 3.0;
}
)";

static const char* kFragShader = R"(#version 300 es
precision mediump float;
in vec3 vWorldPos;
uniform vec3 uBaseColor;
out vec4 fragColor;
void main() {
    vec3 dx = dFdx(vWorldPos);
    vec3 dy = dFdy(vWorldPos);
    vec3 normal = normalize(cross(dx, dy));
    float light = clamp(abs(dot(normal, normalize(vec3(0.4, 0.8, -0.5)))), 0.30, 1.0);
    fragColor = vec4(uBaseColor * light, 1.0);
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
    engine.ExecuteFile("Init.tsc");
    g_hud.LoadFromTsc(base + "/ResGame.tsc");

    g_buzzDpp = DppParser::ParsePackage(base + "/DATAS/BUZZST.DPP", 4000);
    g_advenDpp = DppParser::ParsePackage(base + "/WORLD/ADVEN1.DPP", 8000);

    env->ReleaseStringUTFChars(usrdirPath, path);

    std::string status =
        "BUZZST (" + std::to_string(g_buzzDpp.fileSize / 1024) + "KB) " + g_buzzDpp.chunkSummary +
        " | Tris: " + std::to_string(g_buzzDpp.triangleVertices.size() / 9) +
        "\nADVEN1 (" + std::to_string(g_advenDpp.fileSize / 1024) + "KB) " + g_advenDpp.chunkSummary +
        " | Tris: " + std::to_string(g_advenDpp.triangleVertices.size() / 9) +
        "\nMode Aktif: " + std::string(g_showWorld ? "WORLD (ADVEN1.DPP)" : "KARAKTER (BUZZST.DPP)") + " [Sentuh Action untuk ganti]";
    return env->NewStringUTF(status.c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_onTouchInput(
        JNIEnv* env, jobject, jfloat x, jfloat y, jboolean down) {
    g_isTouching = down;
    if (down && g_screenW > 0 && g_screenH > 0) {
        g_touchX = x / static_cast<float>(g_screenW);
        g_touchY = y / static_cast<float>(g_screenH);
    } else {
        g_touchX = -1.0f;
        g_touchY = -1.0f;
        g_activeButton = "NONE";
    }
    std::string info = g_activeButton + " | Mode: " + (g_showWorld ? "ADVEN1" : "BUZZST");
    return env->NewStringUTF(info.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_onSurfaceCreated(JNIEnv*, jobject) {
    glClearColor(0.12f, 0.22f, 0.36f, 1.0f);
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

    const DppHeaderInfo& activePkg = g_showWorld ? g_advenDpp : g_buzzDpp;

    if (g_prog != 0 && !activePkg.triangleVertices.empty()) {
        glUseProgram(g_prog);
        float aspect = (g_screenH > 0) ? static_cast<float>(g_screenW) / g_screenH : 1.77f;
        glUniform1f(glGetUniformLocation(g_prog, "uYaw"), g_yaw);
        glUniform1f(glGetUniformLocation(g_prog, "uAspect"), aspect);
        glUniform3f(glGetUniformLocation(g_prog, "uCamOffset"), g_camX, -0.2f, g_camZ);

        if (g_showWorld) {
            glUniform3f(glGetUniformLocation(g_prog, "uBaseColor"), 0.85f, 0.72f, 0.48f); // Warna ruangan kayu/mainan
        } else {
            glUniform3f(glGetUniformLocation(g_prog, "uBaseColor"), 0.45f, 0.90f, 0.35f); // Hijau-putih Buzz Lightyear
        }

        glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     activePkg.triangleVertices.size() * sizeof(float),
                     activePkg.triangleVertices.data(), GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(activePkg.triangleVertices.size() / 3));
    }

    // Render HUD & VirtualPad + Kontrol Kamera 3D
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
                if (w.name == "LeftStick") {
                    float relX = (g_touchX - (w.x + w.w * 0.5f)) / (w.w * 0.5f);
                    float relY = (g_touchY - (w.y + w.h * 0.5f)) / (w.h * 0.5f);
                    g_camX -= relX * 0.06f;
                    g_camZ = std::max(0.5f, g_camZ + relY * 0.06f);
                } else if (w.name == "RightStick") {
                    float relX = (g_touchX - (w.x + w.w * 0.5f)) / (w.w * 0.5f);
                    g_yaw += relX * 0.05f;
                } else if (w.name == "Action") {
                    g_showWorld = !g_showWorld;
                    g_isTouching = false; // cegah toggle berulang dalam satu sentuhan
                }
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
    glClearColor(0.12f, 0.22f, 0.36f, 1.0f);
}
