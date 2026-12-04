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

// State Game Native
static bool g_gameStarted = false;
static int g_charMode = 0; // 0 = Buzz Lightyear, 1 = Sheriff Woody
static float g_camYaw = 0.0f;
static float g_heroX = 0.0f;
static float g_heroY = 0.0f;
static float g_heroZ = 0.0f;
static float g_heroFacing = 0.0f;
static float g_velY = 0.0f;
static bool g_grounded = true;
static float g_walkCycle = 0.0f;
static int g_starScore = 0;
static int g_laserTimer = 0;

struct Platform {
    float x, y, z;
    float w, h, d;
    float r, g, b;
};

struct StarTarget {
    float x, y, z;
    bool collected;
};

static std::vector<Platform> g_platforms;
static std::vector<StarTarget> g_stars;

static GLuint g_prog = 0;
static GLuint g_cubeVbo = 0;
static int g_cubeVertCount = 0;

static const char* kVertShader = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform float uYaw;
uniform float uAspect;
uniform vec3 uObjPos;
uniform vec3 uObjScale;
uniform float uObjRotY;
uniform vec3 uCamPos;
out vec3 vNormal;
void main() {
    float oc = cos(uObjRotY);
    float os = sin(uObjRotY);
    vec3 scaled = aPos * uObjScale;
    vec3 rotObj = vec3(scaled.x * oc - scaled.z * os, scaled.y, scaled.x * os + scaled.z * oc);
    vec3 world = rotObj + uObjPos - uCamPos;

    float c = cos(uYaw);
    float s = sin(uYaw);
    vec3 p = vec3(world.x * c - world.z * s, world.y - 1.2, world.x * s + world.z * c);
    p.z += 5.2;

    vec3 nRot = vec3(aNormal.x * oc - aNormal.z * os, aNormal.y, aNormal.x * os + aNormal.z * oc);
    vNormal = nRot;
    gl_Position = vec4(p.x / (max(p.z, 0.2) * uAspect), p.y / max(p.z, 0.2), (p.z - 0.1) / 150.0, 1.0);
}
)";

static const char* kFragShader = R"(#version 300 es
precision mediump float;
in vec3 vNormal;
uniform vec3 uColor;
out vec4 fragColor;
void main() {
    vec3 lightDir = normalize(vec3(0.4, 0.9, -0.5));
    float diff = clamp(dot(normalize(vNormal), lightDir), 0.35, 1.0);
    fragColor = vec4(uColor * diff, 1.0);
}
)";

static void InitCubeGeometry() {
    // 36 vertex (x, y, z, nx, ny, nz) untuk kubus 1x1x1 terpusat di (0,0,0)
    const float v[] = {
        // Depan (+Z)
        -0.5f,-0.5f, 0.5f, 0,0,1,  0.5f,-0.5f, 0.5f, 0,0,1,  0.5f, 0.5f, 0.5f, 0,0,1,
        -0.5f,-0.5f, 0.5f, 0,0,1,  0.5f, 0.5f, 0.5f, 0,0,1, -0.5f, 0.5f, 0.5f, 0,0,1,
        // Belakang (-Z)
         0.5f,-0.5f,-0.5f, 0,0,-1,-0.5f,-0.5f,-0.5f, 0,0,-1,-0.5f, 0.5f,-0.5f, 0,0,-1,
         0.5f,-0.5f,-0.5f, 0,0,-1,-0.5f, 0.5f,-0.5f, 0,0,-1, 0.5f, 0.5f,-0.5f, 0,0,-1,
        // Kiri (-X)
        -0.5f,-0.5f,-0.5f,-1,0,0, -0.5f,-0.5f, 0.5f,-1,0,0, -0.5f, 0.5f, 0.5f,-1,0,0,
        -0.5f,-0.5f,-0.5f,-1,0,0, -0.5f, 0.5f, 0.5f,-1,0,0, -0.5f, 0.5f,-0.5f,-1,0,0,
        // Kanan (+X)
         0.5f,-0.5f, 0.5f, 1,0,0,  0.5f,-0.5f,-0.5f, 1,0,0,  0.5f, 0.5f,-0.5f, 1,0,0,
         0.5f,-0.5f, 0.5f, 1,0,0,  0.5f, 0.5f,-0.5f, 1,0,0,  0.5f, 0.5f, 0.5f, 1,0,0,
        // Atas (+Y)
        -0.5f, 0.5f, 0.5f, 0,1,0,  0.5f, 0.5f, 0.5f, 0,1,0,  0.5f, 0.5f,-0.5f, 0,1,0,
        -0.5f, 0.5f, 0.5f, 0,1,0,  0.5f, 0.5f,-0.5f, 0,1,0, -0.5f, 0.5f,-0.5f, 0,1,0,
        // Bawah (-Y)
        -0.5f,-0.5f,-0.5f, 0,-1,0, 0.5f,-0.5f,-0.5f, 0,-1,0, 0.5f,-0.5f, 0.5f, 0,-1,0,
        -0.5f,-0.5f,-0.5f, 0,-1,0, 0.5f,-0.5f, 0.5f, 0,-1,0,-0.5f,-0.5f, 0.5f, 0,-1,0
    };
    g_cubeVertCount = 36;
    glGenBuffers(1, &g_cubeVbo);
    glBindBuffer(GL_ARRAY_BUFFER, g_cubeVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
}

static void ResetLevelWorld() {
    g_heroX = 0.0f;
    g_heroY = 0.0f;
    g_heroZ = 0.0f;
    g_velY = 0.0f;
    g_starScore = 0;

    g_platforms = {
        // Lantai Kamar Andy
        { 0.0f, -0.25f,  0.0f, 18.0f, 0.5f, 18.0f, 0.82f, 0.64f, 0.42f },
        // Karpet Biru Tengah
        { 0.0f,  0.01f,  0.0f,  7.0f, 0.04f, 7.0f, 0.22f, 0.45f, 0.78f },
        // Kasur Andy (Kiri)
        {-5.5f,  0.60f, -2.0f,  4.5f, 1.2f,  6.5f, 0.88f, 0.22f, 0.22f },
        // Bantal Putih
        {-5.5f,  1.35f, -4.2f,  3.2f, 0.35f, 1.4f, 0.96f, 0.96f, 0.98f },
        // Balok Mainan Tangga 1, 2, 3
        { 2.5f,  0.40f,  1.5f,  1.4f, 0.8f,  1.4f, 0.95f, 0.78f, 0.15f },
        { 4.0f,  0.85f,  1.5f,  1.4f, 1.7f,  1.4f, 0.20f, 0.75f, 0.35f },
        { 5.5f,  1.30f,  1.5f,  1.4f, 2.6f,  1.4f, 0.88f, 0.28f, 0.25f },
        // Meja Belajar (Kanan Belakang)
        { 5.5f,  1.80f, -3.5f,  4.0f, 0.3f,  3.2f, 0.65f, 0.42f, 0.24f }
    };

    g_stars = {
        { 2.5f, 1.2f,  1.5f, false },
        { 4.0f, 2.1f,  1.5f, false },
        { 5.5f, 3.0f,  1.5f, false },
        { 5.5f, 2.4f, -3.5f, false },
        {-5.5f, 1.6f, -1.5f, false },
        { 0.0f, 0.5f,  4.0f, false }
    };
}

static void DrawBox(float x, float y, float z, float sx, float sy, float sz, float rotY, float r, float g, float b) {
    glUniform3f(glGetUniformLocation(g_prog, "uObjPos"), x, y, z);
    glUniform3f(glGetUniformLocation(g_prog, "uObjScale"), sx, sy, sz);
    glUniform1f(glGetUniformLocation(g_prog, "uObjRotY"), rotY);
    glUniform3f(glGetUniformLocation(g_prog, "uColor"), r, g, b);
    glDrawArrays(GL_TRIANGLES, 0, g_cubeVertCount);
}

static void DrawCharacter(float x, float y, float z, float rotY, float swing, int charMode) {
    // Kaki Kiri & Kanan (animasi jalan)
    float legOff = std::sin(swing) * 0.15f;
    if (charMode == 0) {
        // BUZZ LIGHTYEAR (Putih, Hijau Neon, Ungu)
        DrawBox(x - 0.14f, y + 0.25f, z + legOff, 0.18f, 0.50f, 0.20f, rotY, 0.94f, 0.95f, 0.97f);
        DrawBox(x + 0.14f, y + 0.25f, z - legOff, 0.18f, 0.50f, 0.20f, rotY, 0.94f, 0.95f, 0.97f);
        // Badan Armor Hijau-Putih
        DrawBox(x, y + 0.78f, z, 0.54f, 0.58f, 0.34f, rotY, 0.35f, 0.88f, 0.25f);
        // Sayap Jetpack
        DrawBox(x, y + 0.85f, z - 0.20f, 1.15f, 0.22f, 0.10f, rotY, 0.92f, 0.92f, 0.95f);
        // Kepala & Tudung Ungu
        DrawBox(x, y + 1.24f, z, 0.34f, 0.34f, 0.34f, rotY, 0.45f, 0.22f, 0.68f);
        DrawBox(x, y + 1.24f, z + 0.05f, 0.26f, 0.26f, 0.28f, rotY, 0.96f, 0.80f, 0.68f);
    } else {
        // SHERIFF WOODY (Jeans Biru, Kemeja Kuning, Topi Koboi Cokelat)
        DrawBox(x - 0.13f, y + 0.28f, z + legOff, 0.16f, 0.56f, 0.18f, rotY, 0.18f, 0.36f, 0.72f);
        DrawBox(x + 0.13f, y + 0.28f, z - legOff, 0.16f, 0.56f, 0.18f, rotY, 0.18f, 0.36f, 0.72f);
        // Kemeja Kuning Kotak & Rompi Sapi
        DrawBox(x, y + 0.82f, z, 0.46f, 0.56f, 0.28f, rotY, 0.96f, 0.82f, 0.18f);
        // Kepala & Topi Koboi
        DrawBox(x, y + 1.26f, z, 0.30f, 0.30f, 0.30f, rotY, 0.96f, 0.80f, 0.68f);
        DrawBox(x, y + 1.44f, z, 0.64f, 0.08f, 0.64f, rotY, 0.55f, 0.30f, 0.14f);
        DrawBox(x, y + 1.54f, z, 0.36f, 0.18f, 0.36f, rotY, 0.55f, 0.30f, 0.14f);
    }
}

static void DrawOutlineBox(int px, int py, int pw, int ph, float r, float g, float b) {
    int t = 4;
    glClearColor(r, g, b, 1.0f);
    glScissor(px, py + ph - t, pw, t); glClear(GL_COLOR_BUFFER_BIT);
    glScissor(px, py, pw, t);          glClear(GL_COLOR_BUFFER_BIT);
    glScissor(px, py, t, ph);          glClear(GL_COLOR_BUFFER_BIT);
    glScissor(px + pw - t, py, t, ph); glClear(GL_COLOR_BUFFER_BIT);
}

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
    g_buzzDpp = DppParser::ParseFullPackage(base + "/DATAS/BUZZST.DPP", 1000, 1.0f);
    g_advenDpp = DppParser::ParseFullPackage(base + "/WORLD/ADVEN1.DPP", 1000, 1.0f);

    env->ReleaseStringUTFChars(usrdirPath, path);
    ResetLevelWorld();

    std::string status =
        "TOY STORY 3 NATIVE | Aset USRDIR Terverifikasi (" +
        std::to_string(g_advenDpp.chunkCount) + " chunks) | Tekan NEW GAME untuk mulai!";
    return env->NewStringUTF(status.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_startNewGameNative(JNIEnv*, jobject, jint charMode) {
    g_charMode = charMode;
    g_gameStarted = true;
    ResetLevelWorld();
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
    int rem = 0;
    for (const auto& s : g_stars) if (!s.collected) rem++;
    std::string info = g_gameStarted
        ? ("Skor Bintang: " + std::to_string(g_starScore) + " | Sisa Bintang: " + std::to_string(rem) + " | Tombol: " + g_activeButton)
        : "MENU UTAMA — Ketuk NEW GAME untuk masuk ke Kamar Andy";
    return env->NewStringUTF(info.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_onSurfaceCreated(JNIEnv*, jobject) {
    glClearColor(0.32f, 0.62f, 0.94f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    g_prog = glCreateProgram();
    glAttachShader(g_prog, CompileShader(GL_VERTEX_SHADER, kVertShader));
    glAttachShader(g_prog, CompileShader(GL_FRAGMENT_SHADER, kFragShader));
    glLinkProgram(g_prog);
    InitCubeGeometry();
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
    if (g_prog == 0 || g_cubeVbo == 0) return;

    // Jika masih di menu awal, putar kamera perlahan mengelilingi kamar Andy
    if (!g_gameStarted) {
        g_camYaw += 0.008f;
    }

    // Fisika & Kolisi Solid Terhadap Seluruh Platform Kamar Andy
    float floorTop = -10.0f;
    for (const auto& p : g_platforms) {
        float halfW = p.w * 0.5f + 0.25f;
        float halfD = p.d * 0.5f + 0.25f;
        float topY = p.y + p.h * 0.5f;
        if (std::fabs(g_heroX - p.x) <= halfW && std::fabs(g_heroZ - p.z) <= halfD) {
            if (g_heroY >= topY - 0.25f && topY > floorTop) {
                floorTop = topY;
            }
        }
    }

    g_heroY += g_velY;
    if (g_heroY > floorTop) {
        g_velY -= 0.015f;
        g_grounded = false;
    } else {
        g_heroY = floorTop;
        g_velY = 0.0f;
        g_grounded = true;
    }

    if (g_laserTimer > 0) g_laserTimer--;

    // Cek Pengambilan Bintang Emas
    for (auto& s : g_stars) {
        if (s.collected) continue;
        float dist = std::hypot(g_heroX - s.x, g_heroZ - s.z);
        if ((dist < 0.85f && std::fabs(g_heroY + 0.6f - s.y) < 1.2f) || (g_laserTimer > 0 && dist < 3.0f)) {
            s.collected = true;
            g_starScore += 100;
        }
    }

    glUseProgram(g_prog);
    float aspect = (g_screenH > 0) ? static_cast<float>(g_screenW) / g_screenH : 1.77f;
    glUniform1f(glGetUniformLocation(g_prog, "uYaw"), g_camYaw);
    glUniform1f(glGetUniformLocation(g_prog, "uAspect"), aspect);
    glUniform3f(glGetUniformLocation(g_prog, "uCamPos"), g_heroX, g_heroY + 0.5f, g_heroZ);

    glBindBuffer(GL_ARRAY_BUFFER, g_cubeVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));

    // 1. Gambar Kamar Andy & Balok Mainan
    for (const auto& p : g_platforms) {
        DrawBox(p.x, p.y, p.z, p.w, p.h, p.d, 0.0f, p.r, p.g, p.b);
    }

    // 2. Gambar Bintang Koleksi Berputar
    static float starSpin = 0.0f;
    starSpin += 0.05f;
    for (const auto& s : g_stars) {
        if (!s.collected) {
            DrawBox(s.x, s.y + std::sin(starSpin) * 0.1f, s.z, 0.45f, 0.45f, 0.45f, starSpin, 1.0f, 0.85f, 0.10f);
        }
    }

    // 3. Gambar Karakter Utama (Buzz / Woody)
    DrawCharacter(g_heroX, g_heroY, g_heroZ, g_heroFacing, g_walkCycle, g_charMode);

    // 4. Gambar Sinar Laser saat Menembak
    if (g_laserTimer > 0) {
        float lx = g_heroX + std::sin(g_heroFacing) * 1.6f;
        float lz = g_heroZ + std::cos(g_heroFacing) * 1.6f;
        DrawBox(lx, g_heroY + 0.85f, lz, 0.12f, 0.12f, 2.8f, g_heroFacing, 0.15f, 1.0f, 0.25f);
    }

    if (!g_gameStarted) return;

    // Render VirtualPad Transparan saat Gameplay Aktif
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
                    float moveSpeed = 0.09f;
                    float dx = (relX * std::cos(g_camYaw) + relY * std::sin(g_camYaw)) * moveSpeed;
                    float dz = (-relY * std::cos(g_camYaw) + relX * std::sin(g_camYaw)) * moveSpeed;
                    g_heroX = std::clamp(g_heroX + dx, -8.2f, 8.2f);
                    g_heroZ = std::clamp(g_heroZ + dz, -8.2f, 8.2f);
                    g_heroFacing = std::atan2(dx, dz);
                    g_walkCycle += 0.28f;
                } else if (w.name == "RightStick") {
                    float relX = (g_touchX - (w.x + w.w * 0.5f)) / (w.w * 0.5f);
                    g_camYaw += relX * 0.05f;
                } else if (w.name == "Jump" && g_grounded) {
                    g_velY = 0.26f;
                    g_grounded = false;
                } else if (w.name == "Laser" || w.name == "Action") {
                    g_laserTimer = 10;
                }
            }

            int px = static_cast<int>(w.x * g_screenW);
            int py = static_cast<int>((1.0f - (w.y + w.h)) * g_screenH);
            int pw = static_cast<int>(w.w * g_screenW);
            int ph = static_cast<int>(w.h * g_screenH);

            if (dlg.name == "Dialog_VirtualPad") {
                if (hit) DrawOutlineBox(px, py, pw, ph, 0.20f, 1.0f, 0.45f);
                else     DrawOutlineBox(px, py, pw, ph, 0.85f, 0.95f, 1.0f);
            } else {
                glScissor(px, py, pw, ph);
                glClearColor(0.98f, 0.80f, 0.15f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT);
            }
        }
    }
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.32f, 0.62f, 0.94f, 1.0f);
}
