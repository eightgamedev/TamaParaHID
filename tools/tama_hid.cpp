#include <csignal>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "tama_keymap.h"
#include "tama_loader.h"
#include "tama_protocol.h"
#include "tama_serial.h"
#include "tama_uinput.h"

#ifndef TAMA_HID_DEFAULT_CONFIG
#define TAMA_HID_DEFAULT_CONFIG "config/tama_hid.conf"
#endif

namespace {

volatile std::sig_atomic_t g_stop = 0;
void OnSignal(int) { g_stop = 1; }

void Usage() {
    std::cout << "usage: tama_hid [--port DEV] [--config FILE] [--load FIRMWARE.bin] [--dry-run]\n"
                 "  --port DEV      serial port (default /dev/ttyUSB0)\n"
                 "  --config FILE   key mapping (default " TAMA_HID_DEFAULT_CONFIG ")\n"
                 "  --load FILE     load the firmware into the device first (device must be on the download screen)\n"
                 "  --dry-run       print the key events instead of creating a virtual keyboard\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string port = "/dev/ttyUSB0";
    std::string config = TAMA_HID_DEFAULT_CONFIG;
    std::string firmware;
    bool dryRun = false;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        const bool hasValue = i + 1 < argc;
        if (a == "--port" && hasValue) port = argv[++i];
        else if (a == "--config" && hasValue) config = argv[++i];
        else if (a == "--load" && hasValue) firmware = argv[++i];
        else if (a == "--dry-run") dryRun = true;
        else if (a == "--help" || a == "-h") { Usage(); return 0; }
        else { Usage(); return 2; }
    }

    try {
        tama_hid::KeyMap map = tama_hid::DefaultKeyMap();
        std::ifstream cfg(config);
        if (cfg) {
            tama_hid::KeyMapResult r = tama_hid::ParseKeyMapConfig(cfg);
            for (const std::string& e : r.errors) std::cerr << config << ": " << e << "\n";
            if (!r.errors.empty()) return 1;
            map = r.map;
        } else {
            std::cerr << "config not found (" << config << "), using the default mapping\n";
        }

        struct sigaction sa{};
        sa.sa_handler = OnSignal;
        sigaction(SIGINT, &sa, nullptr);
        sigaction(SIGTERM, &sa, nullptr);

        tama_hid::SerialPort serial(port);

        if (!firmware.empty()) {
            std::ifstream f(firmware, std::ios::binary);
            if (!f) throw std::runtime_error("cannot read " + firmware);
            std::vector<uint8_t> image((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
            if (!tama_hid::ProbeDownloadScreen(serial)) {
                throw std::runtime_error("no answer. Put the device on the download screen (Planet, A, Connect, Download, Download)");
            }
            tama_hid::LoadApp(serial, image, [](size_t done, size_t total) {
                std::fprintf(stderr, "\rloading %zu/%zu", done, total);
            });
            std::fprintf(stderr, "\nloaded\n");
        }

        std::unique_ptr<tama_hid::UinputKeyboard> keyboard;
        if (!dryRun) {
            std::vector<int> keys;
            for (int k : map.keys) if (k >= 0) keys.push_back(k);
            keyboard = std::make_unique<tama_hid::UinputKeyboard>(keys);
        }

        tama_hid::FrameParser parser;
        tama_hid::InputTranslator translator(map);
        auto emit = [&](const std::vector<tama_hid::KeyEvent>& events) {
            for (const auto& e : events) {
                if (keyboard) keyboard->Send(e.key, e.pressed);
                else std::cout << tama_hid::KeyNameFromCode(e.key) << (e.pressed ? " down" : " up") << std::endl;
            }
        };

        std::cerr << "running (Ctrl+C to stop)\n";
        using Clock = std::chrono::steady_clock;
        auto lastFrame = Clock::now();
        bool warned = false;
        while (!g_stop) {
            uint8_t buf[256];
            const size_t n = serial.Read(buf, sizeof buf, 200);
            for (const auto& s : parser.Feed(buf, n)) {
                lastFrame = Clock::now();
                warned = false;
                emit(translator.Update(s));
            }
            if (!warned && Clock::now() - lastFrame > std::chrono::seconds(2)) {
                std::cerr << "no data from the device\n";
                warned = true;
            }
        }
        emit(translator.ReleaseAll());
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
