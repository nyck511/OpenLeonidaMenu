#include "ol_build.hpp"
#include "ol_loader/game.hpp"
#include "ol_loader/log.hpp"
#include "ol_version.hpp"

/* A single read-only comparison. This entry point never calls the gameplay loader, even if a
 * future check unexpectedly returns Ready. The target does not link injection or hook sources. */
int main() {
    using namespace ol::loader;
    logSessionIdentity("003002-comparison-only");
    log("OpenLeonida 003002 comparison probe ", ol::version::menu, " (", ol::version::build,
        "); READ-ONLY; source table 01.003.001");
    const GameCheck check = checkGame(GameCheckMode::Probe003002);
    log("comparison: ", check.detail);
    logProbes(check, true);
    if (check.state == GameState::ComparisonOnly) {
        log("comparison: complete; matching addresses do not establish 01.003.002 support; no game memory was written");
        notify("Read-only 01.003.002 comparison complete. No game writes. See loader.log.");
        return 0;
    }
    log("comparison: no completed comparison; exiting without loading the menu; no game memory was written");
    notify("Read-only comparison did not complete. No game writes. See loader.log.");
    return 1;
}
