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
    uint32_t a = (c & 0x8000) ? 0xFF : 0xFF;
    return (a << 24) | (b << 16) | (g << 8) | r;
}

DppHeaderInfo DppParser::ParseFullPackage(const std::string& filePath, size_t maxVerts) {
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

    // 1. Baca chunkCount di offset 0x104
    std::memcpy(&info.chunkCount, &data[0x104], 4);
    if (info.chunkCount > 256) info.chunkCount = 256;

    // Baca entri tabel direktori mulai dari 0x108 (masing-masing 16 byte)
    for (uint32_t i = 0; i < info.chunkCount; ++i) {
        size_t entryOff = 0x108 + i * 16;
        if (entryOff + 16 > data.size()) break;
        DppChunkEntry ce;
        std::memcpy(&ce.id, &data[entryOff], 4);
        std::memcpy(&ce.size, &data[entryOff + 4], 4);
        std::memcpy(&ce.offset, &data[entryOff + 8], 4);
        char tagBuf[16];
        std::snprintf(tagBuf, sizeof(tagBuf), "#%u(%uKB)", i, ce.size / 1024);
        ce.tag = tagBuf;
        info.chunks.push_back(ce);
    }

    // 2. Cari tekstur PSP (magic "MIG.00.1PSP" atau buffer piksel 128x128 RGBA5551) mulai sektor 0x800
    size_t texOffset = 0;
    for (size_t off = 0x800; off + 16 < data.size(); off += 16) {
        if (std::memcmp(&data[off], "MIG.00.1PSP", 11) == 0) {
            texOffset = off + 0x80; // lompati header GIM menuju piksel
            break;
        }
    }
    // Jika tidak ada magic MIG, ambil blok tekstur dari paruh akhir paket (tempat Asobo menaruh texture bank)
    if (texOffset == 0 && data.size() > 0x10000) {
        texOffset = (data.size() / 2) & ~0xF;
    }

    if (texOffset > 0 && texOffset + (128 * 128 * 2) <= data.size()) {
        info.texW = 128;
        info.texH = 128;
        info.textureRgba.resize(128 * 128);
        // Unswizzle blok PSP 16-byte x 8 baris menjadi tekstur linear 128x128
        for (int y = 0; y < 128; ++y) {
            for (int x = 0; x < 128; ++x) {
                int bx = x / 8;
                int by = y / 8;
                int ix = x % 8;
                int iy = y % 8;
                size_t srcIdx = texOffset + ((by * 16 + bx) * 64 + (iy * 8 + ix)) * 2;
                if (srcIdx + 2 <= data.size()) {
                    uint16_t rawPx;
                    std::memcpy(&rawPx, &data[srcIdx], 2);
                    info.textureRgba[y * 128 + x] = DecodeRgb5551(rawPx);
                }
            }
        }
    }

    // 3. Ekstrak vertex 3D + koordinat UV terproyeksi mulai dari 0x800
    size_t vertCount = 0;
    for (size_t off = 0x800; off + 12 <= data.size() && vertCount < maxVerts; off += 4) {
        float x, y, z;
        std::memcpy(&x, &data[off], 4);
        std::memcpy(&y, &data[off + 4], 4);
        std::memcpy(&z, &data[off + 8], 4);

        if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
            std::fabs(x) > 0.005f && std::fabs(x) < 35.0f &&
            std::fabs(y) > 0.005f && std::fabs(y) < 35.0f &&
            std::fabs(z) > 0.005f && std::fabs(z) < 35.0f) {
            float vx = x * 0.25f;
            float vy = y * 0.25f;
            float vz = z * 0.25f;
            float u = std::fabs(std::fmod(vx * 0.5f + 0.5f, 1.0f));
            float v = std::fabs(std::fmod(vy * 0.5f + 0.5f, 1.0f));
            info.vertices.insert(info.vertices.end(), {vx, vy, vz, u, v});
            vertCount++;
            off += 8;
        }
    }

    // 4. Bangun index buffer segitiga solid
    for (size_t i = 0; i + 2 < vertCount; ++i) {
        float x0 = info.vertices[i * 5],     y0 = info.vertices[i * 5 + 1],     z0 = info.vertices[i * 5 + 2];
        float x1 = info.vertices[(i+1) * 5], y1 = info.vertices[(i+1) * 5 + 1], z1 = info.vertices[(i+1) * 5 + 2];
        float x2 = info.vertices[(i+2) * 5], y2 = info.vertices[(i+2) * 5 + 1], z2 = info.vertices[(i+2) * 5 + 2];

        float d01 = std::fabs(x1 - x0) + std::fabs(y1 - y0) + std::fabs(z1 - z0);
        float d12 = std::fabs(x2 - x1) + std::fabs(y2 - y1) + std::fabs(z2 - z1);
        float d02 = std::fabs(x2 - x0) + std::fabs(y2 - y0) + std::fabs(z2 - z0);

        if (d01 < 0.85f && d12 < 0.85f && d02 < 0.95f) {
            info.indices.push_back(static_cast<uint16_t>(i));
            info.indices.push_back(static_cast<uint16_t>(i + 1));
            info.indices.push_back(static_cast<uint16_t>(i + 2));
        }
    }

    return info;
}
