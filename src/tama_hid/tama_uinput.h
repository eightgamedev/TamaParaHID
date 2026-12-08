#ifndef TAMA_UINPUT_H
#define TAMA_UINPUT_H

#include <vector>

namespace tama_hid {

// A virtual keyboard created through /dev/uinput.
class UinputKeyboard {
public:
    explicit UinputKeyboard(const std::vector<int>& keys);
    UinputKeyboard(const UinputKeyboard&) = delete;
    UinputKeyboard& operator=(const UinputKeyboard&) = delete;
    ~UinputKeyboard();

    void Send(int key, bool pressed);

private:
    int fd_ = -1;
};

}  // namespace tama_hid

#endif
