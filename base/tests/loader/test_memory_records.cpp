#include "check.hpp"
#include "ol_loader/memory_records.hpp"

#include <array>
#include <cstring>
#include <limits>
#include <vector>

using namespace ol::loader;

namespace {
constexpr MemoryRecordLayout layout = {.size = 0, .start = 8, .end = 16};

std::vector<uint8_t> record(int32_t declared, uint64_t start, uint64_t end, size_t bytes = 24) {
    std::vector<uint8_t> out(bytes);
    if (bytes >= 24) {
        std::memcpy(out.data(), &declared, sizeof declared);
        std::memcpy(out.data() + 8, &start, sizeof start);
        std::memcpy(out.data() + 16, &end, sizeof end);
    }
    return out;
}
} // namespace

TEST(parsesVariableLengthMemoryRecordsAtUnalignedBoundaries) {
    auto bytes = record(25, 0x1000, 0x2000, 25);
    const auto next = record(24, 0x3000, 0x4000);
    bytes.insert(bytes.end(), next.begin(), next.end());
    const auto ranges = parseMemoryRanges(bytes, layout);
    CHECK(ranges.has_value());
    if (ranges) {
        CHECK_EQUAL(ranges->size(), 2U);
        CHECK_EQUAL((*ranges)[0].start, 0x1000U);
        CHECK_EQUAL((*ranges)[1].end, 0x4000U);
    }
}

TEST(rejectsInvalidMemoryRecordLengthsWithoutTrustingAnyPrefix) {
    const auto good = record(24, 0x1000, 0x2000);
    for (int32_t declared : {int32_t{-1}, int32_t{0}, int32_t{23}, int32_t{25}, std::numeric_limits<int32_t>::max()}) {
        auto malformed = record(declared, 0x3000, 0x4000);
        CHECK(!parseMemoryRanges(malformed, layout));
        auto withPrefix = good;
        withPrefix.insert(withPrefix.end(), malformed.begin(), malformed.end());
        CHECK(!parseMemoryRanges(withPrefix, layout));
    }
    for (size_t size = 0; size < good.size(); size++) {
        CHECK(!parseMemoryRanges(std::span(good).first(size), layout));
        auto truncated = good;
        truncated.insert(truncated.end(), good.begin(), good.begin() + static_cast<ptrdiff_t>(size + 1));
        if (size + 1 < good.size()) {
            CHECK(!parseMemoryRanges(truncated, layout));
        }
    }
}

TEST(rejectsInvalidMemoryRangesAndLayoutOffsets) {
    CHECK(!parseMemoryRanges(record(24, 0x2000, 0x2000), layout));
    CHECK(!parseMemoryRanges(record(24, 0x3000, 0x2000), layout));
    const auto good = record(24, 0x1000, 0x2000);
    constexpr size_t huge = std::numeric_limits<size_t>::max();
    CHECK(!parseMemoryRanges(good, {.size = huge, .start = 8, .end = 16}));
    CHECK(!parseMemoryRanges(good, {.size = 0, .start = huge, .end = 16}));
    CHECK(!parseMemoryRanges(good, {.size = 0, .start = 8, .end = huge}));
}

TEST(memoryMapParserCopiesProtectionWithoutUnalignedTypedAccess) {
    auto bytes = record(29, 0x1000, 0x2000, 29);
    const int32_t protection = 4;
    std::memcpy(bytes.data() + 24, &protection, sizeof protection);
    const MemoryRecordLayout protectedLayout = {.size = 0, .start = 8, .end = 16, .protection = 24};
    const auto ranges = parseMemoryRanges(bytes, protectedLayout);
    CHECK(ranges.has_value());
    if (ranges) {
        CHECK_EQUAL((*ranges)[0].protection, 4);
    }
    CHECK(!parseMemoryRanges(std::span(bytes).first(27), protectedLayout));
    CHECK(!parseMemoryRanges(bytes,
                             {.size = 0, .start = 8, .end = 16, .protection = std::numeric_limits<size_t>::max()}));
}
