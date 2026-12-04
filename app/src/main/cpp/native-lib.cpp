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

// State Gameplay (Posisi Karakter & Dunia)
static float g_camYaw = 0.0f;
static float g_heroX = 0.0f;
static float g_heroY = 0.0f;
static float g_heroZ = 0.0f;
static float g_velY = 0.0f;
static int g_starScore = 0;
static int g_laserTimer = 0;

// Target Bintang Koleksi di Arena
static float g_starX = 1.2f;
static float g_starZ = 1.5f;

static GLuint g_prog = 0;
static GLuint g_vbo = 0;
static GLuint g_ebo = 0;
static GLuint g_advenTex = 0;
static GLuint g_buzzTex = 0;

static const char* kVertShader = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUv;
uniform float uYaw;
uniform float uAspect;
uniform vec3 uObjPos;
uniform vec3 uCamPos;
out vec3 vWorldPos;
out vec2 vUv;
void main() {
    vec3 world = aPos + uObjPos - uCamPos;
    float c = cos(uYaw);
    float s = sin(uYaw);
    vec3 p = vec3(world.x * c - world.z * s, world.y, world.x * s + world.z * c);
    p.z += 3.2;
    vWorldPos = p;
    vUv = aUv;
    gl_Position = vec4(p.x / (max(p.z, 0.15) * uAspect), p.y / max(p.z, 0.15), (p.z - 0.1) / 120.0, 1.0);
}
)";

static const char* kFragShader = R"(#version 300 es
precision mediump float;
in vec3 vWorldPos;
in vec2 vUv;
uniform sampler2D uTex;
uniform vec3 uBaseColor;
out vec4 fragColor;
void main() {
    vec3 dx = dFdx(vWorldPos);
    vec3 dy = dFdy(vWorldPos);
    vec3 normal = normalize(cross(dx, dy));
    float light = clamp(abs(dot(normal, normalize(vec3(0.3, 0.9, -0.4)))), 0.35, 1.0);
    vec3 texCol = texture(uTex, vUv).rgb;
    vec3 mixed = mix(uBaseColor, texCol, 0.50);
    fragColor = vec4(mixed * light, 1.0);
}
)";

static GLuint CompileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    return s;
}

static GLuint CreateTextureFromRgba(const std::vector<uint32_t>& rgba, int w, int h) {
    if (rgba.empty() || w <= 0 || h <= 0) return 0;
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    return tex;
}

static void DrawMesh(const DppHeaderInfo& pkg, GLuint tex, float ox, float oy, float oz, float r, float g, float b) {
    if (pkg.vertices.empty() || pkg.indices.empty()) return;
    glUniform3f(glGetUniformLocation(g_prog, "uObjPos"), ox, oy, oz);
    glUniform3f(glGetUniformLocation(g_prog, "uBaseColor"), r, g, b);

    if (tex != 0) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
    }

    glBindBuffer(GL_ARRAY_BUFFER, g_vbo);
    glBufferData(GL_ARRAY_BUFFER, pkg.vertices.size() * sizeof(float), pkg.vertices.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, pkg.indices.size() * sizeof(uint16_t), pkg.indices.data(), GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));

    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(pkg.indices.size()), GL_UNSIGNED_SHORT, nullptr);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_startEngine(
        JNIEnv* env, jobject, jstring usrdirPath) {
    const char* path = env->GetStringUTFChars(usrdirPath, nullptr);
    std::string base(path);

    TscInterpreter engine(base);
    engine.ExecuteFile("Init.tsc");
    g_hud.LoadFromTsc(base + "/ResGame.tsc");

    // Skala arena ADVEN1 = radius 5.5 unit, skala karakter BUZZST = radius 0.65 unit
    g_advenDpp = DppParser::ParseFullPackage(base + "/WORLD/ADVEN1.DPP", 12000, 5.5f);
    g_buzzDpp = DppParser::ParseFullPackage(base + "/DATAS/BUZZST.DPP", 6000, 0.65f);

    env->ReleaseStringUTFChars(usrdirPath, path);

    std::string status =
        "WORLD: ADVEN1 (" + std::to_string(g_advenDpp.indices.size() / 3) + " tris) + HERO: BUZZST (" +
        std::to_string(g_buzzDpp.indices.size() / 3) + " tris)" +
        "\nMisi: Gerakkan Buzz (LeftStick) ke target Bintang Emas atau tembak (Laser/Action)!";
    return env->NewStringUTF(status.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_uploadIconTexture(JNIEnv*, jobject, jintArray, jint, jint) {}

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
    std::string info = "Tombol: " + g_activeButton + " | Skor Bintang: " + std::to_string(g_starScore) +
                       " | Posisi Buzz: (" + std::to_string(static_cast<int>(g_heroX * 10)) + "," +
                       std::to_string(static_cast<int>(g_heroZ * 10)) + ")";
    return env->NewStringUTF(info.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_onSurfaceCreated(JNIEnv*, jobject) {
    glClearColor(0.14f, 0.28f, 0.48f, 1.0f);
    glEnable(GL_DEPTH_TEST);

    g_prog = glCreateProgram();
    glAttachShader(g_prog, CompileShader(GL_VERTEX_SHADER, kVertShader));
    glAttachShader(g_prog, CompileShader(GL_FRAGMENT_SHADER, kFragShader));
    glLinkProgram(g_prog);
    glGenBuffers(1, &g_vbo);
    glGenBuffers(1, &g_ebo);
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

    if (g_advenTex == 0 && !g_advenDpp.textureRgba.empty()) {
        g_advenTex = CreateTextureFromRgba(g_advenDpp.textureRgba, g_advenDpp.texW, g_advenDpp.texH);
    }
    if (g_buzzTex == 0 && !g_buzzDpp.textureRgba.empty()) {
        g_buzzTex = CreateTextureFromRgba(g_buzzDpp.textureRgba, g_buzzDpp.texW, g_buzzDpp.texH);
    }

    // Fisika gravitasi lompat Buzz
    g_heroY += g_velY;
    if (g_heroY > 0.0f) g_velY -= 0.01f;
    else { g_heroY = 0.0f; g_velY = 0.0f; }

    if (g_laserTimer > 0) g_laserTimer--;

    // Cek jarak Buzz dengan Bintang Koleksi
    float distStar = std::hypot(g_heroX - g_starX, g_heroZ - g_starZ);
    if (distStar < 0.85f || (g_laserTimer > 0 && distStar < 2.2f)) {
        g_starScore += 10;
        g_starX = std::sin(static_cast<float>(g_starScore)) * 2.5f;
        g_starZ = std::cos(static_cast<float>(g_starScore)) * 2.5f;
    }

    if (g_prog != 0) {
        glUseProgram(g_prog);
        float aspect = (g_screenH > 0) ? static_cast<float>(g_screenW) / g_screenH : 1.77f;
        glUniform1f(glGetUniformLocation(g_prog, "uYaw"), g_camYaw);
        glUniform1f(glGetUniformLocation(g_prog, "uAspect"), aspect);
        // Kamera orang ketiga mengikuti posisi Buzz
        glUniform3f(glGetUniformLocation(g_prog, "uCamPos"), g_heroX, 0.35f + g_heroY * 0.4f, g_heroZ);

        // 1. Render Arena Level (ADVEN1.DPP)
        DrawMesh(g_advenDpp, g_advenTex, 0.0f, -0.5f, 0.0f, 0.85f, 0.72f, 0.48f);

        // 2. Render Karakter Buzz (BUZZST.DPP) di posisi pemain
        float rHero = (g_laserTimer > 0) ? 1.0f : 0.40f;
        DrawMesh(g_buzzDpp, g_buzzTex, g_heroX, g_heroY, g_heroZ, rHero, 0.95f, 0.38f);

        // 3. Render Target Bintang di dalam arena
        DrawMesh(g_buzzDpp, g_buzzTex, g_starX, 0.15f, g_starZ, 1.0f, 0.85f, 0.10f);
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
                    float moveSpeed = 0.06f;
                    g_heroX += (relX * std::cos(g_camYaw) + relY * std::sin(g_camYaw)) * moveSpeed;
                    g_heroZ += (-relY * std::cos(g_camYaw) + relX * std::sin(g_camYaw)) * moveSpeed;
                } else if (w.name == "RightStick") {
                    float relX = (g_touchX - (w.x + w.w * 0.5f)) / (w.w * 0.5f);
                    g_camYaw += relX * 0.05f;
                } else if (w.name == "Jump" && g_heroY == 0.0f) {
                    g_velY = 0.14f;
                } else if (w.name == "Laser" || w.name == "Action") {
                    g_laserTimer = 12;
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
    glClearColor(0.14f, 0.28f, 0.48f, 1.0f);
}
