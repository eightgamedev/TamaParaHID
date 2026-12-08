#ifndef TAMA_SERIAL_H
#define TAMA_SERIAL_H

#include <cstddef>
#include <cstdint>
#include <string>

namespace tama_hid {

// A serial port in raw mode, 460800 baud, 8N1, no flow control.
class SerialPort {
public:
    explicit SerialPort(const std::string& path);
    SerialPort(SerialPort&& other) noexcept;
    SerialPort(const SerialPort&) = delete;
    SerialPort& operator=(const SerialPort&) = delete;
    SerialPort& operator=(SerialPort&&) = delete;
    ~SerialPort();

    void Write(const uint8_t* data, size_t size);

    // Returns the number of bytes read, 0 when nothing came in within timeout_ms (or a signal interrupted).
    size_t Read(uint8_t* buffer, size_t capacity, int timeout_ms);

    void DiscardInput();

private:
    int fd_ = -1;
};

}  // namespace tama_hid

#endif
