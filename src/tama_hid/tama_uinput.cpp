#include "tama_uinput.h"

#include <fcntl.h>
#include <linux/uinput.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

namespace tama_hid {
namespace {

void Emit(int fd, int type, int code, int value) {
    input_event ev{};
    ev.type = static_cast<__u16>(type);
    ev.code = static_cast<__u16>(code);
    ev.value = value;
    if (::write(fd, &ev, sizeof ev) != static_cast<ssize_t>(sizeof ev)) {
        throw std::runtime_error(std::string("write to uinput failed: ") + std::strerror(errno));
    }
}

}  // namespace

UinputKeyboard::UinputKeyboard(const std::vector<int>& keys) {
    fd_ = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd_ < 0) {
        throw std::runtime_error(std::string("cannot open /dev/uinput: ") + std::strerror(errno) +
                                 " (sudo modprobe uinput, and allow your user to write to it)");
    }
    try {
        if (ioctl(fd_, UI_SET_EVBIT, EV_KEY) < 0) throw std::runtime_error("UI_SET_EVBIT failed");
        for (int key : keys) {
            if (ioctl(fd_, UI_SET_KEYBIT, key) < 0) throw std::runtime_error("UI_SET_KEYBIT failed");
        }
        uinput_setup setup{};
        setup.id.bustype = BUS_VIRTUAL;
        setup.id.vendor = 0x1209;
        setup.id.product = 0x0001;
        std::strncpy(setup.name, "Tamagotchi Paradise HID", UINPUT_MAX_NAME_SIZE - 1);
        if (ioctl(fd_, UI_DEV_SETUP, &setup) < 0 || ioctl(fd_, UI_DEV_CREATE) < 0) {
            throw std::runtime_error(std::string("cannot create the virtual keyboard: ") + std::strerror(errno));
        }
    } catch (...) {
        ::close(fd_);
        throw;
    }
}

UinputKeyboard::~UinputKeyboard() {
    if (fd_ >= 0) {
        ioctl(fd_, UI_DEV_DESTROY);
        ::close(fd_);
    }
}

void UinputKeyboard::Send(int key, bool pressed) {
    Emit(fd_, EV_KEY, key, pressed ? 1 : 0);
    Emit(fd_, EV_SYN, SYN_REPORT, 0);
}

}  // namespace tama_hid
