#include "DppParser.h"
#include <fstream>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <algorithm>

DppHeaderInfo DppParser::ParsePackage(const std::string& filePath, size_t maxTris) {
    DppHeaderInfo info;
    size_t slash = filePath.find_last_of('/');
    info.fileName = (slash != std::string::npos) ? filePath.substr(slash + 1) : filePath;

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return info;

    info.fileSize = static_cast<size_t>(file.tellg());
    if (info.fileSize < 128) return info;

    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(info.fileSize);
    file.read(reinterpret_cast<char*>(data.data()), info.fileSize);
    info.valid = true;

    // 1. Baca banner versi Asobo Studio (64 byte pertama)
    for (size_t i = 0; i < 64 && data[i] >= 0x20 && data[i] <= 0x7E; ++i) {
        info.versionBanner.push_back(static_cast<char>(data[i]));
    }

    // 2. Inspeksi 4 word setelah banner (offset 64..80) untuk melihat struktur direktori DPP
    uint32_t w0 = 0, w1 = 0, w2 = 0, w3 = 0;
    std::memcpy(&w0, &data[64], 4);
    std::memcpy(&w1, &data[68], 4);
    std::memcpy(&w2, &data[72], 4);
    std::memcpy(&w3, &data[76], 4);
    char hdrHex[80];
    std::snprintf(hdrHex, sizeof(hdrHex), "@64: %08X %08X %08X %08X", w0, w1, w2, w3);
    info.chunkSummary = hdrHex;

    // 3. Ekstrak vertex 3D (float32 maupun PSP 16-bit fixed-point)
    std::vector<float> pts;
    for (size_t off = 80; off + 12 <= data.size() && (pts.size() / 3) < (maxTris * 3); off += 4) {
        float x, y, z;
        std::memcpy(&x, &data[off], 4);
        std::memcpy(&y, &data[off + 4], 4);
        std::memcpy(&z, &data[off + 8], 4);

        if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
            std::fabs(x) > 0.005f && std::fabs(x) < 40.0f &&
            std::fabs(y) > 0.005f && std::fabs(y) < 40.0f &&
            std::fabs(z) > 0.005f && std::fabs(z) < 40.0f) {
            pts.push_back(x * 0.25f);
            pts.push_back(y * 0.25f);
            pts.push_back(z * 0.25f);
            off += 8;
        }
    }

    // Jika file kecil (seperti BUZZST.DPP) memakai vertex 16-bit PSP (int16_t x, y, z)
    if (pts.size() < 60) {
        pts.clear();
        for (size_t off = 128; off + 6 <= data.size() && (pts.size() / 3) < 4000; off += 6) {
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
                pts.push_back(fx);
                pts.push_back(fy);
                pts.push_back(fz);
            }
        }
    }

    info.pointVertices = pts;

    // 4. Rakit triangle strip yang berdekatan menjadi poligon segitiga solid (GL_TRIANGLES)
    size_t numVerts = pts.size() / 3;
    for (size_t i = 0; i + 2 < numVerts && (info.triangleVertices.size() / 9) < maxTris; ++i) {
        float x0 = pts[i * 3],     y0 = pts[i * 3 + 1],     z0 = pts[i * 3 + 2];
        float x1 = pts[(i+1) * 3], y1 = pts[(i+1) * 3 + 1], z1 = pts[(i+1) * 3 + 2];
        float x2 = pts[(i+2) * 3], y2 = pts[(i+2) * 3 + 1], z2 = pts[(i+2) * 3 + 2];

        float d01 = std::fabs(x1 - x0) + std::fabs(y1 - y0) + std::fabs(z1 - z0);
        float d12 = std::fabs(x2 - x1) + std::fabs(y2 - y1) + std::fabs(z2 - z1);

        // Hanya sambungkan titik yang berada dalam satu permukaan mesh lokal
        if (d01 < 1.2f && d12 < 1.2f && d01 > 0.001f && d12 > 0.001f) {
            info.triangleVertices.insert(info.triangleVertices.end(), {x0, y0, z0, x1, y1, z1, x2, y2, z2});
        }
    }

    return info;
}
