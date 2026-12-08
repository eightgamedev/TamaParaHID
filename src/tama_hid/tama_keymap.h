#ifndef TAMA_KEYMAP_H
#define TAMA_KEYMAP_H

#include <array>
#include <istream>
#include <string>
#include <vector>

#include "tama_protocol.h"

namespace tama_hid {

enum Input { kInputA, kInputB, kInputC, kInputWheelPress, kInputWheelUp, kInputWheelDown, kInputCount };

// Linux key code per input, -1 = not used.
struct KeyMap {
    std::array<int, kInputCount> keys;
};

KeyMap DefaultKeyMap();

struct KeyMapResult {
    KeyMap map;
    std::vector<std::string> errors;
};

// Lines of "INPUT = KEY_NAME" (# starts a comment). Inputs that are not named keep their default key;
// "NONE" switches an input off. Problems are reported per line in errors.
KeyMapResult ParseKeyMapConfig(std::istream& in);

// Linux key code for a name such as KEY_LEFT, KEY_left or left. -1 when unknown.
int KeyCodeFromName(const std::string& name);
std::string KeyNameFromCode(int code);

struct KeyEvent {
    int key;
    bool pressed;
};

// Turns the device's states into key presses and releases. The first state is only the starting point.
class InputTranslator {
public:
    explicit InputTranslator(const KeyMap& map) : map_(map) {}

    std::vector<KeyEvent> Update(const DeviceState& state);
    std::vector<KeyEvent> ReleaseAll();

private:
    KeyMap map_;
    bool has_previous_ = false;
    DeviceState previous_;
    uint8_t pressed_ = 0;  // buttons whose key is down
    int wheel_pressed_ = -1;
    int wheel_direction_ = 0;
};

}  // namespace tama_hid

#endif
