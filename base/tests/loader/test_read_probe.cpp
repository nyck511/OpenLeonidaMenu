#include "check.hpp"

#include "ol_loader/read_probe.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <vector>

using namespace ol::loader;

namespace {

constexpr uint64_t readAddress = 0x12345000;
constexpr std::array<uint8_t, 8> original = {0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc};

template <typename Reader> void rejectedRead(ReadState expected, Reader read) {
    auto out = original;
    CHECK_EQUAL(probeReadBytes(readAddress, out, ReadKind::Code, read), expected);
    CHECK(out == original);
}

} // namespace

TEST(probeReadCopiesOnlyVerifiedBytes) {
    constexpr std::array<uint8_t, 8> source = {0x5a, 0xa5, 0, 0xff, 1, 2, 3, 4};
    auto out = original;
    int calls = 0;
    const ReadState state =
        probeReadBytes(readAddress, out, ReadKind::Code, [&](uint64_t address, std::span<uint8_t> bytes) {
            CHECK_EQUAL(address, readAddress);
            CHECK_EQUAL(bytes.size(), source.size());
            CHECK(std::ranges::all_of(bytes, [&](uint8_t value) { return value == (calls == 0 ? 0x5a : 0xa5); }));
            std::ranges::copy(source, bytes.begin());
            calls++;
            return true;
        });
    CHECK_EQUAL(state, ReadState::Verified);
    CHECK_EQUAL(calls, 2);
    CHECK(out == source);
}

TEST(probeReadAcceptsActualBytesMatchingEitherFill) {
    for (const uint8_t value : {uint8_t{0x5a}, uint8_t{0xa5}}) {
        auto out = original;
        int calls = 0;
        CHECK_EQUAL(probeReadBytes(readAddress, out, ReadKind::Code,
                                   [&](uint64_t, std::span<uint8_t> bytes) {
                                       std::ranges::fill(bytes, value);
                                       calls++;
                                       return true;
                                   }),
                    ReadState::Verified);
        CHECK_EQUAL(calls, 2);
        CHECK(std::ranges::all_of(out, [&](uint8_t byte) { return byte == value; }));
    }
}

TEST(probeReadRejectsFirstRefusedReadWithoutRetry) {
    int calls = 0;
    rejectedRead(ReadState::Refused, [&](uint64_t, std::span<uint8_t> bytes) {
        calls++;
        std::ranges::fill(bytes, 0x11);
        return false;
    });
    CHECK_EQUAL(calls, 1);
}

TEST(probeReadRejectsSecondRefusedRead) {
    int calls = 0;
    rejectedRead(ReadState::Refused, [&](uint64_t, std::span<uint8_t> bytes) {
        calls++;
        std::ranges::fill(bytes, 0x11);
        return calls == 1;
    });
    CHECK_EQUAL(calls, 2);
}

TEST(probeReadDetectsSuccessWithoutAnyCopy) {
    int calls = 0;
    rejectedRead(ReadState::Unchanged, [&](uint64_t, std::span<uint8_t>) {
        calls++;
        return true;
    });
    CHECK_EQUAL(calls, 2);
}

TEST(probeReadDetectsSuccessWithAnIncompleteCopy) {
    int calls = 0;
    rejectedRead(ReadState::PartialCopy, [&](uint64_t, std::span<uint8_t> bytes) {
        calls++;
        std::ranges::fill(bytes.first(bytes.size() - 1), 0x11);
        return true;
    });
    CHECK_EQUAL(calls, 2);
}

TEST(probeReadDetectsCopiesThatDisagree) {
    int calls = 0;
    rejectedRead(ReadState::Unstable, [&](uint64_t, std::span<uint8_t> bytes) {
        calls++;
        std::ranges::fill(bytes, 0x11);
        bytes.back() = static_cast<uint8_t>(calls);
        return true;
    });
    CHECK_EQUAL(calls, 2);
}

TEST(probeReadRejectsAnAllZeroCodeSample) {
    int calls = 0;
    rejectedRead(ReadState::ZeroData, [&](uint64_t, std::span<uint8_t> bytes) {
        calls++;
        std::ranges::fill(bytes, 0);
        return true;
    });
    CHECK_EQUAL(calls, 2);
}

TEST(probeReadAcceptsAnAllZeroDataSample) {
    auto out = original;
    int calls = 0;
    CHECK_EQUAL(probeReadBytes(readAddress, out, ReadKind::Data,
                               [&](uint64_t, std::span<uint8_t> bytes) {
                                   calls++;
                                   std::ranges::fill(bytes, 0);
                                   return true;
                               }),
                ReadState::Verified);
    CHECK_EQUAL(calls, 2);
    CHECK(std::ranges::all_of(out, [](uint8_t byte) { return byte == 0; }));
}

TEST(probeReadRejectsInvalidRangesBeforeCallingTheReader) {
    int calls = 0;
    const auto read = [&](uint64_t, std::span<uint8_t>) {
        calls++;
        return true;
    };
    CHECK_EQUAL(probeReadBytes(readAddress, {}, ReadKind::Data, read), ReadState::InvalidRange);

    std::vector<uint8_t> tooLarge(maxProbeReadSize + 1, 0xcc);
    CHECK_EQUAL(probeReadBytes(readAddress, tooLarge, ReadKind::Data, read), ReadState::InvalidRange);
    CHECK(std::ranges::all_of(tooLarge, [](uint8_t byte) { return byte == 0xcc; }));

    auto out = original;
    CHECK_EQUAL(probeReadBytes(std::numeric_limits<uint64_t>::max() - 3, out, ReadKind::Data, read),
                ReadState::InvalidRange);
    CHECK(out == original);
    CHECK_EQUAL(calls, 0);
}

TEST(probeReadAcceptsTheMaximumBoundedRead) {
    std::array<uint8_t, maxProbeReadSize> out;
    int calls = 0;
    CHECK_EQUAL(probeReadBytes(readAddress, out, ReadKind::Code,
                               [&](uint64_t, std::span<uint8_t> bytes) {
                                   calls++;
                                   CHECK_EQUAL(bytes.size(), maxProbeReadSize);
                                   std::ranges::fill(bytes, 0x90);
                                   return true;
                               }),
                ReadState::Verified);
    CHECK_EQUAL(calls, 2);
    CHECK(std::ranges::all_of(out, [](uint8_t byte) { return byte == 0x90; }));
}

TEST(probeReadStatesHaveDiagnosticNames) {
    CHECK_EQUAL(readStateName(ReadState::Verified), "verified");
    CHECK_EQUAL(readStateName(ReadState::Refused), "refused");
    CHECK_EQUAL(readStateName(ReadState::Unchanged), "unchanged");
    CHECK_EQUAL(readStateName(ReadState::PartialCopy), "partial-copy");
    CHECK_EQUAL(readStateName(ReadState::Unstable), "unstable");
    CHECK_EQUAL(readStateName(ReadState::ZeroData), "zero-data");
    CHECK_EQUAL(readStateName(ReadState::InvalidRange), "invalid-range");
}

TEST(restrictedCodeClassificationRequiresBothCopyEvidenceAndAnExecuteOnlyMapping) {
    for (ReadState state : {ReadState::Verified, ReadState::Refused, ReadState::PartialCopy, ReadState::Unstable,
                            ReadState::InvalidRange}) {
        CHECK(!isRestrictedCodeSample(state, true));
        CHECK(!isRestrictedCodeSample(state, false));
    }
    for (ReadState state : {ReadState::Unchanged, ReadState::ZeroData}) {
        CHECK(isRestrictedCodeSample(state, true));
        CHECK(!isRestrictedCodeSample(state, false));
    }
}

TEST(probeReadDistinguishesUntouchedFirstByteFromAWhollyUnchangedCopy) {
    int calls = 0;
    rejectedRead(ReadState::PartialCopy, [&](uint64_t, std::span<uint8_t> bytes) {
        calls++;
        std::ranges::fill(bytes.subspan(1), 0x11);
        return true;
    });
    CHECK_EQUAL(calls, 2);
}

TEST(probeReadReportsPartialCopyBeforeDisagreeingTouchedBytes) {
    int calls = 0;
    rejectedRead(ReadState::PartialCopy, [&](uint64_t, std::span<uint8_t> bytes) {
        calls++;
        std::ranges::fill(bytes.subspan(1), static_cast<uint8_t>(calls));
        return true;
    });
    CHECK_EQUAL(calls, 2);
}

TEST(probeReadDetectsNoncontiguousUntouchedPositions) {
    rejectedRead(ReadState::PartialCopy, [&](uint64_t, std::span<uint8_t> bytes) {
        for (size_t i = 0; i < bytes.size(); i++) {
            if (i != 1 && i != bytes.size() - 2) {
                bytes[i] = 0x11;
            }
        }
        return true;
    });
}
