#include "tama_keymap.h"

#include <linux/input-event-codes.h>

#include <algorithm>
#include <cctype>
#include <cstring>

#include "tama_hid_protocol.h"

namespace tama_hid {
namespace {

struct KeyName {
    const char* name;
    int code;
};

#define K(n) {#n, KEY_##n}
const KeyName kKeyNames[] = {
        K(ESC),        K(ENTER),      K(SPACE),     K(TAB),       K(BACKSPACE),
        K(UP),         K(DOWN),       K(LEFT),      K(RIGHT),     K(HOME),
        K(END),        K(PAGEUP),     K(PAGEDOWN),  K(INSERT),    K(DELETE),
        K(LEFTSHIFT),  K(RIGHTSHIFT), K(LEFTCTRL),  K(RIGHTCTRL), K(LEFTALT),
        K(RIGHTALT),   K(A),          K(B),         K(C),         K(D),
        K(E),          K(F),          K(G),         K(H),         K(I),
        K(J),          K(K),          K(L),         K(M),         K(N),
        K(O),          K(P),          K(Q),         K(R),         K(S),
        K(T),          K(U),          K(V),         K(W),         K(X),
        K(Y),          K(Z),          K(1),         K(2),         K(3),
        K(4),          K(5),          K(6),         K(7),         K(8),
        K(9),          K(0),          K(F1),        K(F2),        K(F3),
        K(F4),         K(F5),         K(F6),        K(F7),        K(F8),
        K(F9),         K(F10),        K(F11),       K(F12),       K(VOLUMEUP),
        K(VOLUMEDOWN), K(MUTE),       K(PLAYPAUSE), K(NEXTSONG),  K(PREVIOUSSONG),
};
#undef K

std::string Upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

std::string Trim(const std::string& s) {
    size_t b = s.find_first_not_of(" \t\r");
    if (b == std::string::npos) return "";
    size_t e = s.find_last_not_of(" \t\r");
    return s.substr(b, e - b + 1);
}

int InputFromName(const std::string& name) {
    static const char* const names[kInputCount] = {"A", "B", "C", "WHEEL_PRESS", "WHEEL_UP", "WHEEL_DOWN"};
    for (int i = 0; i < kInputCount; i++) {
        if (name == names[i]) return i;
    }
    return -1;
}

}  // namespace

KeyMap DefaultKeyMap() {
    KeyMap m;
    m.keys = {KEY_LEFT, KEY_RIGHT, -1, KEY_ESC, KEY_UP, KEY_DOWN};
    return m;
}

int KeyCodeFromName(const std::string& name) {
    std::string n = Upper(name);
    if (n.rfind("KEY_", 0) == 0) n = n.substr(4);
    for (const KeyName& k : kKeyNames) {
        if (n == k.name) return k.code;
    }
    return -1;
}

std::string KeyNameFromCode(int code) {
    for (const KeyName& k : kKeyNames) {
        if (k.code == code) return std::string("KEY_") + k.name;
    }
    return "KEY_" + std::to_string(code);
}

KeyMapResult ParseKeyMapConfig(std::istream& in) {
    KeyMapResult result{DefaultKeyMap(), {}};
    std::string raw;
    int lineNo = 0;
    while (std::getline(in, raw)) {
        lineNo++;
        const size_t hash = raw.find('#');
        const std::string line = Trim(hash == std::string::npos ? raw : raw.substr(0, hash));
        if (line.empty()) continue;
        const std::string where = "line " + std::to_string(lineNo) + ": ";
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            result.errors.push_back(where + "expected INPUT = KEY");
            continue;
        }
        const std::string inputName = Upper(Trim(line.substr(0, eq)));
        const std::string keyName = Trim(line.substr(eq + 1));
        const int input = InputFromName(inputName);
        if (input < 0) {
            result.errors.push_back(where + "unknown input " + inputName);
            continue;
        }
        if (Upper(keyName) == "NONE") {
            result.map.keys[input] = -1;
            continue;
        }
        const int code = KeyCodeFromName(keyName);
        if (code < 0) {
            result.errors.push_back(where + "unknown key " + keyName);
            continue;
        }
        result.map.keys[input] = code;
    }
    return result;
}

std::vector<KeyEvent> InputTranslator::Update(const DeviceState& state) {
    std::vector<KeyEvent> events;
    if (!has_previous_) {
        has_previous_ = true;
        previous_ = state;
        return events;
    }

    static const uint8_t kBits[4] = {TAMA_HID_BTN_A, TAMA_HID_BTN_B, TAMA_HID_BTN_C, TAMA_HID_BTN_WHEEL};
    for (int i = 0; i < 4; i++) {
        const bool down = state.buttons & kBits[i];
        const bool was = pressed_ & kBits[i];
        if (down == was) continue;
        if (down)
            pressed_ |= kBits[i];
        else
            pressed_ &= static_cast<uint8_t>(~kBits[i]);
        if (map_.keys[i] >= 0) events.push_back({map_.keys[i], down});
    }

    const int delta = static_cast<int8_t>(static_cast<uint8_t>(state.wheel - previous_.wheel));
    const int wheel_direction = delta > 0 ? 1 : -1;
    if (wheel_pressed_ >= 0 && (delta == 0 || wheel_direction != wheel_direction_)) {
        events.push_back({wheel_pressed_, false});
        wheel_pressed_ = -1;
        wheel_direction_ = 0;
    }
    if (delta != 0 && wheel_pressed_ < 0) {
        const int key = map_.keys[delta > 0 ? kInputWheelUp : kInputWheelDown];
        if (key >= 0) {
            events.push_back({key, true});
            wheel_pressed_ = key;
            wheel_direction_ = wheel_direction;
        }
    }
    previous_ = state;
    return events;
}

std::vector<KeyEvent> InputTranslator::ReleaseAll() {
    std::vector<KeyEvent> events;
    static const uint8_t kBits[4] = {TAMA_HID_BTN_A, TAMA_HID_BTN_B, TAMA_HID_BTN_C, TAMA_HID_BTN_WHEEL};
    for (int i = 0; i < 4; i++) {
        if ((pressed_ & kBits[i]) && map_.keys[i] >= 0) events.push_back({map_.keys[i], false});
    }
    pressed_ = 0;
    if (wheel_pressed_ >= 0) {
        events.push_back({wheel_pressed_, false});
        wheel_pressed_ = -1;
        wheel_direction_ = 0;
    }
    return events;
}

}  // namespace tama_hid
