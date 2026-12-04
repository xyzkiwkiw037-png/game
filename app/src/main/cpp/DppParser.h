#pragma once
#include <string>
#include <vector>
#include <cstdint>

struct DppChunkEntry {
    uint32_t id = 0;
    uint32_t offset = 0;
    uint32_t size = 0;
    std::string tag;
};

struct DppHeaderInfo {
    bool valid = false;
    std::string fileName;
    size_t fileSize = 0;
    uint32_t chunkCount = 0;
    std::vector<DppChunkEntry> chunks;
    std::vector<float> vertices;       // x, y, z, u, v (5 float per vertex, Y-Up)
    std::vector<uint16_t> indices;     // urutan indeks segitiga solid
    std::vector<uint32_t> textureRgba; // tekstur dekode 128x128 RGBA8888
    int texW = 0;
    int texH = 0;
    float minY = 0.0f;
    float maxY = 0.0f;
};

class DppParser {
public:
    static DppHeaderInfo ParseFullPackage(const std::string& filePath, size_t maxVerts = 14000, float targetRadius = 4.0f);
    // Hitung ketinggian lantai di posisi (worldX, worldZ) dari segitiga mesh arena
    static float SampleFloorHeight(const DppHeaderInfo& worldMesh, float worldX, float worldZ, float fallbackY);
};
