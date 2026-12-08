/*
 * The download protocol of the Paradise firmware, as implemented by Paramix Studio (mameise,
 * GPL-3.0-or-later): src/flash.js, buildPdlo() and chunk().
 */
#include "tama_pdlo.h"

#include <array>
#include <stdexcept>

#include "tama_sha256.h"

namespace tama_hid {
namespace {

// The link values (chunk key, file token, file mask) are kept as two mixed tables, like in Paramix Studio.
struct LinkValues {
    std::array<uint8_t, 32> key;
    std::array<uint8_t, 8> token;
    uint32_t mask;
};

const LinkValues& GetLinkValues() {
    static const LinkValues values = [] {
        constexpr uint8_t kA[22] = {3, 175, 246, 44, 204, 25, 45, 199, 29, 242, 14, 63, 238, 148, 219, 113, 91, 21, 50, 246, 127, 248};
        constexpr uint8_t kB[22] = {11, 238, 128, 40, 225, 137, 250, 116, 146, 111, 247, 251, 126, 100, 255, 4, 18, 238, 64, 95, 162, 62};
        std::array<uint8_t, 44> lv{};
        uint32_t s = 0x2C1B3C6D;
        for (size_t i = 0; i < lv.size(); i++) {
            s = (s * 1103515245u + 12345u) & 0x7fffffffu;
            lv[i] = static_cast<uint8_t>(((i & 1) ? kB : kA)[i >> 1] ^ ((s >> 16) & 255));
        }
        LinkValues v{};
        for (size_t i = 0; i < 32; i++) v.key[i] = lv[i];
        for (size_t i = 0; i < 8; i++) v.token[i] = lv[32 + i];
        v.mask = lv[40] | lv[41] << 8 | lv[42] << 16 | static_cast<uint32_t>(lv[43]) << 24;
        return v;
    }();
    return values;
}

void PutU32(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v);
    p[1] = static_cast<uint8_t>(v >> 8);
    p[2] = static_cast<uint8_t>(v >> 16);
    p[3] = static_cast<uint8_t>(v >> 24);
}

uint32_t GetU32(const uint8_t* p) {
    return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24;
}

const std::array<uint8_t, 32>& Keystream() {
    static const std::array<uint8_t, 32> stream = [] {
        uint8_t seed[4 + 32] = {1, 0, 0, 0};
        const LinkValues& v = GetLinkValues();
        for (size_t i = 0; i < 32; i++) seed[4 + i] = v.key[i];
        return Sha256(seed, sizeof seed);
    }();
    return stream;
}

}  // namespace

uint16_t Crc16(const uint8_t* data, size_t size) {
    uint32_t crc = 0;
    for (size_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++) crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
    }
    return static_cast<uint16_t>(crc);
}

std::vector<uint8_t> BuildPdlo(const std::vector<uint8_t>& image) {
    if (image.size() > kImageSize) throw std::invalid_argument("the image is larger than 64 KB");
    const LinkValues& v = GetLinkValues();
    std::vector<uint8_t> file(16 + kImageSize, 0);
    file[0] = 'P';
    file[1] = 'D';
    file[2] = 'L';
    file[3] = 'O';
    PutU32(&file[4], static_cast<uint32_t>(kImageSize / 4));
    for (size_t i = 0; i < 8; i++) file[8 + i] = v.token[i];
    for (size_t i = 0; i < image.size(); i++) file[16 + i] = image[i];
    for (size_t i = 0; i < file.size(); i += 4) PutU32(&file[i], GetU32(&file[i]) ^ v.mask);
    return file;
}

std::vector<uint8_t> BuildChunk(size_t index, const uint8_t* payload, size_t size) {
    std::vector<uint8_t> body(12 + size, 0);
    body[4] = 'T';
    body[5] = 'C';
    body[6] = 'P';
    body[7] = 3;
    body[8] = static_cast<uint8_t>(index & 255);
    body[9] = static_cast<uint8_t>(255 - (index & 255));
    const uint16_t crc = Crc16(payload, size);
    body[10] = static_cast<uint8_t>(crc & 255);
    body[11] = static_cast<uint8_t>(crc >> 8);
    for (size_t i = 0; i < size; i++) body[12 + i] = payload[i];

    std::array<uint8_t, 32> k = Keystream();
    for (size_t i = 0; i < body.size(); i++) {
        const size_t j = i % 32;
        body[i] ^= k[j];
        k[j] = static_cast<uint8_t>((k[j] * 2 + 1) & 255);
    }

    std::vector<uint8_t> out = {1, 0, 0, 0};
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

}  // namespace tama_hid
