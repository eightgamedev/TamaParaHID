/*
 * Loading a program into the Paradise's RAM through its download screen, as implemented by
 * Paramix Studio (mameise, GPL-3.0-or-later): src/flash.js, probe() and loadApp().
 */
#include "tama_loader.h"

#include <chrono>
#include <deque>
#include <stdexcept>
#include <string>
#include <thread>

#include "tama_pdlo.h"

namespace tama_hid {
namespace {

using Clock = std::chrono::steady_clock;

// Text lines of the device (ACK, ENQ, NAK, CAN, ECHO REP). Anything that is not printable ends the line.
class LineReader {
public:
    explicit LineReader(SerialPort& port) : port_(port) {}

    void Clear() {
        lines_.clear();
        current_.clear();
        port_.DiscardInput();
    }

    bool Wait(int timeout_ms, std::string* line) {
        const auto end = Clock::now() + std::chrono::milliseconds(timeout_ms);
        for (;;) {
            if (!lines_.empty()) {
                *line = lines_.front();
                lines_.pop_front();
                return true;
            }
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - Clock::now()).count();
            if (left <= 0) return false;
            uint8_t buf[256];
            const size_t n = port_.Read(buf, sizeof buf, static_cast<int>(left < 100 ? left : 100));
            for (size_t i = 0; i < n; i++) Feed(buf[i]);
        }
    }

private:
    void Feed(uint8_t b) {
        if (b == '\n') {
            if (!current_.empty()) lines_.push_back(current_);
            current_.clear();
        } else if (b != '\r') {
            if (current_.size() < 200 && b >= 32 && b < 127) {
                current_.push_back(static_cast<char>(b));
            } else {
                current_.clear();
            }
        }
    }

    SerialPort& port_;
    std::deque<std::string> lines_;
    std::string current_;
};

void WriteLine(SerialPort& port, const std::string& text) {
    const std::string line = text + "\r\n";
    port.Write(reinterpret_cast<const uint8_t*>(line.data()), line.size());
}

}  // namespace

bool ProbeDownloadScreen(SerialPort& port) {
    LineReader reader(port);
    // some adapters lose the first bytes after opening: end the line first, three tries
    for (int attempt = 0; attempt < 3; attempt++) {
        WriteLine(port, "");
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        reader.Clear();
        WriteLine(port, "ECHO REQ");
        const auto end = Clock::now() + std::chrono::milliseconds(2000);
        std::string line;
        while (reader.Wait(static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(end - Clock::now()).count()), &line)) {
            if (line.find("ECHO REP") != std::string::npos) return true;
        }
    }
    return false;
}

void LoadApp(SerialPort& port, const std::vector<uint8_t>& image,
             const std::function<void(size_t, size_t)>& progress) {
    const std::vector<uint8_t> file = BuildPdlo(image);
    LineReader reader(port);
    reader.Clear();
    WriteLine(port, "PKT " + std::to_string(file.size()));

    std::string line;
    if (!reader.Wait(4000, &line) || line.rfind("ACK", 0) != 0) {
        throw std::runtime_error("the device does not answer. Is it on the download screen?");
    }

    size_t index = 0;
    int guard = 0;
    while (index * kChunkSize < file.size()) {
        if (++guard > 200) throw std::runtime_error("too many repeats while loading");
        const size_t offset = index * kChunkSize;
        const size_t size = std::min(kChunkSize, file.size() - offset);
        const std::vector<uint8_t> chunk = BuildChunk(index, file.data() + offset, size);
        port.Write(chunk.data(), chunk.size());

        if (!reader.Wait(6000, &line)) throw std::runtime_error("no answer from the device while loading");
        if (line.rfind("ACK", 0) == 0) {
            index++;
            if (progress) progress(std::min(index * kChunkSize, file.size()), file.size());
        } else if (line.rfind("ENQ", 0) == 0) {
            // the device asks for a chunk again
            try {
                index = static_cast<size_t>(std::stoul(line.substr(3)));
            } catch (const std::exception&) {
            }
        } else if (line.rfind("NAK", 0) == 0) {
            // the same chunk again
        } else if (line.rfind("CAN", 0) == 0) {
            throw std::runtime_error("the device cancelled loading");
        } else {
            throw std::runtime_error("unexpected answer: " + line);
        }
    }
}

}  // namespace tama_hid
