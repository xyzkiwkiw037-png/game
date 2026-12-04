#include "HudSystem.h"
#include <fstream>
#include <sstream>
#include <android/log.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "TS3Hud", __VA_ARGS__)

bool HudSystem::LoadFromTsc(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) return false;

    std::string line;
    HudDialog* currentDialog = nullptr;
    HudWidget* currentWidget = nullptr;

    while (std::getline(file, line)) {
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;
        line = line.substr(start);
        if (line.rfind("//", 0) == 0) continue;

        std::istringstream ss(line);
        std::string cmd;
        ss >> cmd;

        if (cmd == "DefiningNativeResolution") {
            ss >> nativeW >> nativeH;
        } else if (cmd == "MENUDialog") {
            std::string dlgName;
            ss >> dlgName;
            dialogs[dlgName] = HudDialog{dlgName};
            currentDialog = &dialogs[dlgName];
            currentWidget = nullptr;
        } else if (cmd == "MENUEndDialog") {
            currentDialog = nullptr;
            currentWidget = nullptr;
        } else if (cmd == "MENUWindow" && currentDialog) {
            HudWidget w;
            ss >> w.type >> w.name;
            currentDialog->widgets.push_back(w);
            currentWidget = &currentDialog->widgets.back();
        } else if (cmd == "MENUEndWindow") {
            currentWidget = nullptr;
        } else if (cmd == "MENUProperty") {
            std::string prop;
            ss >> prop;
            if (prop == "WindowPosAndSizeV4") {
                float x, y, w, h;
                if (ss >> x >> y >> w >> h) {
                    if (currentWidget) {
                        currentWidget->x = x; currentWidget->y = y;
                        currentWidget->w = w; currentWidget->h = h;
                    } else if (currentDialog) {
                        currentDialog->x = x; currentDialog->y = y;
                        currentDialog->w = w; currentDialog->h = h;
                    }
                }
            } else if (prop == "BitmapImage" && currentWidget) {
                ss >> currentWidget->imageName;
            } else if (prop == "BitmapColor" && currentWidget) {
                ss >> currentWidget->r >> currentWidget->g >> currentWidget->b >> currentWidget->a;
            } else if (prop == "StaticTextTextID" && currentWidget) {
                ss >> currentWidget->textId;
            }
        }
    }
    LOGI("Berhasil memuat %zu dialog HUD dari ResGame.tsc", dialogs.size());
    return true;
}
