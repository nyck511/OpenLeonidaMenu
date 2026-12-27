Full OpenLeonida **v0.5** community preview with the pinned SDK's explicit **14.00, 14.10, 14.20, 14.22, 14.23, 14.40 and 14.42** startup cases.

**The exact attached ELF passed one warm-session smoke test on firmware 14.23, PPSA38500, game 01.002.001. All other firmware/title/version configurations remain UNTESTED for this build.** This is a basic loading and control result, not a claim that every trainer feature or restart behavior has been tested.

## What changed

This uses [James's full v0.5 menu](https://github.com/jamesst20/OpenLeonidaMenu/releases/tag/v0.5-menu), with its loader-owned shared memory instead of the older game-memory allocation design. The full menu is retained, including:

- Better search inside vehicle, weapon and other long lists.
- Animal models, named outfits/cars/places/body shapes, and up to ten saved body shapes.
- Persistent saved loadouts, saved positions and personal vehicles.
- Vehicle-entry repair/refuel/wash options and custom licence-plate text.
- A list of active mods, undo for Disable all mods, and return after the last teleport.
- Direct number entry and confirmation before overwriting or clearing saved slots.

The local changes preserve verified reads and cached failure evidence, bounded/alignment-safe memory-map parsing, whole rounded-range allocation checks and SDK/session identity in the log. The old allocation workaround is not combined with the new shared-memory loader. Supplementary Unicode characters now use correct UTF-16 pairs in the keyboard, and partial memory copies have a separate `partial-copy` result which cannot select the alternate loading route.

## Confirmed 14.23 result

| Item | Result |
|---|---|
| Exact firmware / title / version | 14.23 / PPSA38500 / 01.002.001 |
| Trial | One direct ELF send in an existing jailbroken warm session, followed by game launch |
| Native validation | 330/330 matched; 0 mismatches; 0 unverified reads |
| Controller checks | Stub and slot passed |
| New shared memory | Mapping completed |
| Hooks / core | Frame, controller, render, image and sound hooks installed; core and graphics ready |
| Full menu | User confirmed visible |
| Normal gameplay controls | User confirmed character and camera control with the menu closed |
| Menu lifecycle | User confirmed closing and reopening |
| Not yet established | Individual feature behavior, restart persistence, cold starts and repeated-run reliability |

The captured shared address is this run's allocation result, not a universal game offset. The hardware report includes the loader log and distinguishes its evidence from the user's visible/control checks. No independent screenshot inspection is claimed.

## Firmware and game profile coverage

| Firmware | Exact SDK case present in this ELF | This project's result for this ELF |
|---|---|---|
| 14.00 | Yes | UNTESTED |
| 14.10 | Yes | UNTESTED |
| 14.20 | Yes | UNTESTED |
| 14.22 | Yes | UNTESTED |
| 14.23 | Yes | One warm PPSA38500 / 01.002.001 smoke test passed |
| 14.40 | Yes | UNTESTED |
| 14.42 | Yes | UNTESTED |

These are seven explicit cases, not a claim of support for every version between 14.00 and 14.42. The candidate's linked startup code was inspected for all seven cases. [FIRMWARE_MATRIX.json](https://github.com/nyck511/OpenLeonidaMenu/releases/download/v0.5.0-fw14xx-preview.1/FIRMWARE_MATRIX.json) records their pinned source, shared startup assignments and exact build identity. No firmware values were guessed or interpolated. SDK cases do not change a game's minimum system-software requirement or supply a browser exploit.

The compiled game profiles remain the full v0.5 upstream tables:

| Game version | Title IDs in the profile | This build's hardware evidence |
|---|---|---|
| 01.002.001 | PPSA01547, PPSA38500 | PPSA38500 on 14.23 only, as described above |
| 01.003.001 | PPSA01547, PPSA29660, PPSA38500 | UNTESTED |

Every compiled profile value was checked against its generated table. Table inclusion does not validate every address, structure or feature at runtime. There is no normal 01.003.002 profile in this trainer; the earlier read-only comparison release remains separate.

For PSN copies on 14.40/14.42, upstream v0.5 requires **kstuff-NG v1.06 or newer**. Upstream also says Shoot anywhere and Hurt protected people do nothing on those PSN configurations. That route was not tested here; the 14.23 result does not validate it.

## One attempt and a useful report

Use single-player Story Mode. First confirm the game alone reaches Story Mode and preserve your saves/settings. Close an existing menu/game session normally before changing builds, and use one menu loader at a time.

Send the ELF **once** to your established ELF-loader port, usually 9021, or store it in Payload Manager and launch it once. Choose one route and leave autoload unchanged. If sent before the game starts, this loader waits up to two minutes for the game process; start the game within that period, then enter Story Mode. Do not resend after an uncertain or possibly successful attempt.

**R3 + D-pad Right** toggles the menu, **Cross** selects and **Circle** goes back, unless changed in settings.

Preserve the complete first `/data/openleonida/loader.log`, including its session/build/firmware header and first error. The next launch rotates it to `loader.prev.log`, so copy the evidence before another attempt. An UNVERIFIED/refused/partial/unstable read is not proof that a game offset is wrong. The validation retry limit is checked between completed probes and cannot interrupt a blocked platform call.

Please use [TEST_REPORT_TEMPLATE.md](https://github.com/nyck511/OpenLeonidaMenu/releases/download/v0.5.0-fw14xx-preview.1/TEST_REPORT_TEMPLATE.md). Include exact firmware, title ID, Information-screen game version, installation type, ELF filename/hash, jailbreak/kstuff/HEN versions if known, the first result and the full loader log. **ps5debug logs are optional, but helpful** when available. Label kernel klog separately. Remove private information and do not attach game files, saves, keys or credentials.

## Exact asset, source and checks

Main ELF: `OpenLeonidaMenu-v0.5.0-fw14xx-14.23-tested.elf` — **3,702,984 bytes**.

SHA-256: `7399f7deca11432e6b18037292c4d956b1f0bcba732fd8587cd30e8467b8703f`.

It is byte-identical to the candidate tested on the console. Its recorded Build ID remains `fe1b2f4-changed`. [Source snapshot 444de7f](https://github.com/nyck511/OpenLeonidaMenu/commit/444de7ff9ae34d51cdcf7ca011567b177485498b) captures the tested working tree; a clean build from that committed code, with the recorded Build ID and pinned SDK, reproduced the tested ELF byte for byte. The source branch includes the build instructions and release evidence.

| Check performed | Result |
|---|---|
| Base C++ tests | 309 passed |
| Loader C++ tests | 92 passed |
| Alternate-route host tests | 8 passed; this is host evidence, not a PSN hardware result |
| Full-menu C++ tests | 498 passed |
| Python tests | 11 passed |
| Total | 918 tests; C++ tests use ASan/UBSan |
| Documentation examples | Compiled |
| PS5 release build and clean reproduction | Passed with SDK 0.50-dfcd88c5 and LLVM 18.1.3 |
| Changed C++ formatting, diff check and Python lint/format | Passed |

The other five attached files are `BUILD_MANIFEST.json`, `FIRMWARE_MATRIX.json`, `HARDWARE_TEST_14.23.txt`, `OFFSET_GUIDE.md` and `TEST_REPORT_TEMPLATE.md`. They document the exact artifact, offsets/profile scope, observed test, reporting process and limits. Previous v0.4 releases and assets remain available.

## Contributions welcome

Feel free to comment with issues, open an [issue](https://github.com/nyck511/OpenLeonidaMenu/issues), or submit a [pull request](https://github.com/nyck511/OpenLeonidaMenu/pulls). Confirmed offsets, compatibility fixes and useful test reports are welcome. See [OFFSET_GUIDE.md](https://github.com/nyck511/OpenLeonidaMenu/releases/download/v0.5.0-fw14xx-preview.1/OFFSET_GUIDE.md) for the distinction between SDK startup offsets, game profiles, module bases and read failures. Label inferred or untested findings clearly.

Thanks to James and the upstream contributors for the full v0.5 menu and shared-memory work. The upstream license is retained.
