#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

#include "ol_loader/verify.hpp"

namespace ol::loader {

/* Offsets are supplied by the platform header; records may have variable sizes and unaligned starts. */
struct MemoryRecordLayout {
    size_t size;
    size_t start;
    size_t end;
    std::optional<size_t> protection = std::nullopt;
};

inline std::optional<std::vector<MemoryRange>> parseMemoryRanges(std::span<const uint8_t> bytes,
                                                                 MemoryRecordLayout layout) {
    if (layout.size > bytes.size() || sizeof(int32_t) > bytes.size() - layout.size || layout.start > bytes.size() ||
        sizeof(uint64_t) > bytes.size() - layout.start || layout.end > bytes.size() ||
        sizeof(uint64_t) > bytes.size() - layout.end) {
        return std::nullopt;
    }
    if (layout.protection &&
        (*layout.protection > bytes.size() || sizeof(int32_t) > bytes.size() - *layout.protection)) {
        return std::nullopt;
    }
    const size_t needed =
        std::max({layout.size + sizeof(int32_t), layout.start + sizeof(uint64_t), layout.end + sizeof(uint64_t),
                  layout.protection ? *layout.protection + sizeof(int32_t) : size_t{0}});
    std::vector<MemoryRange> ranges;
    for (size_t at = 0; at < bytes.size();) {
        const size_t left = bytes.size() - at;
        if (left < needed) {
            return std::nullopt;
        }
        int32_t declared = 0;
        std::memcpy(&declared, bytes.data() + at + layout.size, sizeof declared);
        if (declared < 0 || static_cast<size_t>(declared) < needed || static_cast<size_t>(declared) > left) {
            return std::nullopt;
        }
        MemoryRange range;
        std::memcpy(&range.start, bytes.data() + at + layout.start, sizeof range.start);
        std::memcpy(&range.end, bytes.data() + at + layout.end, sizeof range.end);
        if (layout.protection) {
            int32_t protection = 0;
            std::memcpy(&protection, bytes.data() + at + *layout.protection, sizeof protection);
            range.protection = protection;
        }
        if (range.start >= range.end) {
            return std::nullopt;
        }
        ranges.push_back(range);
        at += static_cast<size_t>(declared);
    }
    return ranges;
}

} // namespace ol::loader
