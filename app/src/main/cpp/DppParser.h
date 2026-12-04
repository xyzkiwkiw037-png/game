#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct DppHeaderInfo {
    bool valid = false;
    std::string fileName;
    size_t fileSize = 0;
    std::string versionBanner;
    std::string chunkSummary;
    std::vector<float> triangleVertices; // 9 float per segitiga (x,y,z x 3)
    std::vector<float> pointVertices;    // 3 float per vertex
};

class DppParser {
public:
    static DppHeaderInfo ParsePackage(const std::string& filePath, size_t maxTris = 6000);
};
