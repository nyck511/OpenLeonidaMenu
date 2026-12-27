#include "ol_loader/game.hpp"

#include <algorithm>
#include <iterator>
#include <vector>

#include "ol_loader/log.hpp"
#include "ol_loader/verify.hpp"

namespace ol::loader {

namespace {

/* A native's handler has its uid as a constant where it complains about wrong arguments, which can be several KB in
 * (at most about 0x2990 seen). This reads in parts and stops at the first match, or at the first part that will not
 * read. Uids are unique, so running into the next handler cannot match by mistake. */
CodeProbe probeUid(const Process &process, uint64_t handler, uint64_t uid) {
    constexpr size_t longest = 0x3000;
    constexpr size_t part = 0x400;
    CodeProbe probe = {.address = handler};
    std::vector<uint8_t> code;
    while (code.size() < longest) {
        const size_t have = code.size();
        code.resize(have + part);
        const ReadState read = process.probeRead(handler + have, std::span(code).subspan(have), ReadKind::Code);
        if (read != ReadState::Verified) {
            probe.readState = read;
            probe.readAddress = handler + have;
            probe.readSize = part;
            return probe;
        }
        if (containsUid(code, uid)) {
            probe.readState = ReadState::Verified;
            probe.state = ProbeState::Match;
            return probe;
        }
    }
    probe.readState = ReadState::Verified;
    probe.state = ProbeState::Mismatch;
    return probe;
}

bool isKnownNative(const Build &build, uint32_t index) {
    return offsetEntries[index].kind == OffsetKind::Native && build.value[index] != unknownOffset;
}

CodeProbe probeNative(const Game &game, const Build &build, uint32_t index) {
    CodeProbe probe = probeUid(game.process, build.entry(index, game.base), offsetEntries[index].uid);
    probe.index = index;
    return probe;
}

/* The routines that the game's data leads to, for when its code is hidden. */
struct KnownSlot {
    const char *name;
    AddressId place;
    AddressId routine;
};

constexpr KnownSlot knownSlots[] = {
    {.name = "script", .place = addresses::scriptSlot, .routine = addresses::scriptRoutine},
    {.name = "render", .place = addresses::acquireSlot, .routine = addresses::acquireRoutine},
    {.name = "image", .place = addresses::imageSlot, .routine = addresses::imageRoutine},
    {.name = "sound", .place = addresses::soundSlot, .routine = addresses::soundRoutine},
};

/* Each version has another amount of code. */
bool hasCodeSizeOf(const Game &game, const Build &build) {
    const uint64_t size = build.entry(addresses::codeEnd.index, game.base) - game.base;
    const std::vector<MemoryRange> memory = game.process.memory();
    const auto code = std::ranges::find(memory, game.base, &MemoryRange::start);
    return code != memory.end() && code->end == game.base + remote::wholePages(size);
}

/* Without a version to go by, the build whose code fits. */
const Build *guessBuild(GameCheck &check) {
    const Game &game = check.game;
    for (const Build &build : builds) {
        if (!build.hasTitle(game.title)) {
            continue;
        }
        if (game.process.hidesCode()) {
            if (hasCodeSizeOf(game, build)) {
                return &build;
            }
        } else {
            const CodeProbe probe = probeNative(game, build, natives::playerHandle.index);
            if (probe.state == ProbeState::Match) {
                check.nativeProbes.clear();
                return &build;
            }
            check.nativeProbes.push_back(probe);
        }
    }
    return nullptr;
}

template <typename... Parts> std::string join(const Parts &...parts) {
    char text[512];
    TextWriter(text).append(detail::asText(parts)..., "");
    return text;
}

const char *probeText(ProbeState state) {
    switch (state) {
    case ProbeState::Match:
        return "ok";
    case ProbeState::Mismatch:
        return "MISMATCH";
    case ProbeState::ReadFailed:
        return "UNVERIFIED";
    }
    return "unknown";
}

void checkCode(GameCheck &check) {
    Game &game = check.game;
    int32_t matched = 0;
    int32_t mismatched = 0;
    int32_t unreadable = 0;
    for (uint32_t i = 0; i < offsetCount; i++) {
        if (isKnownNative(*game.build, i)) {
            const CodeProbe probe = probeNative(game, *game.build, i);
            check.nativeProbes.push_back(probe);
            matched += probe.state == ProbeState::Match ? 1 : 0;
            mismatched += probe.state == ProbeState::Mismatch ? 1 : 0;
            unreadable += probe.state == ProbeState::ReadFailed ? 1 : 0;
        }
    }

    const uint64_t stubAddress = game.address(addresses::padStub);
    const uint64_t slotAddress = game.address(addresses::padSlot);
    ImportStub stub = {};
    uint64_t slot = 0;
    const ReadState stubRead = game.process.probeRead(stubAddress, std::span(stub), ReadKind::Code);
    const ReadState slotRead =
        game.process.probeRead(slotAddress, {reinterpret_cast<uint8_t *>(&slot), sizeof slot}, ReadKind::Data);
    check.controllerStub = {.address = stubAddress,
                            .state = stubRead != ReadState::Verified                ? ProbeState::ReadFailed
                                     : isImportStub(stub, stubAddress, slotAddress) ? ProbeState::Match
                                                                                    : ProbeState::Mismatch,
                            .readAddress = stubAddress,
                            .readSize = sizeof(ImportStub),
                            .readState = stubRead};
    check.controllerSlot = {.address = slotAddress,
                            .state = slotRead != ReadState::Verified                ? ProbeState::ReadFailed
                                     : isImportLoaded(slot, game.base, stubAddress) ? ProbeState::Match
                                                                                    : ProbeState::Mismatch,
                            .readAddress = slotAddress,
                            .readSize = sizeof(uint64_t),
                            .readState = slotRead};
    const bool isPadLoaded = game.process.libraryFunction("libScePad.sprx", "scePadReadState", "YndgXqQVV7c") != 0;

    const bool allMatch = mismatched == 0 && unreadable == 0 && check.controllerStub.state == ProbeState::Match &&
                          check.controllerSlot.state == ProbeState::Match;
    check.state = allMatch ? GameState::Ready : GameState::NotReady;
    check.detail =
        join(game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base}, ": natives ",
             matched, "/", static_cast<int32_t>(check.nativeProbes.size()), " (", mismatched, " mismatch, ", unreadable,
             " unverified), controller stub ", probeText(check.controllerStub.state), ", slot ",
             probeText(check.controllerSlot.state), isPadLoaded ? "" : " (scePadReadState not found)");
}

/* The same without reading any code. */
void checkData(GameCheck &check) {
    const Game &game = check.game;
    const bool isSizeGood = hasCodeSizeOf(game, *game.build);
    int matched = 0;
    for (const KnownSlot &slot : knownSlots) {
        const uint64_t address = game.address(slot.place);
        uint64_t value = 0;
        const ReadState read =
            game.process.probeRead(address, {reinterpret_cast<uint8_t *>(&value), sizeof value}, ReadKind::Data);
        CodeProbe probe = {.address = address,
                           .state = read != ReadState::Verified               ? ProbeState::ReadFailed
                                    : isExpectedIn(game, value, slot.routine) ? ProbeState::Match
                                                                              : ProbeState::Mismatch,
                           .readAddress = address,
                           .readSize = sizeof value,
                           .readState = read};
        probe.label = slot.name;
        matched += probe.state == ProbeState::Match ? 1 : 0;
        check.dataProbes.push_back(probe);
    }
    const uint64_t padAddress = game.address(addresses::padSlot);
    uint64_t pad = 0;
    const ReadState padRead =
        game.process.probeRead(padAddress, {reinterpret_cast<uint8_t *>(&pad), sizeof pad}, ReadKind::Data);
    check.controllerSlot = {.address = padAddress,
                            .state = padRead != ReadState::Verified ? ProbeState::ReadFailed
                                     : isImportLoaded(pad, game.base, game.address(addresses::padStub))
                                         ? ProbeState::Match
                                         : ProbeState::Mismatch,
                            .readAddress = padAddress,
                            .readSize = sizeof pad,
                            .readState = padRead};
    const bool padGood = check.controllerSlot.state == ProbeState::Match;
    check.state = isSizeGood && matched == static_cast<int>(std::size(knownSlots)) && padGood ? GameState::Ready
                                                                                              : GameState::NotReady;
    check.detail =
        join(game.title, " ", game.build->version, ", pid ", game.process.id(), ", base ", Hex{game.base},
             ": hidden-code route (", readStateName(game.process.codeReadState()), "), size ",
             isSizeGood ? "ok" : "MISMATCH", ", routines ", matched, "/", static_cast<int>(std::size(knownSlots)),
             ", controller ", probeText(check.controllerSlot.state));
}

void logProbe(const char *name, const CodeProbe &probe, bool includeMatches) {
    if (probe.state == ProbeState::ReadFailed) {
        log("probe: ", name, " at ", Hex{probe.address}, ": UNVERIFIED; could not verify ", probe.readSize,
            " bytes at ", Hex{probe.readAddress}, " (", readStateName(probe.readState), ")");
    } else if (probe.state == ProbeState::Mismatch) {
        log("probe: ", name, " at ", Hex{probe.address}, ": readable MISMATCH");
    } else if (includeMatches) {
        log("probe: ", name, " at ", Hex{probe.address}, ": ok (", readStateName(probe.readState), ")");
    }
}

} // namespace

bool isExpectedIn(const Game &game, uint64_t slotValue, AddressId routine) {
    /* Other tools map their code right behind the image. */
    constexpr uint64_t behindImage = 0xe880000;
    return slotValue == game.address(routine) ||
           (slotValue != 0 && (!isInImage(game.base, slotValue) || slotValue >= game.base + behindImage));
}

GameCheck checkGame() {
    GameCheck check;
    if (!gainDebuggerRights()) {
        check.detail = "could not gain debugger rights";
        return check;
    }
    const std::optional<RunningTitle> running = findRunningTitle(titleIds);
    if (!running) {
        check.detail = "the game is not running";
        return check;
    }

    Game &game = check.game;
    game.process = running->process;
    game.title = running->title;
    if (const std::optional<std::string> version = installedVersion(game.title)) {
        check.version = *version;
        game.build = findBuild(game.title, *version);
        if (!game.build) {
            check.state = GameState::Unsupported;
            check.detail = join(game.title, " ", *version, " is not supported");
            return check;
        }
    }

    check.state = GameState::NotReady;
    game.base = game.process.base();
    if (game.base == 0) {
        check.detail = join("pid ", game.process.id(), " has no known map base");
        return check;
    }
    game.process.lookAtCode();
    const ReadState headerRead = game.process.codeReadState();
    check.codeHeader = {.address = game.base,
                        .state = headerRead == ReadState::Verified ? ProbeState::Match : ProbeState::ReadFailed,
                        .readAddress = game.base,
                        .readSize = 0x100,
                        .readState = headerRead};
    if (!game.process.hidesCode() && headerRead != ReadState::Verified) {
        check.detail = join(game.title, ": code-header read ", readStateName(headerRead),
                            "; no hidden-code route was selected; waiting for verified bytes");
        return check;
    }
    if (!game.build) {
        game.build = guessBuild(check);
    }
    if (!game.build) {
        const bool unreadable = std::ranges::any_of(
            check.nativeProbes, [](const CodeProbe &probe) { return probe.state == ProbeState::ReadFailed; });
        check.detail =
            join(game.title, game.process.hidesCode() ? ": hidden-code mapping matches no supported build"
                             : unreadable ? ": game version unreadable; could not verify a supported build's code"
                                          : ": game version unreadable; readable code matches no supported build");
        return check;
    }
    if (game.process.hidesCode()) {
        checkData(check);
    } else {
        checkCode(check);
    }
    return check;
}

void logProbes(const GameCheck &check, bool includeMatches) {
    if (check.codeHeader.address != 0) {
        logProbe("code header", check.codeHeader, includeMatches);
    }
    for (const CodeProbe &probe : check.nativeProbes) {
        logProbe(offsetEntries[probe.index].name, probe, includeMatches);
    }
    for (const CodeProbe &probe : check.dataProbes) {
        logProbe(probe.label, probe, includeMatches);
    }
    if (check.controllerStub.address != 0) {
        logProbe("controller stub", check.controllerStub, includeMatches);
    }
    if (check.controllerSlot.address != 0) {
        logProbe("controller slot", check.controllerSlot, includeMatches);
    }
}

void logMismatches(const GameCheck &check) {
    logProbes(check, false);
}

} // namespace ol::loader
