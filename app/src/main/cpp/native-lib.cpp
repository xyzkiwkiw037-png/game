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

// State Gameplay & Kolisi Lantai
static float g_camYaw = 0.0f;
static float g_heroX = 0.0f;
static float g_heroY = -0.35f;
static float g_heroZ = 0.0f;
static float g_velY = 0.0f;
static bool g_grounded = true;
static int g_starScore = 0;
static int g_laserTimer = 0;

static float g_starX = 1.1f;
static float g_starZ = 1.3f;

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
    vec3 p = vec3(world.x * c - world.z * s, world.y - 0.35, world.x * s + world.z * c);
    p.z += 3.4;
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
    float light = clamp(abs(dot(normal, normalize(vec3(0.3, 0.9, -0.4)))), 0.38, 1.0);
    vec3 texCol = texture(uTex, vUv).rgb;
    vec3 mixed = mix(uBaseColor, texCol, 0.45);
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

// Gambar kotak tombol tipis (outline) agar tidak menutupi pandangan 3D
static void DrawOutlineBox(int px, int py, int pw, int ph, float r, float g, float b) {
    int t = 4; // ketebalan garis 4 piksel
    glClearColor(r, g, b, 1.0f);
    glScissor(px, py + ph - t, pw, t); glClear(GL_COLOR_BUFFER_BIT); // atas
    glScissor(px, py, pw, t);          glClear(GL_COLOR_BUFFER_BIT); // bawah
    glScissor(px, py, t, ph);          glClear(GL_COLOR_BUFFER_BIT); // kiri
    glScissor(px + pw - t, py, t, ph); glClear(GL_COLOR_BUFFER_BIT); // kanan
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_startEngine(
        JNIEnv* env, jobject, jstring usrdirPath) {
    const char* path = env->GetStringUTFChars(usrdirPath, nullptr);
    std::string base(path);

    TscInterpreter engine(base);
    engine.ExecuteFile("Init.tsc");
    g_hud.LoadFromTsc(base + "/ResGame.tsc");

    g_advenDpp = DppParser::ParseFullPackage(base + "/WORLD/ADVEN1.DPP", 12000, 5.5f);
    g_buzzDpp = DppParser::ParseFullPackage(base + "/DATAS/BUZZST.DPP", 6000, 0.55f);

    env->ReleaseStringUTFChars(usrdirPath, path);

    std::string status =
        "TOY STORY 3 NATIVE | Level: ADVEN1 (Y-Up Floor Collision) | Karakter: BUZZST" +
        std::string("\nSkor Bintang: 0 | Gunakan Stick Kiri (Jalan), Stick Kanan (Kamera), Jump, Laser");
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
    std::string info = "Aksi: " + g_activeButton + " | Skor Bintang: " + std::to_string(g_starScore) +
                       " | Tinggi Lantai: " + std::to_string(static_cast<int>(g_heroY * 100)) + "cm";
    return env->NewStringUTF(info.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_onSurfaceCreated(JNIEnv*, jobject) {
    glClearColor(0.24f, 0.52f, 0.85f, 1.0f); // Langit biru cerah Toy Story (Andy's Room wallpaper)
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

    // Deteksi kolisi ketinggian lantai dari arena ADVEN1.DPP
    float floorY = DppParser::SampleFloorHeight(g_advenDpp, g_heroX, g_heroZ, -0.45f) + 0.45f;
    g_heroY += g_velY;
    if (g_heroY > floorY) {
        g_velY -= 0.011f;
        g_grounded = false;
    } else {
        g_heroY = floorY;
        g_velY = 0.0f;
        g_grounded = true;
    }

    if (g_laserTimer > 0) g_laserTimer--;

    // Koleksi Bintang Emas
    float distStar = std::hypot(g_heroX - g_starX, g_heroZ - g_starZ);
    if (distStar < 0.85f || (g_laserTimer > 0 && distStar < 2.4f)) {
        g_starScore += 10;
        g_starX = std::sin(static_cast<float>(g_starScore)) * 2.6f;
        g_starZ = std::cos(static_cast<float>(g_starScore)) * 2.6f;
    }

    if (g_prog != 0) {
        glUseProgram(g_prog);
        float aspect = (g_screenH > 0) ? static_cast<float>(g_screenW) / g_screenH : 1.77f;
        glUniform1f(glGetUniformLocation(g_prog, "uYaw"), g_camYaw);
        glUniform1f(glGetUniformLocation(g_prog, "uAspect"), aspect);
        glUniform3f(glGetUniformLocation(g_prog, "uCamPos"), g_heroX, g_heroY + 0.45f, g_heroZ);

        // 1. Lantai & Ruangan ADVEN1.DPP (sekarang orientasi Y-Up di bawah kaki Buzz)
        DrawMesh(g_advenDpp, g_advenTex, 0.0f, 0.0f, 0.0f, 0.88f, 0.74f, 0.50f);

        // 2. Karakter Buzz Lightyear (BUZZST.DPP) berdiri menapak di atas lantai
        float rHero = (g_laserTimer > 0) ? 1.0f : 0.42f;
        DrawMesh(g_buzzDpp, g_buzzTex, g_heroX, g_heroY, g_heroZ, rHero, 0.96f, 0.40f);

        // 3. Target Bintang Emas di atas permukaan lantai
        float starFloor = DppParser::SampleFloorHeight(g_advenDpp, g_starX, g_starZ, -0.45f) + 0.55f;
        DrawMesh(g_buzzDpp, g_buzzTex, g_starX, starFloor, g_starZ, 1.0f, 0.88f, 0.12f);
    }

    // Render VirtualPad sebagai bingkai tipis transparan agar pemandangan 3D penuh & jelas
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
                    float moveSpeed = 0.065f;
                    g_heroX += (relX * std::cos(g_camYaw) + relY * std::sin(g_camYaw)) * moveSpeed;
                    g_heroZ += (-relY * std::cos(g_camYaw) + relX * std::sin(g_camYaw)) * moveSpeed;
                } else if (w.name == "RightStick") {
                    float relX = (g_touchX - (w.x + w.w * 0.5f)) / (w.w * 0.5f);
                    g_camYaw += relX * 0.05f;
                } else if (w.name == "Jump" && g_grounded) {
                    g_velY = 0.16f;
                    g_grounded = false;
                } else if (w.name == "Laser" || w.name == "Action") {
                    g_laserTimer = 14;
                }
            }

            int px = static_cast<int>(w.x * g_screenW);
            int py = static_cast<int>((1.0f - (w.y + w.h)) * g_screenH);
            int pw = static_cast<int>(w.w * g_screenW);
            int ph = static_cast<int>(w.h * g_screenH);

            if (dlg.name == "Dialog_VirtualPad") {
                if (hit) DrawOutlineBox(px, py, pw, ph, 0.20f, 1.0f, 0.45f);
                else     DrawOutlineBox(px, py, pw, ph, 0.65f, 0.90f, 1.0f);
            } else {
                glScissor(px, py, pw, ph);
                glClearColor(0.98f, 0.80f, 0.15f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT);
            }
        }
    }
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.24f, 0.52f, 0.85f, 1.0f);
}
