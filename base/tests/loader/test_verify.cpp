#include "check.hpp"

#include "core/shared.hpp"
#include "ol_loader/verify.hpp"

#include <cstring>
#include <limits>

using namespace ol;
using namespace ol::loader;

TEST(knowsAnImportStub) {
    /* The distance counts from the end of the instruction. */
    constexpr uint64_t address = 0x92c7380;
    constexpr uint64_t slot = 0xa746878;
    constexpr auto distance = static_cast<int32_t>(slot - (address + 6));
    ImportStub code = {0xff, 0x25};
    std::memcpy(&code[2], &distance, sizeof distance);
    CHECK(isImportStub(code, address, slot));
    CHECK(!isImportStub(code, address, slot + 1));
    code[0] = 0x90; /* not a jmp */
    CHECK(!isImportStub(code, address, slot));
}

TEST(knowsAnImportThatIsLoaded) {
    constexpr uint64_t base = 0x400000;
    constexpr uint64_t stub = 0x92c7380;
    CHECK(!isImportLoaded(0, base, stub));
    CHECK(!isImportLoaded(stub + 6, base, stub));
    CHECK(!isImportLoaded(stub + 6 - base, base, stub));
    CHECK(isImportLoaded(0x800123450, base, stub));
    CHECK(isImportLoaded(0x92ca640, base, stub)); /* a hook in the room after the game's code */
}

TEST(findsRoomThatOtherToolsLeft) {
    std::array<uint8_t, 0x100> code = {};
    CHECK(findUnusedRoom(code, 0x40) == 0xc0);
    code[0xff] = 1;
    CHECK(findUnusedRoom(code, 0x40) == 0xb0);
    code[0x40] = 1;
    code[0xb8] = 1;
    CHECK(findUnusedRoom(code, 0x40) == 0x70);
    CHECK(findUnusedRoom(code, 0x60) == 0x50);
    CHECK(!findUnusedRoom(code, 0x70));
    CHECK(!findUnusedRoom(std::span(code).first(8), 0x10));
}

TEST(findsAUid) {
    constexpr uint64_t uid = 0x6471f11ff69d8a77;
    std::array<uint8_t, 32> code = {};
    std::memcpy(&code[10], &uid, sizeof uid);
    CHECK(containsUid(code, uid));
    CHECK(!containsUid(code, 0x1122334455667788));
    CHECK(!containsUid(std::span(code).first(4), uid));
}

TEST(encodesJumps) {
    CHECK((encodeJump(0x2000, 0x1000) == CallCode{0xe9, 0xfb, 0xef, 0xff, 0xff}));
}

TEST(encodesCalls) {
    CHECK((encodeCall(0x1000, 0x1005) == CallCode{0xe8, 0, 0, 0, 0}));
    CHECK((encodeCall(0x2000, 0x1000) == CallCode{0xe8, 0xfb, 0xef, 0xff, 0xff}));

    CallCode code = encodeCall(0x1000, 0x1000);
    CHECK(isCall(code, 0x1000, 0x1000));
    CHECK(!isCall(code, 0x1000, 0x1005));
    code[0] = 0xe9;
    CHECK(!isCall(code, 0x1000, 0x1000));
}

TEST(knowsWhatACallCanReach) {
    CHECK(isReachable(0x400000, 0x401000));
    CHECK(isReachable(0, 0x80000004)); /* the largest distance */
    CHECK(!isReachable(0, 0x80000005));
    CHECK(!isReachable(0x100000000, 0));
}

TEST(keepsOnlyWholeSaves) {
    const SettingsCopy good = {
        .sequence = 2, .text = "speed=4\n", .sequenceAfter = 2, .magic = SharedBlock::expectedMagic};
    const auto isWholeWith = [&](auto change) {
        SettingsCopy copy = good;
        change(copy);
        return copy.isWhole();
    };
    const std::string zeros(8, '\0');
    CHECK(good.isWhole());
    CHECK(!SettingsCopy{.text = zeros}.isWhole()); /* a game that is closing */
    CHECK(!isWholeWith([&](SettingsCopy &copy) { copy.text = zeros; }));
    CHECK(!isWholeWith([](SettingsCopy &copy) { copy.magic = 0; }));
    CHECK(!isWholeWith([](SettingsCopy &copy) { copy.text = ""; }));
    CHECK(!isWholeWith([](SettingsCopy &copy) { copy.sequenceAfter = 4; }));
    CHECK(!isWholeWith([](SettingsCopy &copy) { copy.sequence = copy.sequenceAfter = 3; })); /* still being written */
}

TEST(findsAnUnusedReachableRegionAfterTheGameMoves) {
    constexpr size_t size = 0x33d000;
    CHECK(findFreeRegion(0x6730c000, size, {}) == usualRegion);
    CHECK(findFreeRegion(0x70834000, size, {}) == usualRegion);
    const std::array<MemoryRange, 3> used = {
        {{0x4b40000, 0x13308000}, {0x133c0000, 0x13400000}, {0x127a6c000, 0x127c0c000}}};
    CHECK(findFreeRegion(0x4b40000, size, used) == 0x18000000);
    const auto low = findFreeRegion(0x6234000, size, {});
    CHECK(low.has_value());
    CHECK(!isInImage(0x6234000, low.value_or(0)));
    for (uint64_t base = 0x400000; base < 0x80000000; base += 0x1234000) {
        const auto place = findFreeRegion(base, size, {});
        CHECK(place.has_value());
        if (place) {
            CHECK(*place >= base + 0x10000000 || *place + size <= base);
            CHECK(isReachable(base, *place) && isReachable(base + 0x10000000, *place));
            CHECK(isReachable(*place + size, base) && isReachable(base, *place + size));
        }
    }
}

TEST(allocationRejectsEveryOverlappingByteIncludingSmallIslandsAndRoundedTail) {
    constexpr uint64_t base = 0x6730c000;
    constexpr size_t size = 0x10001;
    const std::array<MemoryRange, 1> island = {{{usualRegion + 1, usualRegion + 2}}};
    CHECK(findFreeRegion(base, size, island) == 0x14000000);
    const std::array<MemoryRange, 1> endIsland = {{{usualRegion + 0x13fff, usualRegion + 0x14000}}};
    CHECK(findFreeRegion(base, size, endIsland) == 0x14000000);
    const std::array<MemoryRange, 2> adjacent = {
        {{usualRegion - 1, usualRegion}, {usualRegion + 0x14000, usualRegion + 0x14001}}};
    CHECK(findFreeRegion(base, size, adjacent) == usualRegion);
    CHECK(!isInside(adjacent, usualRegion));
    CHECK(isInside(adjacent, usualRegion - 1));
    CHECK(isInside(adjacent, usualRegion + 0x14000));
}

TEST(allocationSelectionRejectsInvalidSizesMapsAndOverflow) {
    constexpr uint64_t base = 0x6730c000;
    constexpr uint64_t maximum = std::numeric_limits<uint64_t>::max();
    for (size_t size : {size_t{0}, std::numeric_limits<size_t>::max(), size_t{0x80000000}}) {
        CHECK(!findFreeRegion(base, size, {}));
        CHECK(!chooseRegion(base, size, {}));
    }
    CHECK(!findFreeRegion(0, 0x1000, {}));
    CHECK(!findFreeRegion(maximum - 0x10000000 + 1, 0x1000, {}));
    CHECK(!findFreeRegion(maximum - 0x10000000, 0x1000, {}));
    CHECK(!findFreeRegion(0x1000000000, 0x1000, {})); /* no candidate in rel32 range */
    const std::array<MemoryRange, 1> full = {{{usualRegion, 0x100000000}}};
    CHECK(!findFreeRegion(base, 0x1000, full));
    for (const MemoryRange invalid : {MemoryRange{4, 4}, MemoryRange{5, 4}}) {
        const std::array<MemoryRange, 1> used = {invalid};
        CHECK(!findFreeRegion(base, 0x1000, used));
        CHECK(!chooseRegion(base, 0x1000, used));
    }
}

TEST(usesOnlyTheCheckedUsualHintWhenTheMapDoesNotIdentifyTheGame) {
    constexpr uint64_t base = 0x6730c000;
    constexpr size_t size = 0x33d000;
    CHECK(chooseRegion(base, size, {}) == usualRegion);
    const std::array<MemoryRange, 1> partial = {{{0x20000000, 0x21000000}}};
    CHECK(chooseRegion(base, size, partial) == usualRegion);
    const std::array<MemoryRange, 1> occupied = {{{usualRegion + 1, usualRegion + 2}}};
    CHECK(!chooseRegion(base, size, occupied));
    CHECK(!chooseRegion(usualRegion, size, {})); /* fallback cannot overlap the image */
    const std::array<MemoryRange, 2> complete = {{{base, base + 0xe880000}, {usualRegion + 1, usualRegion + 2}}};
    CHECK(chooseRegion(base, size, complete) == 0x14000000);
}
