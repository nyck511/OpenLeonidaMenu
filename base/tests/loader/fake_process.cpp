#include "fake_process.hpp"

#include "ol_loader/log.hpp"
#include "ol_loader/process.hpp"

#include <cstring>

/* The game is this program. */

using namespace ol::loader;

std::function<bool(uint64_t, std::span<uint8_t>)> fake_process::read;
std::function<void(const char *)> fake_process::log;
std::optional<ReadState> fake_process::forcedReadState;
ReadState fake_process::headerReadState = ReadState::Verified;

void Process::lookAtCode() {
    codeReadState_ = fake_process::headerReadState;
    hidesCode_ = false;
}

std::vector<MemoryRange> Process::memory() const {
    return {};
}

bool Process::readBytes(uint64_t address, std::span<uint8_t> out) const {
    if (fake_process::read) {
        return fake_process::read(address, out);
    }
    std::memcpy(out.data(), reinterpret_cast<const void *>(address), out.size());
    return true;
}

ReadState Process::probeRead(uint64_t address, std::span<uint8_t> out, ReadKind kind) const {
    if (fake_process::forcedReadState && *fake_process::forcedReadState != ReadState::Verified) {
        return *fake_process::forcedReadState;
    }
    return probeReadBytes(address, out, kind,
                          [this](uint64_t at, std::span<uint8_t> bytes) { return readBytes(at, bytes); });
}

bool Process::write(uint64_t address, Bytes bytes) const {
    std::memcpy(reinterpret_cast<void *>(address), bytes.data(), bytes.size());
    return true;
}

bool Process::writeVerified(uint64_t address, Bytes bytes) const {
    return write(address, bytes);
}

bool Process::patch(uint64_t address, Bytes bytes) const {
    return write(address, bytes);
}

void ol::loader::detail::logLine(const char *line) {
    if (fake_process::log) {
        fake_process::log(line);
    }
}
