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
static float g_playerX = 0.0f;
static float g_playerY = 0.0f;
static float g_playerZ = 3.0f;
static float g_velY = 0.0f;
static bool g_showWorld = true;
static bool g_inBootMenu = true; // Layar booting awal sebelum masuk ke level 3D

static GLuint g_prog = 0;
static GLuint g_vbo = 0;
static GLuint g_ebo = 0;
static GLuint g_uiProg = 0;
static GLuint g_uiVbo = 0;
static GLuint g_iconTex = 0;

static const char* kVertShader = R"(#version 300 es
layout(location = 0) in vec3 aPos;
uniform float uYaw;
uniform float uAspect;
uniform vec3 uCamOffset;
out vec3 vWorldPos;
out float vHeight;
void main() {
    float c = cos(uYaw);
    float s = sin(uYaw);
    vec3 p = vec3(aPos.x * c - aPos.z * s, aPos.y, aPos.x * s + aPos.z * c);
    vHeight = aPos.y;
    p += uCamOffset;
    vWorldPos = p;
    gl_Position = vec4(p.x / (max(p.z, 0.15) * uAspect), p.y / max(p.z, 0.15), (p.z - 0.1) / 120.0, 1.0);
}
)";

static const char* kFragShader = R"(#version 300 es
precision mediump float;
in vec3 vWorldPos;
in float vHeight;
uniform vec3 uBaseColor;
out vec4 fragColor;
void main() {
    vec3 dx = dFdx(vWorldPos);
    vec3 dy = dFdy(vWorldPos);
    vec3 normal = normalize(cross(dx, dy));
    float light = clamp(abs(dot(normal, normalize(vec3(0.3, 0.9, -0.4)))), 0.35, 1.0);
    vec3 tint = mix(uBaseColor * 0.75, uBaseColor * 1.25, clamp(vHeight + 0.5, 0.0, 1.0));
    fragColor = vec4(tint * light, 1.0);
}
)";

static const char* kUiVert = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
out vec2 vUv;
void main() {
    vUv = aUv;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

static const char* kUiFrag = R"(#version 300 es
precision mediump float;
in vec2 vUv;
uniform sampler2D uTex;
out vec4 fragColor;
void main() {
    fragColor = texture(uTex, vUv);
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

    g_buzzDpp = DppParser::ParseIndexedMesh(base + "/DATAS/BUZZST.DPP", 6000);
    g_advenDpp = DppParser::ParseIndexedMesh(base + "/WORLD/ADVEN1.DPP", 8000);

    env->ReleaseStringUTFChars(usrdirPath, path);

    std::string status =
        "BUZZST " + g_buzzDpp.dirSignature + " | Idx: " + std::to_string(g_buzzDpp.indices.size()) +
        "\nADVEN1 " + g_advenDpp.dirSignature + " | Idx: " + std::to_string(g_advenDpp.indices.size()) +
        "\n[BOOT SCREEN] Sentuh layar mana saja untuk mulai masuk ke dunia 3D!";
    return env->NewStringUTF(status.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_uploadIconTexture(
        JNIEnv* env, jobject, jintArray pixels, jint w, jint h) {
    if (w <= 0 || h <= 0) return;
    jint* ptr = env->GetIntArrayElements(pixels, nullptr);
    if (g_iconTex == 0) glGenTextures(1, &g_iconTex);
    glBindTexture(GL_TEXTURE_2D, g_iconTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, ptr);
    env->ReleaseIntArrayElements(pixels, ptr, JNI_ABORT);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_onTouchInput(
        JNIEnv* env, jobject, jfloat x, jfloat y, jboolean down) {
    g_isTouching = down;
    if (down && g_inBootMenu) {
        g_inBootMenu = false; // Keluar dari layar booting menuju gameplay 3D
    }
    if (down && g_screenW > 0 && g_screenH > 0) {
        g_touchX = x / static_cast<float>(g_screenW);
        g_touchY = y / static_cast<float>(g_screenH);
    } else {
        g_touchX = -1.0f;
        g_touchY = -1.0f;
        g_activeButton = "NONE";
    }
    std::string info = g_inBootMenu ? "BOOT MENU (Sentuh layar untuk START)"
                                    : (g_activeButton + " | Mode: " + (g_showWorld ? "WORLD (ADVEN1)" : "HERO (BUZZST)"));
    return env->NewStringUTF(info.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_onSurfaceCreated(JNIEnv*, jobject) {
    glClearColor(0.08f, 0.16f, 0.30f, 1.0f);
    glEnable(GL_DEPTH_TEST);

    g_prog = glCreateProgram();
    glAttachShader(g_prog, CompileShader(GL_VERTEX_SHADER, kVertShader));
    glAttachShader(g_prog, CompileShader(GL_FRAGMENT_SHADER, kFragShader));
    glLinkProgram(g_prog);
    glGenBuffers(1, &g_vbo);
    glGenBuffers(1, &g_ebo);

    g_uiProg = glCreateProgram();
    glAttachShader(g_uiProg, CompileShader(GL_VERTEX_SHADER, kUiVert));
    glAttachShader(g_uiProg, CompileShader(GL_FRAGMENT_SHADER, kUiFrag));
    glLinkProgram(g_uiProg);
    glGenBuffers(1, &g_uiVbo);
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

    // Mode 1: Layar Booting Judul Asli (menampilkan ICON0.PNG di tengah layar)
    if (g_inBootMenu) {
        if (g_uiProg != 0 && g_iconTex != 0) {
            glDisable(GL_DEPTH_TEST);
            glUseProgram(g_uiProg);
            glBindTexture(GL_TEXTURE_2D, g_iconTex);
            float quad[] = {
                -0.45f, -0.35f, 0.0f, 1.0f,
                 0.45f, -0.35f, 1.0f, 1.0f,
                -0.45f,  0.35f, 0.0f, 0.0f,
                 0.45f,  0.35f, 1.0f, 0.0f
            };
            glBindBuffer(GL_ARRAY_BUFFER, g_uiVbo);
            glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_DYNAMIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            glEnable(GL_DEPTH_TEST);
        }
        return;
    }

    // Mode 2: Dunia 3D & Kontrol Karakter
    g_playerY += g_velY;
    if (g_playerY > 0.0f) g_velY -= 0.008f;
    else { g_playerY = 0.0f; g_velY = 0.0f; }

    const DppHeaderInfo& activePkg = g_showWorld ? g_advenDpp : g_buzzDpp;

    if (g_prog != 0 && !activePkg.vertices.empty() && !activePkg.indices.empty()) {
        glUseProgram(g_prog);
        float aspect = (g_screenH > 0) ? static_cast<float>(g_screenW) / g_screenH : 1.77f;
        glUniform1f(glGetUniformLocation(g_prog, "uYaw"), g_yaw);
        glUniform1f(glGetUniformLocation(g_prog, "uAspect"), aspect);
        glUniform3f(glGetUniformLocation(g_prog, "uCamOffset"), g_playerX, -0.25f - g_playerY, g_playerZ);
        glUniform3f(glGetUniformLocation(g_prog, "uBaseColor"),
                    g_showWorld ? 0.86f : 0.42f,
                    g_showWorld ? 0.72f : 0.92f,
                    g_showWorld ? 0.46f : 0.36f);

        glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
        glBufferData(GL_ARRAY_BUFFER, activePkg.vertices.size() * sizeof(float), activePkg.vertices.data(), GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, activePkg.indices.size() * sizeof(uint16_t), activePkg.indices.data(), GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(activePkg.indices.size()), GL_UNSIGNED_SHORT, nullptr);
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
                if (w.name == "LeftStick") {
                    float relX = (g_touchX - (w.x + w.w * 0.5f)) / (w.w * 0.5f);
                    float relY = (g_touchY - (w.y + w.h * 0.5f)) / (w.h * 0.5f);
                    g_playerX -= relX * 0.05f;
                    g_playerZ = std::max(0.4f, g_playerZ + relY * 0.05f);
                } else if (w.name == "RightStick") {
                    float relX = (g_touchX - (w.x + w.w * 0.5f)) / (w.w * 0.5f);
                    g_yaw += relX * 0.05f;
                } else if (w.name == "Jump" && g_playerY == 0.0f) {
                    g_velY = 0.12f;
                } else if (w.name == "Action") {
                    g_showWorld = !g_showWorld;
                    g_isTouching = false;
                }
            }

            int px = static_cast<int>(w.x * g_screenW);
            int py = static_cast<int>((1.0f - (w.y + w.h)) * g_screenH);
            int pw = static_cast<int>(w.w * g_screenW);
            int ph = static_cast<int>(w.h * g_screenH);

            glScissor(px, py, pw, ph);
            if (hit) glClearColor(0.15f, 0.90f, 0.35f, 1.0f);
            else if (dlg.name == "Dialog_VirtualPad") glClearColor(0.20f, 0.65f, 0.95f, 1.0f);
            else glClearColor(0.95f, 0.75f, 0.15f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.14f, 0.26f, 0.44f, 1.0f);
}
