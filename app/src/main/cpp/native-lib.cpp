#include <jni.h>
#include <string>
#include <GLES3/gl3.h>
#include "TscInterpreter.h"
#include "HudSystem.h"

static HudSystem g_hud;
static int g_screenW = 1280;
static int g_screenH = 720;

extern "C" JNIEXPORT jstring JNICALL
Java_com_toystory3_nativeport_MainActivity_startEngine(
        JNIEnv* env, jobject, jstring usrdirPath) {
    const char* path = env->GetStringUTFChars(usrdirPath, nullptr);
    std::string base(path);

    TscInterpreter engine(base);
    bool initOk = engine.ExecuteFile("Init.tsc");
    bool hudOk = g_hud.LoadFromTsc(base + "/ResGame.tsc");

    env->ReleaseStringUTFChars(usrdirPath, path);

    std::string status = "Init.tsc: " + std::string(initOk ? "OK" : "GAGAL") +
                         " | ResGame.tsc: " + (hudOk ? std::to_string(g_hud.dialogs.size()) + " Dialog HUD dimuat" : "GAGAL");
    return env->NewStringUTF(status.c_str());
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

    // Render elemen HUD & VirtualPad menggunakan koordinat asli ResGame.tsc
    for (const auto& pair : g_hud.dialogs) {
        const auto& dlg = pair.second;
        // Tampilkan HUD utama & VirtualPad di layar
        if (dlg.name != "Dialog_VirtualPad" &&
            dlg.name != "Dialog_PlayerIconeLeft" &&
            dlg.name != "Dialog_PlayerEnergyLeft" &&
            dlg.name != "Dialog_StarItems") continue;

        for (const auto& w : dlg.widgets) {
            if (w.x < 0.0f || w.w <= 0.0f || w.h <= 0.0f) continue;
            int px = static_cast<int>(w.x * g_screenW);
            int py = static_cast<int>((1.0f - (w.y + w.h)) * g_screenH);
            int pw = static_cast<int>(w.w * g_screenW);
            int ph = static_cast<int>(w.h * g_screenH);

            glScissor(px, py, pw, ph);
            if (dlg.name == "Dialog_VirtualPad") {
                glClearColor(0.20f, 0.65f, 0.95f, 0.6f); // Biru untuk VirtualPad
            } else {
                glClearColor(0.95f, 0.75f, 0.15f, 0.8f); // Emas untuk HUD Karakter & Bintang
            }
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.08f, 0.14f, 0.24f, 1.0f);
}
