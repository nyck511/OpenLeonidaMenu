#pragma once

#include "ol_loader/process.hpp"

#include <string>
#include <vector>

/* What the fake process says about itself. */
struct FakeProcess {
    std::vector<ol::loader::MemoryRange> memory;
    std::string title;
    std::string version;
    uint64_t base = 0;
    int reads = 0;
    bool partialHeaderCopy = false;
    uint64_t refusedAddress = 0;
    std::optional<ol::loader::ReadState> forcedHeaderRead;
    int slotWrites = 0;
    int failingSlotWrite = 0; /* counts from 1 */
};
extern FakeProcess fakeProcess;
