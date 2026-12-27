# FW 14.xx experimental trainer and comparison probe

This work prepares two separate ELF assets for PPSA01547 and PPSA38500:

| ELF | Purpose | Expected result |
|---|---|---|
| Main trainer | Experimental game 01.003.001 testing; retains existing 01.002.001 profiles | Reports loader checks; loads the menu only if they pass |
| Dedicated 01.003.002 comparison probe | One read-only comparison using the existing 01.003.001 tables | Logs cached results and exits; never loads the menu |

Both new assets are hardware-UNTESTED on **14.00, 14.10, 14.20, 14.22, 14.23, 14.40 and 14.42**. SDK
**0.50-dfcd88c5** supplies startup cases for those seven firmwares. SDK coverage does not establish game
compatibility, process access, injection success or trainer feature behavior.

The earlier user-reported 14.23 success was **PPSA38500 / 01.002.001**. It does not establish that either new
asset works with its new target. See [BUILD_1423.md](BUILD_1423.md) for that earlier build's scope.

## Main trainer

The main profile list remains **01.002.001** and **01.003.001**. No 01.003.002 JSON profile is added. The trainer
rejects that reported version before probing game memory.

Verified-read diagnostics distinguish a readable code mismatch from an unverified read. Each bounded read takes
two samples into separately filled buffers. Refused reads, incomplete copies, differing samples and all-zero code
stay unverified. Stable zero-valued data can be valid and is checked separately against the expected value.

An unverified result is not evidence that an offset is incorrect. No hidden-code access fix or resolution of a
retail 0/330 result is claimed. Functional changes from other forks require their own source and test evidence.

The main trainer includes the narrow upstream
[ac1e167189736e5d57e826516c6b5e9fb6e20976](https://github.com/jamesst20/OpenLeonidaMenu/commit/ac1e167189736e5d57e826516c6b5e9fb6e20976)
allocator change for readable-code installations. After
normal native validation it selects a free reachable memory region, checks the complete rounded allocation against
mapped ranges, validates variable-size map records and requires the result to match the selected hint exactly.
Targeted tests and SDK syntax checks passed; final combined-build checks remain pending. This addresses occupied-hint
allocation failures and does not change the hidden-code read limit or relax native validation.

## Dedicated comparison probe

Build it separately with:

```sh
make release-probe
```

Its release filename follows `OpenLeonida-003002-comparison-probe-v<version>-<commit>.elf`. Identify the exact
produced ELF by filename, byte size and SHA-256 before reporting a result.

The probe accepts exact installed-version metadata **01.003.002** only. Missing metadata or another version
causes an exit before probing game memory. It performs one comparison check, logs complete cached results and
exits. It has no waiting or automatic retry loop. The two samples for each verified read belong to that one check.

The separate entry never calls the gameplay loader. Its explicit source list excludes the gameplay allocation,
mapping, injection, hook and runtime-loop sources, and excludes the gameplay image and artwork. The final linked
asset still needs a build audit; this source separation is not a hardware test.

Comparison inputs are the inherited **01.003.001** tables: **330 natives, 211 addresses and 112 values**. Native
and controller checks do not validate every inherited address, data layout or trainer feature. Even fully matching
results never enable injection and do not establish 01.003.002 compatibility.

The existence of an official retail 01.003.002 release remains unverified. A reported metadata label is distinct
from executable provenance. Do not label these inherited tables as newly verified 01.003.002 offsets.

## Collecting results

Confirm that the game alone reaches Story Mode without either experimental ELF. If it does not, stop and report
the startup failure separately. A failure before either ELF runs cannot establish menu or probe compatibility.

Choose one ELF for one manual attempt. Record its first result before another test. Do not retry automatically,
repeat an uncertain attempt or send another copy after possible success. Keep reports for the two assets separate.

Use the selected asset through the normal ELF-loading method for your own console. The trainer's default menu
toggle is R3 + D-pad Right; Cross selects and Circle goes back. The dedicated probe has no menu controls. Retrieve
the retained `/data/openleonida/loader.log` for the selected attempt, including its session header.

Include:

- Which ELF was used, its exact filename, byte size, SHA-256, release tag and source commit if supplied.
- The retained session header: artifact role, source identity, process ID, raw firmware and SDK label.
- Exact firmware, title ID and game version from PS5 Information; note differences from loader metadata.
- Installation description: retail, personal dump, repack or unknown, plus known metadata changes. Omit download
  sources, credentials and protected game files.
- Whether the game alone reached Story Mode, the first ELF result and the complete first loader log.
- For the probe, every cached comparison row and its final exit message.
- For the trainer, whether the menu opened and which individual feature was actually tested.

Remove unrelated private information while preserving diagnostic statuses, addresses and version labels. A completed
comparison, an injected menu and a tested feature are separate results. Leave everything else untested.

## Release status

Proposed tag: `v0.4.0-fw14xx-003001-experimental.1`. This document does not create or publish a release.

Exact artifact identities and final build/test results are recorded on the release page and attached
`BUILD_MANIFEST.json`. This document does not publish a release.
