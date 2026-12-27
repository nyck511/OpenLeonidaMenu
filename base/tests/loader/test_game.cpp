#include "check.hpp"
#include "fake_process.hpp"

#include "ol_loader/game.hpp"
#include "ol_loader/verify.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

using namespace ol;
using namespace ol::loader;

namespace {

constexpr uint64_t mappedBase = 0x10400000;
constexpr size_t nativeOffset = 0x1000;
constexpr size_t stubOffset = 0x5000;
constexpr size_t slotOffset = 0x6000;

struct Runtime {
    bool debugger = true;
    bool running = true;
    std::optional<std::string> version = "01.003.001";
    std::string title = "AAAA00001";
    size_t baseQueries = 0;
};

Runtime runtime;

/* Reads only a bounded fake image, with optional denied ranges. No real process or console access. */
struct GameFixture {
    enum class NativeCopy { Complete, Nothing, Partial, Changing };
    NativeCopy nativeCopy = NativeCopy::Complete;
    size_t nativeReads = 0;
    std::vector<uint8_t> image = std::vector<uint8_t>(0x7000);
    std::vector<std::string> lines;
    uint64_t denied = 0;
    size_t reads = 0;

    GameFixture() {
        runtime = {};
        constexpr uint64_t uid = 0x1234;
        std::memcpy(image.data() + nativeOffset + 20, &uid, sizeof uid);
        const uint64_t loaded = 0x800123450;
        std::memcpy(image.data() + slotOffset, &loaded, sizeof loaded);
        const auto distance = static_cast<int32_t>(slotOffset - (stubOffset + sizeof(ImportStub)));
        image[stubOffset] = 0xff;
        image[stubOffset + 1] = 0x25;
        std::memcpy(image.data() + stubOffset + 2, &distance, sizeof distance);
        fake_process::read = [this](uint64_t address, std::span<uint8_t> out) {
            reads++;
            if ((denied != 0 && address <= denied && denied - address < out.size()) || address < mappedBase ||
                address - mappedBase > image.size() || out.size() > image.size() - (address - mappedBase)) {
                return false;
            }
            const bool isNative = address == mappedBase + nativeOffset;
            if (isNative) {
                nativeReads++;
                if (nativeCopy == NativeCopy::Nothing) {
                    return true;
                }
            }
            const size_t copied = isNative && nativeCopy == NativeCopy::Partial ? out.size() - 1 : out.size();
            std::memcpy(out.data(), image.data() + (address - mappedBase), copied);
            if (isNative && nativeCopy == NativeCopy::Changing) {
                out.back() = static_cast<uint8_t>(nativeReads);
            }
            return true;
        };
        fake_process::log = [this](const char *line) { lines.emplace_back(line); };
    }

    ~GameFixture() {
        fake_process::read = {};
        fake_process::forcedReadState = std::nullopt;
        fake_process::log = {};
    }

    bool logged(std::string_view wanted) const {
        return std::ranges::any_of(lines,
                                   [&](const std::string &line) { return line.find(wanted) != std::string::npos; });
    }
};

} // namespace

namespace ol::loader {
const char *const titleIds[] = {"AAAA00001", "BBBB00002", nullptr};
bool gainDebuggerRights() {
    return runtime.debugger;
}
std::optional<RunningTitle> findRunningTitle(const char *const *) {
    return runtime.running ? std::optional<RunningTitle>{{Process(42), runtime.title}} : std::nullopt;
}
std::optional<std::string> installedVersion(const std::string &) {
    return runtime.version;
}
uint64_t Process::base() const {
    runtime.baseQueries++;
    return mappedBase;
}
uint64_t Process::libraryFunction(const char *, const char *, const char *) const {
    return 0x800123450;
}
} // namespace ol::loader

TEST(acceptsOnlyFullyMatchingGameProbes) {
    GameFixture fixture;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::Ready);
    CHECK_EQUAL(check.nativeProbes.size(), 1U);
    CHECK(check.nativeProbes[0].state == ProbeState::Match);
    CHECK_EQUAL(check.nativeProbes[0].address, mappedBase + nativeOffset);
    CHECK(check.controllerStub.state == ProbeState::Match);
    CHECK(check.controllerSlot.state == ProbeState::Match);
    CHECK_EQUAL(fixture.nativeReads, 2U);
}

TEST(distinguishesReadableNativeMismatchFromFailedRead) {
    GameFixture fixture;
    std::fill(fixture.image.begin() + nativeOffset, fixture.image.begin() + nativeOffset + 0x3000, 0x90);
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.nativeProbes[0].state == ProbeState::Mismatch);
    CHECK(check.detail.find("1 mismatch, 0 unverified") != std::string::npos);
    logMismatches(check);
    CHECK(fixture.logged("at 0x10401000: readable MISMATCH"));
}

TEST(cachesFailedNativeReadWithoutRereadingForTheLog) {
    GameFixture fixture;
    fixture.denied = mappedBase + nativeOffset;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.nativeProbes[0].state == ProbeState::ReadFailed);
    CHECK_EQUAL(check.nativeProbes[0].readAddress, fixture.denied);
    CHECK_EQUAL(check.nativeProbes[0].readSize, 0x400U);
    CHECK(check.detail.find("0 mismatch, 1 unverified") != std::string::npos);
    const size_t reads = fixture.reads;
    fixture.denied = 0;
    logMismatches(check);
    CHECK_EQUAL(fixture.reads, reads);
    CHECK(fixture.logged("at 0x10401000: UNVERIFIED"));
    CHECK(!fixture.logged("readable MISMATCH"));
}

TEST(reportsTheFailedNativeChunkAfterSuccessfulReads) {
    GameFixture fixture;
    std::fill(fixture.image.begin() + nativeOffset, fixture.image.begin() + nativeOffset + 0x3000, 0x90);
    fixture.denied = mappedBase + nativeOffset + 0x400;
    const GameCheck check = checkGame();
    CHECK(check.nativeProbes[0].state == ProbeState::ReadFailed);
    CHECK_EQUAL(check.nativeProbes[0].readAddress, fixture.denied);
}

TEST(findsNativeUidAcrossReadChunks) {
    GameFixture fixture;
    std::fill(fixture.image.begin() + nativeOffset, fixture.image.begin() + nativeOffset + 0x3000, 0x90);
    constexpr uint64_t uid = 0x1234;
    std::memcpy(fixture.image.data() + nativeOffset + 0x3fc, &uid, sizeof uid);
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::Ready);
}

TEST(reportsUnreadableControllerStubSeparately) {
    GameFixture fixture;
    fixture.denied = mappedBase + stubOffset;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.controllerStub.state == ProbeState::ReadFailed);
    CHECK(check.controllerSlot.state == ProbeState::Match);
    CHECK(check.detail.find("controller stub UNVERIFIED, slot ok") != std::string::npos);
    logMismatches(check);
    CHECK(fixture.logged("controller stub at 0x10405000: UNVERIFIED"));
}

TEST(reportsUnreadableControllerSlotSeparately) {
    GameFixture fixture;
    fixture.denied = mappedBase + slotOffset;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.controllerStub.state == ProbeState::Match);
    CHECK(check.controllerSlot.state == ProbeState::ReadFailed);
    CHECK(check.detail.find("controller stub ok, slot UNVERIFIED") != std::string::npos);
    logMismatches(check);
    CHECK(fixture.logged("controller slot at 0x10406000: UNVERIFIED"));
}

TEST(keepsReadableControllerMismatchBlocked) {
    GameFixture fixture;
    fixture.image[stubOffset] = 0x90;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.controllerStub.state == ProbeState::Mismatch);
    CHECK(check.detail.find("controller stub MISMATCH") != std::string::npos);
}

TEST(keepsUnresolvedControllerSlotBlocked) {
    GameFixture fixture;
    const uint64_t unresolved = mappedBase + stubOffset + sizeof(ImportStub);
    std::memcpy(fixture.image.data() + slotOffset, &unresolved, sizeof unresolved);
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.controllerSlot.state == ProbeState::Mismatch);
}

TEST(unknownExactGameVersionNeverReadsMemory) {
    GameFixture fixture;
    runtime.version = "01.003.002";
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::Unsupported);
    CHECK(check.nativeProbes.empty());
    CHECK_EQUAL(fixture.reads, 0U);
}

TEST(unavailableGameOrDebuggerNeverReadsMemory) {
    GameFixture fixture;
    runtime.debugger = false;
    CHECK(checkGame().state == GameState::Missing);
    runtime.debugger = true;
    runtime.running = false;
    CHECK(checkGame().state == GameState::Missing);
    CHECK_EQUAL(fixture.reads, 0U);
}

TEST(blocksEveryUnverifiedCodeReadState) {
    GameFixture fixture;
    constexpr ReadState states[] = {ReadState::Refused, ReadState::Unchanged, ReadState::Unstable, ReadState::ZeroData,
                                    ReadState::InvalidRange};
    for (ReadState state : states) {
        fake_process::forcedReadState = state;
        const GameCheck check = checkGame();
        CHECK(check.state == GameState::NotReady);
        CHECK(check.nativeProbes[0].state == ProbeState::ReadFailed);
        CHECK(check.nativeProbes[0].readState == state);
        CHECK(check.controllerStub.state == ProbeState::ReadFailed);
        CHECK(check.controllerSlot.state == ProbeState::ReadFailed);
        CHECK(check.detail.find("MISMATCH") == std::string::npos);
    }
}

TEST(distinguishesVerifiedZeroSlotDataFromUnverifiedCode) {
    GameFixture fixture;
    std::fill(fixture.image.begin() + slotOffset, fixture.image.begin() + slotOffset + sizeof(uint64_t), 0);
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.controllerSlot.readState == ReadState::Verified);
    CHECK(check.controllerSlot.state == ProbeState::Mismatch);
}

TEST(unknownVersionWithUnverifiedCodeDoesNotClaimMismatchedOffsets) {
    GameFixture fixture;
    runtime.version = std::nullopt;
    runtime.title = "BBBB00002";
    fake_process::forcedReadState = ReadState::Unchanged;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.game.build == nullptr);
    CHECK(!check.nativeProbes.empty());
    CHECK(check.detail.find("could not verify") != std::string::npos);
    const size_t reads = fixture.reads;
    logMismatches(check);
    CHECK_EQUAL(fixture.reads, reads);
    CHECK(fixture.logged("UNVERIFIED"));
    CHECK(!fixture.logged("readable MISMATCH"));
}

TEST(unknownVersionWithReadableMismatchesKeepsTheirEvidence) {
    GameFixture fixture;
    runtime.version = std::nullopt;
    runtime.title = "BBBB00002";
    std::fill(fixture.image.begin(), fixture.image.begin() + 0x4000, 0x90);
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.game.build == nullptr);
    CHECK(check.detail.find("readable code matches no supported build") != std::string::npos);
    logMismatches(check);
    CHECK(fixture.logged("readable MISMATCH"));
}

TEST(unknownVersionStillRequiresAllGuardsAfterAProbeMatch) {
    GameFixture fixture;
    runtime.version = std::nullopt;
    runtime.title = "BBBB00002";
    fixture.image[stubOffset] = 0x90;
    const GameCheck check = checkGame();
    CHECK(check.game.build != nullptr);
    CHECK(check.state == GameState::NotReady);
    CHECK_EQUAL(check.nativeProbes.size(), 1U);
    CHECK(check.controllerStub.state == ProbeState::Mismatch);
}

TEST(blocksBackendSuccessWithoutCopyingNativeCode) {
    GameFixture fixture;
    fixture.nativeCopy = GameFixture::NativeCopy::Nothing;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.nativeProbes[0].state == ProbeState::ReadFailed);
    CHECK(check.nativeProbes[0].readState == ReadState::Unchanged);
    CHECK(check.controllerStub.state == ProbeState::Match);
    CHECK(check.controllerSlot.state == ProbeState::Match);
    CHECK_EQUAL(fixture.nativeReads, 2U);
    CHECK(check.detail.find("0 mismatch, 1 unverified") != std::string::npos);
    const size_t reads = fixture.reads;
    logMismatches(check);
    CHECK_EQUAL(fixture.reads, reads);
    CHECK(fixture.logged("at 0x10401000: UNVERIFIED"));
    CHECK(fixture.logged("(unchanged)"));
    CHECK(!fixture.logged("readable MISMATCH"));
}

TEST(blocksBackendSuccessWithOnlyPartOfTheNativeCodeCopied) {
    GameFixture fixture;
    fixture.nativeCopy = GameFixture::NativeCopy::Partial;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.nativeProbes[0].state == ProbeState::ReadFailed);
    CHECK(check.nativeProbes[0].readState == ReadState::Unchanged);
    CHECK(check.controllerStub.state == ProbeState::Match);
    CHECK(check.controllerSlot.state == ProbeState::Match);
    CHECK_EQUAL(fixture.nativeReads, 2U);
    CHECK(check.detail.find("0 mismatch, 1 unverified") != std::string::npos);
    logMismatches(check);
    CHECK(fixture.logged("at 0x10401000: UNVERIFIED"));
    CHECK(fixture.logged("(unchanged)"));
    CHECK(!fixture.logged("readable MISMATCH"));
}

TEST(blocksBackendSuccessWithChangingNativeCodeSamples) {
    GameFixture fixture;
    fixture.nativeCopy = GameFixture::NativeCopy::Changing;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::NotReady);
    CHECK(check.nativeProbes[0].state == ProbeState::ReadFailed);
    CHECK(check.nativeProbes[0].readState == ReadState::Unstable);
    CHECK(check.controllerStub.state == ProbeState::Match);
    CHECK(check.controllerSlot.state == ProbeState::Match);
    CHECK_EQUAL(fixture.nativeReads, 2U);
    CHECK(check.detail.find("0 mismatch, 1 unverified") != std::string::npos);
    logMismatches(check);
    CHECK(fixture.logged("at 0x10401000: UNVERIFIED"));
    CHECK(fixture.logged("(unstable)"));
    CHECK(!fixture.logged("readable MISMATCH"));
}

TEST(metadataFreeGameKeepsEstablishedBuildFallback) {
    GameFixture fixture;
    runtime.version = std::nullopt;
    const GameCheck check = checkGame();
    CHECK(check.state == GameState::Ready);
    CHECK_EQUAL(check.game.build->version, "01.003.001");
    CHECK(fixture.reads > 0);
}

TEST(dedicatedComparisonModeNeverReturnsReadyForMatching003002) {
    GameFixture fixture;
    runtime.version = "01.003.002";
    const GameCheck check = checkGame(GameCheckMode::Probe003002);
    CHECK(check.state == GameState::ComparisonOnly);
    CHECK_EQUAL(check.version, "01.003.002");
    CHECK_EQUAL(check.game.build->version, "01.003.001");
    CHECK(check.nativeProbes[0].state == ProbeState::Match);
    CHECK(check.controllerStub.state == ProbeState::Match);
    CHECK(check.controllerSlot.state == ProbeState::Match);
    CHECK(check.detail.find("READ-ONLY comparison: reported 01.003.002, source table 01.003.001") != std::string::npos);
    const size_t reads = fixture.reads;
    logProbes(check, true);
    CHECK_EQUAL(fixture.reads, reads);
    CHECK_EQUAL(fixture.lines.size(), 3U);
    CHECK(fixture.logged("playerHandle at 0x10401000: ok (verified)"));
    CHECK(fixture.logged("controller stub at 0x10405000: ok (verified)"));
    CHECK(fixture.logged("controller slot at 0x10406000: ok (verified)"));
}

TEST(dedicatedComparisonModeReportsReadable003002Mismatches) {
    GameFixture fixture;
    runtime.version = "01.003.002";
    std::fill(fixture.image.begin() + nativeOffset, fixture.image.begin() + nativeOffset + 0x3000, 0x90);
    const GameCheck check = checkGame(GameCheckMode::Probe003002);
    CHECK(check.state == GameState::ComparisonOnly);
    CHECK(check.nativeProbes[0].state == ProbeState::Mismatch);
    logProbes(check, true);
    CHECK_EQUAL(fixture.lines.size(), 3U);
    CHECK(fixture.logged("readable MISMATCH"));
    CHECK(fixture.logged("controller slot at 0x10406000: ok (verified)"));
}

TEST(dedicatedComparisonModeReportsUnverified003002Reads) {
    GameFixture fixture;
    runtime.version = "01.003.002";
    fixture.nativeCopy = GameFixture::NativeCopy::Nothing;
    const GameCheck check = checkGame(GameCheckMode::Probe003002);
    CHECK(check.state == GameState::ComparisonOnly);
    CHECK(check.nativeProbes[0].state == ProbeState::ReadFailed);
    CHECK(check.nativeProbes[0].readState == ReadState::Unchanged);
    logProbes(check, true);
    CHECK_EQUAL(fixture.lines.size(), 3U);
    CHECK(fixture.logged("UNVERIFIED"));
    CHECK(!fixture.logged("readable MISMATCH"));
}

TEST(dedicatedComparisonModeRequiresExactMetadataBeforeAnyReads) {
    GameFixture fixture;
    runtime.version = std::nullopt;
    const GameCheck check = checkGame(GameCheckMode::Probe003002);
    CHECK(check.state == GameState::NotReady);
    CHECK(check.game.build == nullptr);
    CHECK(check.nativeProbes.empty());
    CHECK_EQUAL(fixture.reads, 0U);
    CHECK_EQUAL(runtime.baseQueries, 0U);
    CHECK(check.detail.find("requires exact game-version metadata") != std::string::npos);
}

TEST(dedicatedComparisonModeRejectsOtherVersionsBeforeAnyReads) {
    GameFixture fixture;
    for (const char *version : {"01.002.001", "01.003.001", "01.004.000"}) {
        runtime.version = version;
        const GameCheck check = checkGame(GameCheckMode::Probe003002);
        CHECK(check.state == GameState::Unsupported);
        CHECK(check.game.build == nullptr);
        CHECK(check.nativeProbes.empty());
        CHECK_EQUAL(fixture.reads, 0U);
        CHECK_EQUAL(runtime.baseQueries, 0U);
    }
}
