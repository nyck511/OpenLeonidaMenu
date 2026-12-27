#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace ol::loader {

enum class ReadState { Verified, Refused, Unchanged, Unstable, ZeroData, InvalidRange };
enum class ReadKind { Code, Data };

inline constexpr size_t maxProbeReadSize = 1024;

constexpr const char *readStateName(ReadState state) {
    switch (state) {
    case ReadState::Verified:
        return "verified";
    case ReadState::Refused:
        return "refused";
    case ReadState::Unchanged:
        return "unchanged";
    case ReadState::Unstable:
        return "unstable";
    case ReadState::ZeroData:
        return "zero-data";
    case ReadState::InvalidRange:
        return "invalid-range";
    }
    return "unknown";
}

/* Reader returns true only when its memory-read API reports success. Two differently filled
 * destinations distinguish an actual copy from success without a copy, including a partial copy.
 * Matching samples establish only a stable read; they do not establish that code is the right code. */
template <typename Reader>
ReadState probeReadBytes(uint64_t address, std::span<uint8_t> out, ReadKind kind, Reader read) {
    if (out.empty() || out.size() > maxProbeReadSize || address > std::numeric_limits<uint64_t>::max() - out.size()) {
        return ReadState::InvalidRange;
    }

    constexpr uint8_t firstFill = 0x5a;
    constexpr uint8_t secondFill = 0xa5;
    std::array<uint8_t, maxProbeReadSize> firstStorage;
    std::array<uint8_t, maxProbeReadSize> secondStorage;
    const std::span<uint8_t> first(firstStorage.data(), out.size());
    const std::span<uint8_t> second(secondStorage.data(), out.size());
    std::ranges::fill(first, firstFill);
    std::ranges::fill(second, secondFill);
    if (!read(address, first) || !read(address, second)) {
        return ReadState::Refused;
    }
    for (size_t i = 0; i < out.size(); i++) {
        if (first[i] == firstFill && second[i] == secondFill) {
            return ReadState::Unchanged;
        }
    }
    if (!std::ranges::equal(first, second)) {
        return ReadState::Unstable;
    }
    if (kind == ReadKind::Code && std::ranges::all_of(first, [](uint8_t byte) { return byte == 0; })) {
        return ReadState::ZeroData;
    }
    std::ranges::copy(first, out.begin());
    return ReadState::Verified;
}

} // namespace ol::loader
