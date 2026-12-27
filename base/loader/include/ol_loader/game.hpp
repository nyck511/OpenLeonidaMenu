#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ol_loader/builds.hpp"
#include "ol_loader/process.hpp"
#include "ol_loader/read_probe.hpp"

namespace ol::loader {

/* The running game and what is known about its version. */
struct Game {
    Process process;
    std::string title;
    const Build *build = nullptr;
    uint64_t base = 0;

    [[nodiscard]] uint64_t address(AddressId id) const { return build->entry(id.index, base); }
    [[nodiscard]] uint64_t value(ValueId id) const { return build->entry(id.index, base); }
};

enum class GameState : uint8_t {
    Ready,
    Missing,
    NotReady,       /* still loading, or changed by another tool */
    Unsupported,    /* no offsets for this version */
    ComparisonOnly, /* read-only evidence; never a successful gameplay load */
};

enum class ProbeState : uint8_t { Match, Mismatch, ReadFailed };

/* A cached result of one validation. A read failure identifies the attempted range, not an errno. */
struct CodeProbe {
    uint32_t index = 0; /* native offset index; unused for the controller */
    uint64_t address = 0;
    ProbeState state = ProbeState::ReadFailed;
    uint64_t readAddress = 0;
    size_t readSize = 0;
    ReadState readState = ReadState::InvalidRange;
};

struct GameCheck {
    GameState state = GameState::Missing;
    Game game;
    std::string version; /* empty when it could not be read */
    std::string detail;  /* what was found, for the log */
    std::vector<CodeProbe> nativeProbes;
    CodeProbe controllerStub;
    CodeProbe controllerSlot;
};

enum class GameCheckMode : uint8_t { Normal, Probe003002 };

/* Normal uses exact supported profiles (or its existing fallback when metadata is unavailable).
 * Probe003002 requires exact 01.003.002 metadata and only compares 01.003.001 addresses; it never returns Ready.
 * Both modes only read the game. */
GameCheck checkGame(GameCheckMode mode = GameCheckMode::Normal);

/* Logs the cached failed validations without reading the game again. */
void logMismatches(const GameCheck &check);

/* Includes successful cached outcomes for a complete read-only comparison report. */
void logProbes(const GameCheck &check, bool includeMatches);

} // namespace ol::loader
