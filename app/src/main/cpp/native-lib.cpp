#include <jni.h>
#include <string>
#include <vector>
#include <dirent.h>
#include <GLES3/gl3.h>
#include "TscInterpreter.h"
#include "HudSystem.h"

static HudSystem g_hud;
static int g_screenW = 1280;
static int g_screenH = 720;
static float g_touchX = -1.0f;
static float g_touchY = -1.0f;
static bool g_isTouching = false;
static std::string g_activeButton = "NONE";

static std::string ScanFolderSample(const std::string& folderPath, int maxItems = 4) {
    DIR* dir = opendir(folderPath.c_str());
    if (!dir) return "[Folder tidak ditemukan]";
    std::string out;
    struct dirent* ent;
    int count = 0;
    while ((ent = readdir(dir)) != nullptr && count < maxItems) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;
        if (count > 0) out += ", ";
        out += name;
        count++;
    }
    closedir(dir);
    return out.empty() ? "[Kosong]" : out;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_startEngine(
        JNIEnv* env, jobject, jstring usrdirPath) {
    const char* path = env->GetStringUTFChars(usrdirPath, nullptr);
    std::string base(path);

    TscInterpreter engine(base);
    bool initOk = engine.ExecuteFile("Init.tsc");
    bool hudOk = g_hud.LoadFromTsc(base + "/ResGame.tsc");

    std::string iconsSample = ScanFolderSample(base + "/ICONS");
    std::string worldSample = ScanFolderSample(base + "/WORLD");
    std::string datasSample = ScanFolderSample(base + "/DATAS");

    env->ReleaseStringUTFChars(usrdirPath, path);

    std::string status =
        "Init.tsc: " + std::string(initOk ? "OK" : "GAGAL") +
        " | HUD: " + (hudOk ? std::to_string(g_hud.dialogs.size()) + " dialog" : "GAGAL") +
        "\nICONS: " + iconsSample +
        "\nWORLD: " + worldSample +
        "\nDATAS: " + datasSample;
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
    return env->NewStringUTF(g_activeButton.c_str());
}

extern "C" JNIEXPORT void JNICALL
Java_com_toystory3_nativeport_MainActivity_onSurfaceCreated(JNIEnv*, jobject) {
    glClearColor(0.08f, 0.14f, 0.24f, 1.0f);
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
                glClearColor(0.15f, 0.90f, 0.35f, 1.0f); // Hijau menyala saat disentuh
            } else if (dlg.name == "Dialog_VirtualPad") {
                glClearColor(0.20f, 0.65f, 0.95f, 1.0f); // Biru untuk VirtualPad
            } else {
                glClearColor(0.95f, 0.75f, 0.15f, 1.0f); // Emas untuk HUD
            }
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.08f, 0.14f, 0.24f, 1.0f);
}
