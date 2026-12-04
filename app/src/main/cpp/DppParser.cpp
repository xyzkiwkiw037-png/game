#include "DppParser.h"
#include <fstream>
#include <cmath>
#include <cstring>
#include <zlib.h>

DppHeaderInfo DppParser::LoadAndDecompress(const std::string& filePath, size_t maxVertices) {
    DppHeaderInfo info;
    size_t slash = filePath.find_last_of('/');
    info.fileName = (slash != std::string::npos) ? filePath.substr(slash + 1) : filePath;

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) return info;

    info.fileSize = static_cast<size_t>(file.tellg());
    if (info.fileSize < 64) return info;

    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> raw(info.fileSize);
    file.read(reinterpret_cast<char*>(raw.data()), info.fileSize);
    info.valid = true;

    // Baca string banner versi engine di awal header DPP
    for (size_t i = 0; i < 48 && raw[i] >= 0x20 && raw[i] <= 0x7E; ++i) {
        info.versionBanner.push_back(static_cast<char>(raw[i]));
    }

    // Cari seluruh stream Zlib (0x78 0x01 / 0x78 0x9C / 0x78 0xDA) di dalam arsip DPP
    std::vector<uint8_t> unpacked;
    for (size_t pos = 16; pos + 6 < raw.size(); ++pos) {
        if (raw[pos] == 0x78 && (raw[pos + 1] == 0x9C || raw[pos + 1] == 0xDA || raw[pos + 1] == 0x01)) {
            uLongf outCap = 512 * 1024; // 512 KB per chunk
            std::vector<uint8_t> chunk(outCap);
            int res = uncompress(chunk.data(), &outCap, &raw[pos], static_cast<uLong>(raw.size() - pos));
            if (res == Z_OK && outCap > 64) {
                unpacked.insert(unpacked.end(), chunk.begin(), chunk.begin() + outCap);
                pos += 16;
            }
        }
    }

    // Jika tidak terkompresi Zlib, gunakan buffer mentah langsung
    const std::vector<uint8_t>& data = unpacked.empty() ? raw : unpacked;
    info.decompressedSize = unpacked.size();

    // Ekstrak kelompok koordinat 3D float dari data hasil dekompresi
    for (size_t off = 0; off + 12 <= data.size() && (info.vertices.size() / 3) < maxVertices; off += 4) {
        float x, y, z;
        std::memcpy(&x, &data[off], 4);
        std::memcpy(&y, &data[off + 4], 4);
        std::memcpy(&z, &data[off + 8], 4);

        if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
            std::fabs(x) > 0.002f && std::fabs(x) < 25.0f &&
            std::fabs(y) > 0.002f && std::fabs(y) < 25.0f &&
            std::fabs(z) > 0.002f && std::fabs(z) < 25.0f) {
            info.vertices.push_back(x * 0.35f);
            info.vertices.push_back(y * 0.35f);
            info.vertices.push_back(z * 0.35f);
            off += 8;
        }
    }
    return info;
}
