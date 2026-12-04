#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct DppHeaderInfo {
    bool valid = false;
    std::string fileName;
    size_t fileSize = 0;
    size_t dataStartOffset = 0;
    std::string dirSignature;
    std::vector<float> vertices;      // x, y, z per vertex unik
    std::vector<uint16_t> indices;    // urutan indeks segitiga solid
};

class DppParser {
public:
    static DppHeaderInfo ParseIndexedMesh(const std::string& filePath, size_t maxVerts = 8000);
};
