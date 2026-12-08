#include <gtest/gtest.h>

#include <pty.h>
#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <sstream>
#include <string>
#include <thread>

#include "tama_hid_protocol.h"
#include "tama_keymap.h"
#include "tama_loader.h"
#include "tama_pdlo.h"
#include "tama_protocol.h"
#include "tama_serial.h"
#include "tama_sha256.h"

using namespace tama_hid;

namespace {

std::string Hex(const std::array<uint8_t, 32>& a) {
    std::string s;
    char b[3];
    for (uint8_t v : a) {
        std::snprintf(b, sizeof b, "%02x", v);
        s += b;
    }
    return s;
}

std::vector<uint8_t> Frame(uint8_t buttons, uint8_t wheel) {
    return {TAMA_HID_SYNC, buttons, wheel, static_cast<uint8_t>(TAMA_HID_CHECKSUM(buttons, wheel))};
}

}  // namespace

TEST(Sha256, KnownVector) {
    const uint8_t abc[] = {'a', 'b', 'c'};
    EXPECT_EQ(Hex(Sha256(abc, 3)), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

// Expected values come from Paramix Studio's flash.js (buildPdlo, chunk).
TEST(Pdlo, MatchesParamixStudio) {
    std::vector<uint8_t> image(784);
    for (size_t i = 0; i < image.size(); i++) image[i] = static_cast<uint8_t>(i * 7 + 3);
    const std::vector<uint8_t> file = BuildPdlo(image);
    EXPECT_EQ(file.size(), 16u + kImageSize);
    EXPECT_EQ(Hex(Sha256(file.data(), file.size())), "7f1bae923dd8065c67c1487e874d4c12e561ffc1cd79dc1ff08095bed2ff3477");
}

TEST(Pdlo, ChunksMatchParamixStudio) {
    struct Case {
        size_t index, size;
        const char* hash;
    } cases[] = {
        {0, 4096, "e0123b30a934d978d8f1b38a59ce85be82feef7ccef7408d121afeaea045c6a9"},
        {5, 100, "2a90feb31966a5ab25441b6a21c49d1ded887a362725cd909c0b48c7d018f397"},
        {300, 1, "a6e598c41b1d5aeaa95db4ec21a54267491eae43e20132a1fd1e0d61e9e08ca0"},
    };
    for (const Case& c : cases) {
        std::vector<uint8_t> payload(c.size);
        for (size_t k = 0; k < c.size; k++) payload[k] = static_cast<uint8_t>(k * 13 + c.index);
        const auto chunk = BuildChunk(c.index, payload.data(), payload.size());
        EXPECT_EQ(Hex(Sha256(chunk.data(), chunk.size())), c.hash) << "chunk " << c.index;
    }
}

TEST(FrameParser, ParsesResyncsAndSplits) {
    FrameParser parser;
    std::vector<uint8_t> bytes = {0x00, 0xA5, 0x02};  // garbage and a broken start
    for (uint8_t b : Frame(TAMA_HID_BTN_A, 3)) bytes.push_back(b);
    auto f = Frame(TAMA_HID_BTN_C, 9);
    f[3] ^= 1;  // bad checksum
    bytes.insert(bytes.end(), f.begin(), f.end());
    const auto good = Frame(TAMA_HID_BTN_B, 7);
    bytes.insert(bytes.end(), good.begin(), good.begin() + 2);

    auto out = parser.Feed(bytes.data(), bytes.size());
    ASSERT_EQ(out.size(), 1u);
    EXPECT_EQ(out[0].buttons, TAMA_HID_BTN_A);
    EXPECT_EQ(out[0].wheel, 3);

    out = parser.Feed(good.data() + 2, 2);
    ASSERT_EQ(out.size(), 1u);
    EXPECT_EQ(out[0].buttons, TAMA_HID_BTN_B);
    EXPECT_EQ(out[0].wheel, 7);
}

TEST(KeyMap, ParsesConfig) {
    std::istringstream in("# comment\na = key_space\nWHEEL_UP = NONE  # off\nC = KEY_X\nbogus = A\nB = KEY_NOPE\nnoequals\n");
    const KeyMapResult r = ParseKeyMapConfig(in);
    EXPECT_EQ(r.map.keys[kInputA], KeyCodeFromName("KEY_SPACE"));
    EXPECT_EQ(r.map.keys[kInputB], KeyCodeFromName("KEY_RIGHT"));
    EXPECT_EQ(r.map.keys[kInputWheelUp], -1);
    EXPECT_EQ(r.map.keys[kInputC], KeyCodeFromName("x"));
    EXPECT_EQ(r.map.keys[kInputWheelDown], DefaultKeyMap().keys[kInputWheelDown]);
    EXPECT_EQ(r.errors.size(), 3u);
    EXPECT_EQ(KeyNameFromCode(KeyCodeFromName("left")), "KEY_LEFT");
}

TEST(InputTranslator, ButtonsAndWheel) {
    const KeyMap map = DefaultKeyMap();
    InputTranslator t(map);
    EXPECT_TRUE(t.Update({0, 250}).empty());  // the first state is the baseline

    auto ev = t.Update({TAMA_HID_BTN_A, 250});
    ASSERT_EQ(ev.size(), 1u);
    EXPECT_EQ(ev[0].key, map.keys[kInputA]);
    EXPECT_TRUE(ev[0].pressed);
    EXPECT_TRUE(t.Update({TAMA_HID_BTN_A, 250}).empty());

    ev = t.Update({TAMA_HID_BTN_A, 252});  // +2 across the u8 counter's wrap is not involved here
    ASSERT_EQ(ev.size(), 1u);
    EXPECT_EQ(ev[0].key, map.keys[kInputWheelUp]);
    EXPECT_TRUE(ev[0].pressed);

    ev = t.Update({TAMA_HID_BTN_A, 252});
    ASSERT_EQ(ev.size(), 1u);
    EXPECT_EQ(ev[0].key, map.keys[kInputWheelUp]);
    EXPECT_FALSE(ev[0].pressed);

    ev = t.Update({TAMA_HID_BTN_A, 251});  // -1
    ASSERT_EQ(ev.size(), 1u);
    EXPECT_EQ(ev[0].key, map.keys[kInputWheelDown]);
    EXPECT_TRUE(ev[0].pressed);

    ev = t.Update({TAMA_HID_BTN_A, 1});  // 251 -> 1 wraps to +6
    ASSERT_EQ(ev.size(), 2u);
    EXPECT_EQ(ev[0].key, map.keys[kInputWheelDown]);
    EXPECT_FALSE(ev[0].pressed);
    EXPECT_EQ(ev[1].key, map.keys[kInputWheelUp]);
    EXPECT_TRUE(ev[1].pressed);

    ev = t.ReleaseAll();
    ASSERT_EQ(ev.size(), 2u);
    EXPECT_FALSE(ev[0].pressed);
    EXPECT_EQ(ev[1].key, map.keys[kInputWheelUp]);
    EXPECT_FALSE(ev[1].pressed);
}

TEST(InputTranslator, FirstButtonStateIsOnlyBaseline) {
    const KeyMap map = DefaultKeyMap();
    InputTranslator t(map);
    EXPECT_TRUE(t.Update({TAMA_HID_BTN_A, 0}).empty());
    EXPECT_TRUE(t.Update({0, 0}).empty());

    const auto ev = t.Update({TAMA_HID_BTN_A, 0});
    ASSERT_EQ(ev.size(), 1u);
    EXPECT_EQ(ev[0].key, map.keys[kInputA]);
    EXPECT_TRUE(ev[0].pressed);
}

namespace {

// A fake device on a pty: answers the probe and the chunk transfer. nak_first makes it refuse the first chunk once.
void RunFakeDevice(int fd, bool nak_first, bool cancel, std::atomic<size_t>* received) {
    std::string line;
    auto readLine = [&]() {
        line.clear();
        char c;
        while (read(fd, &c, 1) == 1) {
            if (c == '\n') return true;
            if (c != '\r') line += c;
        }
        return false;
    };
    auto say = [&](const std::string& s) {
        const std::string t = s + "\r\n";
        (void)!write(fd, t.data(), t.size());
    };
    size_t total = 0;
    while (readLine()) {
        if (line == "ECHO REQ") say("ECHO REP");
        if (line.rfind("PKT ", 0) == 0) {
            total = std::stoul(line.substr(4));
            say("ACK");
            break;
        }
    }
    size_t index = 0;
    bool naked = false;
    while (index * kChunkSize < total) {
        const size_t size = std::min(kChunkSize, total - index * kChunkSize);
        size_t need = 4 + 12 + size, got = 0;
        char buf[8192];
        while (got < need) {
            ssize_t n = read(fd, buf, std::min(need - got, sizeof buf));
            if (n <= 0) return;
            got += static_cast<size_t>(n);
        }
        if (cancel) {
            say("CAN");
            return;
        }
        if (nak_first && !naked) {
            naked = true;
            say("NAK");
            continue;
        }
        *received += size;
        index++;
        say("ACK");
    }
}

void RunLoaderCase(bool nak_first, bool cancel, bool expect_ok) {
    int master = -1, slave = -1;
    char name[128];
    ASSERT_EQ(openpty(&master, &slave, name, nullptr, nullptr), 0);
    SerialPort port(name);
    std::atomic<size_t> received{0};
    std::thread dev(RunFakeDevice, master, nak_first, cancel, &received);

    EXPECT_TRUE(ProbeDownloadScreen(port));
    bool ok = true;
    try {
        LoadApp(port, std::vector<uint8_t>(784, 1));
    } catch (const std::runtime_error&) {
        ok = false;
    }
    EXPECT_EQ(ok, expect_ok);
    if (expect_ok) EXPECT_EQ(received.load(), 16u + kImageSize);
    close(slave);
    close(master);
    dev.join();
}

}  // namespace

TEST(Loader, TransfersAllChunks) { RunLoaderCase(false, false, true); }
TEST(Loader, ResendsAfterNak) { RunLoaderCase(true, false, true); }
TEST(Loader, FailsOnCancel) { RunLoaderCase(false, true, false); }
