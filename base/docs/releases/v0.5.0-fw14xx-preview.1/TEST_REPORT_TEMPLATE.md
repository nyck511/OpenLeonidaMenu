# OpenLeonida v0.5 test report

Use one report for one ELF and one manual attempt. Single-player Story Mode only. Confirm that the
game alone starts before loading the menu. Use one ELF at a time; do not use autoload or automatic
retries for the test. Report an uncertain result before trying again.

## Tested reference build

| Item | Recorded result |
|---|---|
| ELF SHA-256 | `7399f7deca11432e6b18037292c4d956b1f0bcba732fd8587cd30e8467b8703f` |
| ELF size | 3,702,984 bytes |
| Source snapshot | `444de7ff9ae34d51cdcf7ca011567b177485498b` |
| Upstream full-menu baseline | `fe1b2f4c31764a863aac13228549cfd42523c34d` (`v0.5-menu`) |
| Payload SDK | `0.50-dfcd88c5` |
| Host validation | 918 tests passed: 907 C++ and 11 Python |
| User-confirmed hardware trial | One warm attempt: firmware **14.23**, **PPSA38500**, game **01.002.001** |
| Loader evidence in that attempt | **330/330** natives; **0** mismatches and **0** unverified; all five hooks, core and graphics ready |
| Shared-core allocation in that attempt | `0x35c000` bytes at `0x14000000`; this is an observed allocation, not a game offset |
| User-confirmed behavior | Full menu appeared; normal character and camera controls worked; menu closed and reopened |

This records one warm trial. Other firmware/game combinations, individual trainer features, repeated
launches, game/console restarts and cold starts remain **UNTESTED for this ELF**. Host tests are separate evidence.

## Copy and complete for your attempt

```text
ELF filename (copy the exact release/PM name):
ELF size in bytes:
ELF SHA-256:
Release tag / source commit, if known:

PS5 model:
Exact firmware:
Title ID:
Exact game version from Information (include leading zeros):
Installation: retail/disc/PS Store / personal dump / repack / unknown:
Known metadata changes, if any (no download sources):

Jailbreak method, if relevant:
kstuff / kstuff-NG version, or not used:
HEN version, or not used:
Other game patchers/menu loaders active:

Did the game alone reach Story Mode before this attempt?
How was this ELF launched? Payload Manager / established sender / other:
Was this a warm session, a restart of the game, or a cold start?

First visible result, including exact error text/code:
Did the full menu appear?
Were normal character and camera controls working?
Did closing and reopening the menu work?
Which individual options were actually tested? Write 'not tested' for the others:
Any crash, hang, missing character, particle/flame or camera symptom?

Native matches / mismatches / unverified, from the log:
Game module/image base reported by the log (do not substitute the shared-core address):
Shared allocation address/size and hook/core/graphics result:
Complete loader.log attached? Yes / no:
loader.prev.log preserved and attached if relevant? Yes / no / absent:

Optional ps5debug version and same-attempt log, or 'not collected':
Optional kernel klog, labeled separately, or 'not collected':
```

R3 + D-pad Right toggles the menu, Cross selects and Circle goes back, unless you changed the controls.
A successful load, a menu opening and an individual feature working are separate results.

Preserve the first complete `/data/openleonida/loader.log` and `loader.prev.log` before another attempt;
a later launch can rotate the evidence. Keep the session/build/firmware header and the first error.
ps5debug output is helpful when available, but it is **optional**. Kernel klog is separate evidence.

Submit confirmed results through [issues](https://github.com/nyck511/OpenLeonidaMenu/issues) or a release
comment. Remove private information while retaining the diagnostic sequence. Do not attach game files,
saves, keys or credentials. See [OFFSET_GUIDE.md](OFFSET_GUIDE.md) before describing an offset as wrong.
