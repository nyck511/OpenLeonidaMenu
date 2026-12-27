# OpenLeonida v0.5 firmware and offset guide

This guide identifies the pinned SDK startup cases and the upstream game profiles used for this
build. Firmware startup offsets, game addresses and browser exploit offsets serve different purposes.
A known SDK case is not a claim that a game or every menu feature works on that firmware.

## Build and observed result

The tested ELF is **3,702,984 bytes**, SHA-256
`7399f7deca11432e6b18037292c4d956b1f0bcba732fd8587cd30e8467b8703f`, from source snapshot
`444de7ff9ae34d51cdcf7ca011567b177485498b` on full-menu upstream
`fe1b2f4c31764a863aac13228549cfd42523c34d` (`v0.5-menu`). Host validation passed **918 tests**
(**907 C++ + 11 Python**).

One warm **14.23 / PPSA38500 / 01.002.001** trial reached 330/330 native matches, zero mismatches or
unverified reads, all five hooks, core and graphics ready. The user confirmed the full menu, normal
character/camera controls and menu close/reopen. Other combinations, all individual features,
repeated launches, game/console restarts and cold starts remain **UNTESTED for this ELF**.

The observed shared-core region was `0x35c000` bytes at `0x14000000`. That address is a runtime
allocation result. It is not the game's module base or a universal offset.

## Exact firmware startup cases

Pinned SDK: **0.50-dfcd88c5**. Source commit:
`dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0`. SDK archive SHA-256:
`523c315edfd47edbd8d96c50f144cb056406182a14b0efd588a301384a958f77`.

| Firmware | SDK switch value | Status for the tested ELF |
|---|---|---|
| 14.00 | `0x14000000` | UNTESTED |
| 14.10 | `0x14100000` | UNTESTED |
| 14.20 | `0x14200000` | UNTESTED |
| 14.22 | `0x14220000` | UNTESTED |
| 14.23 | `0x14230000` | One warm PPSA38500 / 01.002.001 trial, as described above |
| 14.40 | `0x14400000` | UNTESTED |
| 14.42 | `0x14420000` | UNTESTED |

These seven exact cases share the following block in the
[pinned SDK source](https://github.com/ps5-payload-dev/sdk/blob/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0/crt/kernel.c#L567-L584):

| SDK constant | Value in that block |
|---|---|
| `KERNEL_ADDRESS_TEXT_BASE` | `KERNEL_ADDRESS_DATA_BASE - 0x0CE0000` |
| `KERNEL_ADDRESS_ALLPROC` | `KERNEL_ADDRESS_DATA_BASE + 0x28D9EA0` |
| `KERNEL_ADDRESS_SECURITY_FLAGS` | `KERNEL_ADDRESS_DATA_BASE + 0x0DA4064` |
| `KERNEL_ADDRESS_ROOTVNODE` | `KERNEL_ADDRESS_DATA_BASE + 0x315B510` |
| `KERNEL_ADDRESS_BUS_DATA_DEVICES` | `KERNEL_ADDRESS_DATA_BASE + 0x20A8878` |
| `KERNEL_OFFSET_VMSPACE_P_ROOT` | `0x1d0` |
| `KERNEL_OFFSET_VMSPACE_VM_PMAP` | `0x2e8` |

This is the selected startup block, not a complete console offset database. An unlisted revision
must not inherit a case by interpolation. SDK coverage does not change a game's minimum required
system software, supply a browser exploit or establish access to game code.

## Exact game profiles

| Game version | Title IDs listed upstream |
|---|---|
| `01.002.001` | `PPSA01547`, `PPSA38500` |
| `01.003.001` | `PPSA01547`, `PPSA29660`, `PPSA38500` |

These are the pinned full-menu [01.002.001 profile](https://github.com/jamesst20/OpenLeonidaMenu/blob/fe1b2f4c31764a863aac13228549cfd42523c34d/base/offsets/01.002.001.json)
and [01.003.001 profile](https://github.com/jamesst20/OpenLeonidaMenu/blob/fe1b2f4c31764a863aac13228549cfd42523c34d/base/offsets/01.003.001.json),
with their matching `menu/offsets/` extensions. There is **no normal 01.003.002 profile** in this build.
A profile being present is separate from hardware validation of a particular installation.

Game addresses use `image_base = 0x400000`. The loader relocates an address as:

```text
live address = verified module base + (profile address - image_base)
```

Record the correct game module/image identity, title/build and base before comparing addresses.
Matching version metadata alone does not establish identical executable code. Do not substitute a
shared-core allocation address, reuse a neighboring version's values or call a guessed table verified.

For PSN copies on 14.40/14.42, [upstream v0.5-menu](https://github.com/jamesst20/OpenLeonidaMenu/releases/tag/v0.5-menu)
says to load **kstuff-NG 1.06 or newer** first. It lists **Shoot anywhere** and **Hurt protected people**
as unavailable on those PSN configurations. That path is **UNTESTED in this build**; the 14.23 trial
does not validate it.

## Diagnosing and contributing

A read failure or **UNVERIFIED** result is not proof of a wrong offset. Keep readable mismatches
separate from refused/incomplete/unstable reads. Preserve the first full `loader.log` and
`loader.prev.log` before another attempt, with the build/session header and first error intact.
Optional ps5debug output can help; label kernel klog separately. Neither is required to submit a report.

Use single-player Story Mode, one ELF at a time and one manual attempt without autoload retries.
The default controls are R3 + D-pad Right to toggle, Cross to select and Circle to go back. Report what
actually worked with [TEST_REPORT_TEMPLATE.md](TEST_REPORT_TEMPLATE.md); leave the rest untested.

Confirmed offsets, reproducible reports and focused fixes are welcome through
[issues](https://github.com/nyck511/OpenLeonidaMenu/issues), release comments or
[pull requests](https://github.com/nyck511/OpenLeonidaMenu/pulls). Include source provenance, exact
firmware/title/game build, the relevant module/base identity, the exact ELF hash and matching logs.
Remove private information. Do not attach game files, saves, keys or credentials.
