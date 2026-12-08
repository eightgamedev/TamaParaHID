#ifndef TAMA_PROTOCOL_H
#define TAMA_PROTOCOL_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace tama_hid {

struct DeviceState {
    uint8_t buttons = 0;  // TAMA_HID_BTN_* bits
    uint8_t wheel = 0;    // wheel counter, +1 per detent up

    bool operator==(const DeviceState& other) const { return buttons == other.buttons && wheel == other.wheel; }
};

// Cuts the byte stream of the device into frames. Garbage and broken frames are skipped.
class FrameParser {
public:
    std::vector<DeviceState> Feed(const uint8_t* data, size_t size);

private:
    std::vector<uint8_t> pending_;
};

}  // namespace tama_hid

#endif
