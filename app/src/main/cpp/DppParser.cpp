#include "DppParser.h"
#include <fstream>
#include <cstdio>
#include <cmath>
#include <cstring>

DppHeaderInfo DppParser::ParseIndexedMesh(const std::string& filePath, size_t maxVerts) {
    DppHeaderInfo info;
    size_t slash = filePath.find_last_of('/');
    info.fileName = (slash != std::string::npos) ? filePath.substr(slash + 1) : filePath;

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return info;

    info.fileSize = static_cast<size_t>(file.tellg());
    if (info.fileSize < 256) return info;

    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(info.fileSize);
    file.read(reinterpret_cast<char*>(data.data()), info.fileSize);
    info.valid = true;

    // 1. Cari offset pertama yang non-nol setelah string banner (offset >= 64)
    size_t firstData = 64;
    while (firstData < data.size() && data[firstData] == 0) {
        firstData++;
    }
    info.dataStartOffset = firstData;

    if (firstData + 16 <= data.size()) {
        uint32_t d0, d1, d2, d3;
        std::memcpy(&d0, &data[firstData], 4);
        std::memcpy(&d1, &data[firstData + 4], 4);
        std::memcpy(&d2, &data[firstData + 8], 4);
        std::memcpy(&d3, &data[firstData + 12], 4);
        char buf[96];
        std::snprintf(buf, sizeof(buf), "@0x%zX: %08X %08X %08X %08X", firstData, d0, d1, d2, d3);
        info.dirSignature = buf;
    }

    // 2. Kumpulkan vertex 3D float32 yang valid (atau int16_t jika file karakter kecil)
    for (size_t off = firstData; off + 12 <= data.size() && (info.vertices.size() / 3) < maxVerts; off += 4) {
        float x, y, z;
        std::memcpy(&x, &data[off], 4);
        std::memcpy(&y, &data[off + 4], 4);
        std::memcpy(&z, &data[off + 8], 4);

        if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
            std::fabs(x) > 0.005f && std::fabs(x) < 35.0f &&
            std::fabs(y) > 0.005f && std::fabs(y) < 35.0f &&
            std::fabs(z) > 0.005f && std::fabs(z) < 35.0f) {
            info.vertices.push_back(x * 0.25f);
            info.vertices.push_back(y * 0.25f);
            info.vertices.push_back(z * 0.25f);
            off += 8;
        }
    }

    if (info.vertices.size() < 90) {
        info.vertices.clear();
        for (size_t off = firstData; off + 6 <= data.size() && (info.vertices.size() / 3) < maxVerts; off += 6) {
            int16_t ix, iy, iz;
            std::memcpy(&ix, &data[off], 2);
            std::memcpy(&iy, &data[off + 2], 2);
            std::memcpy(&iz, &data[off + 4], 2);
            float fx = ix / 4096.0f;
            float fy = iy / 4096.0f;
            float fz = iz / 4096.0f;
            if (std::fabs(fx) > 0.01f && std::fabs(fx) < 4.0f &&
                std::fabs(fy) > 0.01f && std::fabs(fy) < 4.0f &&
                std::fabs(fz) > 0.01f && std::fabs(fz) < 4.0f) {
                info.vertices.push_back(fx);
                info.vertices.push_back(fy);
                info.vertices.push_back(fz);
            }
        }
    }

    // 3. Bangun index buffer segitiga berdasarkan kedekatan spasial (nearest-neighbor triangulation)
    uint16_t vCount = static_cast<uint16_t>(info.vertices.size() / 3);
    for (uint16_t i = 0; i + 2 < vCount; ++i) {
        float x0 = info.vertices[i * 3],     y0 = info.vertices[i * 3 + 1],     z0 = info.vertices[i * 3 + 2];
        float x1 = info.vertices[(i+1) * 3], y1 = info.vertices[(i+1) * 3 + 1], z1 = info.vertices[(i+1) * 3 + 2];
        float x2 = info.vertices[(i+2) * 3], y2 = info.vertices[(i+2) * 3 + 1], z2 = info.vertices[(i+2) * 3 + 2];

        float d01 = std::fabs(x1 - x0) + std::fabs(y1 - y0) + std::fabs(z1 - z0);
        float d12 = std::fabs(x2 - x1) + std::fabs(y2 - y1) + std::fabs(z2 - z1);
        float d02 = std::fabs(x2 - x0) + std::fabs(y2 - y0) + std::fabs(z2 - z0);

        if (d01 < 0.85f && d12 < 0.85f && d02 < 0.95f) {
            info.indices.push_back(i);
            info.indices.push_back(i + 1);
            info.indices.push_back(i + 2);
        }
    }

    return info;
}
