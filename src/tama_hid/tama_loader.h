#ifndef TAMA_LOADER_H
#define TAMA_LOADER_H

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "tama_serial.h"

namespace tama_hid {

// True when the device answers on its download screen (Planet, A, Connect, Download, Download).
bool ProbeDownloadScreen(SerialPort& port);

// Sends the image to the device's RAM and starts it. Throws std::runtime_error when the device refuses.
void LoadApp(SerialPort& port, const std::vector<uint8_t>& image,
             const std::function<void(size_t done, size_t total)>& progress = {});

}  // namespace tama_hid

#endif
