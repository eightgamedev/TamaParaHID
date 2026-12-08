#ifndef TAMA_PDLO_H
#define TAMA_PDLO_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace tama_hid {

constexpr size_t kImageSize = 0x10000;
constexpr size_t kChunkSize = 0x1000;

uint16_t Crc16(const uint8_t* data, size_t size);

// A raw image (up to 64 KB, runs from PRAM 0) as the PDLO file of the device's download protocol.
std::vector<uint8_t> BuildPdlo(const std::vector<uint8_t>& image);

// One encrypted transfer chunk (up to kChunkSize bytes of the PDLO file).
std::vector<uint8_t> BuildChunk(size_t index, const uint8_t* payload, size_t size);

}  // namespace tama_hid

#endif
