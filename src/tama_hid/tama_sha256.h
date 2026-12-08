#ifndef TAMA_SHA256_H
#define TAMA_SHA256_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace tama_hid {

std::array<uint8_t, 32> Sha256(const uint8_t* data, size_t size);

}  // namespace tama_hid

#endif
