#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct DppHeaderInfo {
    bool valid = false;
    std::string fileName;
    size_t fileSize = 0;
    size_t decompressedSize = 0;
    std::string versionBanner;
    std::vector<float> vertices; // x, y, z triplets
};

class DppParser {
public:
    static DppHeaderInfo LoadAndDecompress(const std::string& filePath, size_t maxVertices = 12000);
};
