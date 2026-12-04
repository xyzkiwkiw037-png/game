#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct DppHeaderInfo {
    bool valid = false;
    std::string fileName;
    size_t fileSize = 0;
    std::string magicHex;
    uint32_t word0 = 0;
    uint32_t word1 = 0;
    uint32_t word2 = 0;
    uint32_t word3 = 0;
    std::vector<float> extractedVertices; // x, y, z triplets untuk preview 3D
};

class DppParser {
public:
    static DppHeaderInfo InspectAndExtractPreview(const std::string& filePath, size_t maxVertices = 3000);
};
