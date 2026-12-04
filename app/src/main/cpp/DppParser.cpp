#include "DppParser.h"
#include <fstream>
#include <cstdio>
#include <cmath>
#include <cstring>

DppHeaderInfo DppParser::InspectAndExtractPreview(const std::string& filePath, size_t maxVertices) {
    DppHeaderInfo info;
    size_t slash = filePath.find_last_of('/');
    info.fileName = (slash != std::string::npos) ? filePath.substr(slash + 1) : filePath;

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return info;

    info.fileSize = static_cast<size_t>(file.tellg());
    if (info.fileSize < 16) return info;

    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> buffer(info.fileSize);
    file.read(reinterpret_cast<char*>(buffer.data()), info.fileSize);
    info.valid = true;

    // Baca 16 byte pertama (4x uint32 little-endian) untuk identifikasi struktur DPP
    std::memcpy(&info.word0, &buffer[0], 4);
    std::memcpy(&info.word1, &buffer[4], 4);
    std::memcpy(&info.word2, &buffer[8], 4);
    std::memcpy(&info.word3, &buffer[12], 4);

    char hexBuf[64];
    std::snprintf(hexBuf, sizeof(hexBuf), "%08X %08X %08X %08X",
                  info.word0, info.word1, info.word2, info.word3);
    info.magicHex = hexBuf;

    // Pindai blok float 3D (x, y, z) yang berada dalam rentang koordinat model game yang wajar
    for (size_t offset = 64; offset + 12 <= buffer.size() && (info.extractedVertices.size() / 3) < maxVertices; offset += 4) {
        float x, y, z;
        std::memcpy(&x, &buffer[offset], 4);
        std::memcpy(&y, &buffer[offset + 4], 4);
        std::memcpy(&z, &buffer[offset + 8], 4);

        if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
            std::fabs(x) > 0.001f && std::fabs(x) < 50.0f &&
            std::fabs(y) > 0.001f && std::fabs(y) < 50.0f &&
            std::fabs(z) > 0.001f && std::fabs(z) < 50.0f) {
            info.extractedVertices.push_back(x * 0.25f);
            info.extractedVertices.push_back(y * 0.25f);
            info.extractedVertices.push_back(z * 0.25f);
            offset += 8; // lompati 12 byte penuh (1 vertex)
        }
    }
    return info;
}
