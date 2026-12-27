#include "ol_loader/game.hpp"

#include <algorithm>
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

/* Without a version to go by, the build whose code fits. */
const Build *guessBuild(GameCheck &check) {
    const Game &game = check.game;
    for (const Build &build : builds) {
        if (build.hasTitle(game.title)) {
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

/* Whether the game's code and the controller's slot are as expected. */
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

GameCheck checkGame(GameCheckMode mode) {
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
    const std::optional<std::string> version = installedVersion(game.title);
    if (mode == GameCheckMode::Probe003002) {
        if (!version) {
            check.state = GameState::NotReady;
            check.detail = join(game.title, ": read-only 01.003.002 comparison requires exact game-version metadata; "
                                            "no game memory was probed");
            return check;
        }
        check.version = *version;
        if (*version != "01.003.002") {
            check.state = GameState::Unsupported;
            check.detail = join(game.title, " ", *version,
                                ": read-only comparison requires exact 01.003.002 metadata; no game memory was probed");
            return check;
        }
        game.build = findBuild(game.title, "01.003.001");
        if (!game.build) {
            check.state = GameState::Unsupported;
            check.detail = join(game.title, " ", *version,
                                ": no 01.003.001 source table for read-only comparison; no game memory was probed");
            return check;
        }
    } else if (version) {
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
    if (!game.build) {
        game.build = guessBuild(check);
    }
    if (!game.build) {
        const bool unreadable = std::ranges::any_of(
            check.nativeProbes, [](const CodeProbe &probe) { return probe.state == ProbeState::ReadFailed; });
        check.detail =
            join(game.title, unreadable ? ": game version unreadable; could not verify a supported build's code"
                                        : ": game version unreadable; readable code matches no supported build");
        return check;
    }
    checkCode(check);
    if (mode == GameCheckMode::Probe003002) {
        check.state = GameState::ComparisonOnly;
        check.detail = join("READ-ONLY comparison: reported ", check.version, ", source table ", game.build->version,
                            "; ", check.detail);
    }
    return check;
}

void logProbes(const GameCheck &check, bool includeMatches) {
    for (const CodeProbe &probe : check.nativeProbes) {
        logProbe(offsetEntries[probe.index].name, probe, includeMatches);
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
