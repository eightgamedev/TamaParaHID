#include "tama_protocol.h"

#include "tama_hid_protocol.h"

namespace tama_hid {

std::vector<DeviceState> FrameParser::Feed(const uint8_t* data, size_t size) {
    std::vector<DeviceState> frames;
    pending_.insert(pending_.end(), data, data + size);

    size_t pos = 0;
    while (pending_.size() - pos >= TAMA_HID_FRAME_SIZE) {
        const uint8_t* f = &pending_[pos];
        if (f[0] == TAMA_HID_SYNC && f[3] == TAMA_HID_CHECKSUM(f[1], f[2])) {
            frames.push_back(DeviceState{f[1], f[2]});
            pos += TAMA_HID_FRAME_SIZE;
        } else {
            pos++;
        }
    }
    pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(pos));
    return frames;
}

}  // namespace tama_hid
