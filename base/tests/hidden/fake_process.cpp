#include "fake_process.hpp"

#include "ol_loader/log.hpp"

#include <algorithm>
#include <cstring>

/* The game is this program, and hides its code as the console does. */

using namespace ol::loader;

FakeProcess fakeProcess;

void Process::lookAtCode() {
    std::array<uint8_t, 0x100> sample;
    codeReadState_ = fakeProcess.forcedHeaderRead.value_or(ReadState::InvalidRange);
    if (!fakeProcess.forcedHeaderRead) {
        codeReadState_ = probeRead(base(), sample, ReadKind::Code);
    }
    const auto mapping = std::ranges::find(fakeProcess.memory, base(), &MemoryRange::start);
    hidesCode_ =
        isRestrictedCodeSample(codeReadState_, mapping != fakeProcess.memory.end() && mapping->protection == 4);
}

ReadState Process::probeRead(uint64_t address, std::span<uint8_t> out, ReadKind kind) const {
    return probeReadBytes(address, out, kind,
                          [this](uint64_t at, std::span<uint8_t> bytes) { return readBytes(at, bytes); });
}

bool Process::readBytes(uint64_t address, std::span<uint8_t> out) const {
    fakeProcess.reads++;
    if (address == fakeProcess.refusedAddress) {
        return false;
    }
    constexpr int runnable = 4;
    const bool isCode = std::ranges::any_of(fakeProcess.memory, [address](const MemoryRange &range) {
        return address >= range.start && address < range.end && (range.protection & runnable) != 0;
    });
    if (!isCode) {
        std::memcpy(out.data(), reinterpret_cast<const void *>(address), out.size());
    } else if (fakeProcess.partialHeaderCopy && address == fakeProcess.base) {
        /* Model a successful incomplete debugger copy without reading the protected host mapping. */
        std::ranges::fill(out.first(out.size() / 2), 0x90);
    }
    return true;
}

uint64_t Process::readPointer(uint64_t address) const {
    return read<uint64_t>(address).value_or(0);
}

bool Process::write(uint64_t address, Bytes bytes) const {
    std::memcpy(reinterpret_cast<void *>(address), bytes.data(), bytes.size());
    return true;
}

bool Process::writeVerified(uint64_t address, Bytes bytes) const {
    return write(address, bytes);
}

bool Process::patch(uint64_t /*address*/, Bytes /*bytes*/) const {
    return false;
}

bool Process::replaceAddress(uint64_t place, uint64_t before, uint64_t after) const {
    fakeProcess.slotWrites++;
    return fakeProcess.slotWrites != fakeProcess.failingSlotWrite && read<uint64_t>(place) == before &&
           write(place, bytesOf(after));
}

bool Process::makeRunnable(uint64_t /*address*/, size_t /*size*/) const {
    return true;
}

std::vector<MemoryRange> Process::memory() const {
    return fakeProcess.memory;
}

uint64_t Process::base() const {
    return fakeProcess.base;
}

uint64_t Process::libraryFunction(const char * /*library*/, const char * /*name*/, const char * /*nid*/) const {
    return 0;
}

bool ol::loader::gainDebuggerRights() {
    return true;
}

std::optional<RunningTitle> ol::loader::findRunningTitle(const char *const * /*titleIds*/) {
    return RunningTitle{.process = Process(1), .title = fakeProcess.title};
}

std::optional<std::string> ol::loader::installedVersion(const std::string & /*title*/) {
    return fakeProcess.version.empty() ? std::nullopt : std::optional(fakeProcess.version);
}

void ol::loader::detail::logLine(const char * /*line*/) {}
