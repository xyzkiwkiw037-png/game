#pragma once
#include <string>
#include <vector>
#include <unordered_map>

struct HudWidget {
    std::string type;      // Bitmap, AnimatedBitmap, StaticText, HGauge
    std::string name;
    std::string imageName;
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    int textId = -1;
};

struct HudDialog {
    std::string name;
    float x = 0.0f, y = 0.0f, w = 1.0f, h = 1.0f;
    bool visible = true;
    std::vector<HudWidget> widgets;
};

class HudSystem {
public:
    float nativeW = 480.0f;
    float nativeH = 272.0f;
    std::unordered_map<std::string, HudDialog> dialogs;

    bool LoadFromTsc(const std::string& filePath);
};
