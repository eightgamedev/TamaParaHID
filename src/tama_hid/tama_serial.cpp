#include "tama_serial.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace tama_hid {
namespace {

[[noreturn]] void ThrowErrno(const std::string& what) { throw std::runtime_error(what + ": " + std::strerror(errno)); }

}  // namespace

SerialPort::SerialPort(const std::string& path) {
    fd_ = ::open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd_ < 0) ThrowErrno("cannot open " + path);

    termios tio{};
    if (tcgetattr(fd_, &tio) != 0) {
        const int saved = errno;
        ::close(fd_);
        errno = saved;
        ThrowErrno("cannot read the settings of " + path);
    }
    cfmakeraw(&tio);
    tio.c_cflag |= CLOCAL | CREAD;
    tio.c_cflag &= ~static_cast<tcflag_t>(CRTSCTS);
    tio.c_cc[VMIN] = 0;
    tio.c_cc[VTIME] = 0;
    cfsetispeed(&tio, B460800);
    cfsetospeed(&tio, B460800);
    if (tcsetattr(fd_, TCSANOW, &tio) != 0) {
        const int saved = errno;
        ::close(fd_);
        errno = saved;
        ThrowErrno("cannot configure " + path);
    }
    ioctl(fd_, TIOCEXCL);
    tcflush(fd_, TCIOFLUSH);
}

SerialPort::SerialPort(SerialPort&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}

SerialPort::~SerialPort() {
    if (fd_ >= 0) ::close(fd_);
}

void SerialPort::Write(const uint8_t* data, size_t size) {
    size_t done = 0;
    while (done < size) {
        const ssize_t n = ::write(fd_, data + done, size - done);
        if (n > 0) {
            done += static_cast<size_t>(n);
        } else if (n < 0 && (errno == EAGAIN || errno == EINTR)) {
            pollfd pfd{fd_, POLLOUT, 0};
            ::poll(&pfd, 1, 1000);
        } else {
            ThrowErrno("write to the serial port failed");
        }
    }
}

size_t SerialPort::Read(uint8_t* buffer, size_t capacity, int timeout_ms) {
    pollfd pfd{fd_, POLLIN, 0};
    const int ready = ::poll(&pfd, 1, timeout_ms);
    if (ready < 0) {
        if (errno == EINTR) return 0;
        ThrowErrno("poll on the serial port failed");
    }
    if (ready == 0) return 0;
    const ssize_t n = ::read(fd_, buffer, capacity);
    if (n < 0) {
        if (errno == EAGAIN || errno == EINTR) return 0;
        ThrowErrno("read from the serial port failed (is the adapter still connected?)");
    }
    return static_cast<size_t>(n);
}

void SerialPort::DiscardInput() { tcflush(fd_, TCIFLUSH); }

}  // namespace tama_hid
