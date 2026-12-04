#include "DppParser.h"
#include <fstream>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <algorithm>

static uint32_t DecodeRgb5551(uint16_t c) {
    uint32_t r = (c & 0x001F) << 3;
    uint32_t g = ((c >> 5) & 0x001F) << 3;
    uint32_t b = ((c >> 10) & 0x001F) << 3;
    return (0xFFu << 24) | (b << 16) | (g << 8) | r;
}

DppHeaderInfo DppParser::ParseFullPackage(const std::string& filePath, size_t maxVerts, float targetRadius) {
    DppHeaderInfo info;
    size_t slash = filePath.find_last_of('/');
    info.fileName = (slash != std::string::npos) ? filePath.substr(slash + 1) : filePath;

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return info;

    info.fileSize = static_cast<size_t>(file.tellg());
    if (info.fileSize < 0x800) return info;

    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(info.fileSize);
    file.read(reinterpret_cast<char*>(data.data()), info.fileSize);
    info.valid = true;

    std::memcpy(&info.chunkCount, &data[0x104], 4);
    if (info.chunkCount > 256) info.chunkCount = 256;

    // Dekode bank tekstur PSP (128x128 unswizzled)
    size_t texOffset = (data.size() > 0x40000) ? 0x20000 : ((data.size() / 2) & ~0xF);
    if (texOffset + (128 * 128 * 2) <= data.size()) {
        info.texW = 128;
        info.texH = 128;
        info.textureRgba.resize(128 * 128);
        for (int y = 0; y < 128; ++y) {
            for (int x = 0; x < 128; ++x) {
                int bx = x / 8, by = y / 8, ix = x % 8, iy = y % 8;
                size_t srcIdx = texOffset + ((by * 16 + bx) * 64 + (iy * 8 + ix)) * 2;
                if (srcIdx + 2 <= data.size()) {
                    uint16_t rawPx;
                    std::memcpy(&rawPx, &data[srcIdx], 2);
                    info.textureRgba[y * 128 + x] = DecodeRgb5551(rawPx);
                }
            }
        }
    }

    // Kumpulkan koordinat 3D dan konversi Z-Up (PSP Asobo) -> Y-Up (OpenGL)
    std::vector<float> rawPts;
    size_t step = (data.size() > 1000000) ? 12 : 4;
    for (size_t off = 0x800; off + 12 <= data.size() && (rawPts.size() / 3) < maxVerts; off += step) {
        float px, py, pz;
        std::memcpy(&px, &data[off], 4);
        std::memcpy(&py, &data[off + 4], 4);
        std::memcpy(&pz, &data[off + 8], 4);

        if (std::isfinite(px) && std::isfinite(py) && std::isfinite(pz) &&
            std::fabs(px) > 0.005f && std::fabs(px) < 120.0f &&
            std::fabs(py) > 0.005f && std::fabs(py) < 120.0f &&
            std::fabs(pz) > 0.005f && std::fabs(pz) < 120.0f) {
            // Tukar Z (tinggi PSP) menjadi Y (tinggi OpenGL)
            rawPts.push_back(px);
            rawPts.push_back(pz);
            rawPts.push_back(py);
        }
    }

    if (rawPts.size() < 90) {
        rawPts.clear();
        for (size_t off = 0x800; off + 6 <= data.size() && (rawPts.size() / 3) < maxVerts; off += 6) {
            int16_t ix, iy, iz;
            std::memcpy(&ix, &data[off], 2);
            std::memcpy(&iy, &data[off + 2], 2);
            std::memcpy(&iz, &data[off + 4], 2);
            float fx = ix / 2048.0f, fy = iy / 2048.0f, fz = iz / 2048.0f;
            if (std::fabs(fx) > 0.01f && std::fabs(fx) < 10.0f &&
                std::fabs(fy) > 0.01f && std::fabs(fy) < 10.0f &&
                std::fabs(fz) > 0.01f && std::fabs(fz) < 10.0f) {
                rawPts.push_back(fx);
                rawPts.push_back(fz);
                rawPts.push_back(fy);
            }
        }
    }

    size_t vertCount = rawPts.size() / 3;
    if (vertCount > 0) {
        float minX = rawPts[0], maxX = rawPts[0];
        float minY = rawPts[1], maxY = rawPts[1];
        float minZ = rawPts[2], maxZ = rawPts[2];
        for (size_t i = 0; i < vertCount; ++i) {
            minX = std::min(minX, rawPts[i * 3]);     maxX = std::max(maxX, rawPts[i * 3]);
            minY = std::min(minY, rawPts[i * 3 + 1]); maxY = std::max(maxY, rawPts[i * 3 + 1]);
            minZ = std::min(minZ, rawPts[i * 3 + 2]); maxZ = std::max(maxZ, rawPts[i * 3 + 2]);
        }
        float cx = (minX + maxX) * 0.5f;
        float cy = (minY + maxY) * 0.5f;
        float cz = (minZ + maxZ) * 0.5f;
        float maxExtent = std::max({maxX - minX, maxY - minY, maxZ - minZ, 0.01f});
        float normScale = (targetRadius * 2.0f) / maxExtent;

        info.minY = (minY - cy) * normScale;
        info.maxY = (maxY - cy) * normScale;

        for (size_t i = 0; i < vertCount; ++i) {
            float vx = (rawPts[i * 3] - cx) * normScale;
            float vy = (rawPts[i * 3 + 1] - cy) * normScale;
            float vz = (rawPts[i * 3 + 2] - cz) * normScale;
            float u = std::fabs(std::fmod(vx * 0.5f + 0.5f, 1.0f));
            float v = std::fabs(std::fmod(vz * 0.5f + 0.5f, 1.0f));
            info.vertices.insert(info.vertices.end(), {vx, vy, vz, u, v});
        }
    }

    float maxEdge = targetRadius * 0.36f;
    for (size_t i = 0; i + 2 < vertCount; ++i) {
        float x0 = info.vertices[i * 5],     y0 = info.vertices[i * 5 + 1],     z0 = info.vertices[i * 5 + 2];
        float x1 = info.vertices[(i+1) * 5], y1 = info.vertices[(i+1) * 5 + 1], z1 = info.vertices[(i+1) * 5 + 2];
        float x2 = info.vertices[(i+2) * 5], y2 = info.vertices[(i+2) * 5 + 1], z2 = info.vertices[(i+2) * 5 + 2];

        float d01 = std::fabs(x1 - x0) + std::fabs(y1 - y0) + std::fabs(z1 - z0);
        float d12 = std::fabs(x2 - x1) + std::fabs(y2 - y1) + std::fabs(z2 - z1);
        float d02 = std::fabs(x2 - x0) + std::fabs(y2 - y0) + std::fabs(z2 - z0);

        if (d01 < maxEdge && d12 < maxEdge && d02 < maxEdge * 1.2f) {
            info.indices.push_back(static_cast<uint16_t>(i));
            info.indices.push_back(static_cast<uint16_t>(i + 1));
            info.indices.push_back(static_cast<uint16_t>(i + 2));
        }
    }

    return info;
}

float DppParser::SampleFloorHeight(const DppHeaderInfo& worldMesh, float worldX, float worldZ, float fallbackY) {
    float bestY = fallbackY;
    float bestDistSq = 0.65f * 0.65f; // radius deteksi pijakan di bawah kaki karakter
    size_t vCount = worldMesh.vertices.size() / 5;
    for (size_t i = 0; i < vCount; i += 2) {
        float vx = worldMesh.vertices[i * 5];
        float vy = worldMesh.vertices[i * 5 + 1];
        float vz = worldMesh.vertices[i * 5 + 2];
        // Ambil titik permukaan bawah/lantai (di bawah tengah ruangan)
        if (vy <= 0.15f) {
            float dx = vx - worldX;
            float dz = vz - worldZ;
            float d2 = dx * dx + dz * dz;
            if (d2 < bestDistSq) {
                bestDistSq = d2;
                bestY = vy;
            }
        }
    }
    return bestY;
}
