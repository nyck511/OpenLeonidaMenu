# Reproducing the tested full v0.5 ELF

The release's exact tested code snapshot is commit
`444de7ff9ae34d51cdcf7ca011567b177485498b`. The ELF was originally built while these
changes were uncommitted on full-menu upstream `fe1b2f4c31764a863aac13228549cfd42523c34d`.
It retains Build ID `fe1b2f4-changed`. Committing the code did not replace the tested
binary. A clean worktree build from this source, with that recorded Build ID,
produced the same 3,702,984-byte ELF and SHA-256.

Use a Linux/WSL environment with Git, make, Python 3, curl, unzip, LLVM/Clang/lld 18
and the SDK below. The recorded compiler is LLVM 18.1.3. Do not substitute an
unrecorded SDK or rebuild an ELF and call it the exact tested artifact.

## Pinned SDK

- SDK label: `0.50-dfcd88c5`.
- Source: https://github.com/ps5-payload-dev/sdk/tree/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0
- Archive: https://github.com/MyLuxy/overdrive-deps/releases/download/payload-sdk-dfcd88c5/sdk-0.50-dfcd88c5.zip
- SHA-256: `523c315edfd47edbd8d96c50f144cb056406182a14b0efd588a301384a958f77`.

## Build

Run from an otherwise suitable parent directory:

```sh
git clone --branch research/v05-fw1423-upgrade https://github.com/nyck511/OpenLeonidaMenu.git OpenLeonida-v05
git -C OpenLeonida-v05 checkout 444de7ff9ae34d51cdcf7ca011567b177485498b
mkdir -p openleonida-deps
curl -fL https://github.com/MyLuxy/overdrive-deps/releases/download/payload-sdk-dfcd88c5/sdk-0.50-dfcd88c5.zip -o openleonida-deps/sdk-0.50-dfcd88c5.zip
printf '%s  %s\n' 523c315edfd47edbd8d96c50f144cb056406182a14b0efd588a301384a958f77 openleonida-deps/sdk-0.50-dfcd88c5.zip | sha256sum -c -
unzip -q openleonida-deps/sdk-0.50-dfcd88c5.zip -d openleonida-deps
cd OpenLeonida-v05
export LLVM_CONFIG=/usr/bin/llvm-config-18
export PS5_PAYLOAD_SDK="$(realpath ../openleonida-deps/ps5-payload-sdk)"
make -j4 release COMMIT=fe1b2f4-changed SDK_BUILD_LABEL=0.50-dfcd88c5 CXX_CORE=clang++-18 LD_CORE=ld.lld-18 OBJCOPY=llvm-objcopy-18 NM=llvm-nm-18
sha256sum build/release/OpenLeonidaMenu-v0.5.0-fe1b2f4-changed.elf
```

Expected SHA-256:
`7399f7deca11432e6b18037292c4d956b1f0bcba732fd8587cd30e8467b8703f`.
The release uses a descriptive filename for the same bytes.

For host validation, use the same compiler/tool versions:

```sh
make test CXX_CORE=clang++-18 CXX_TEST=clang++-18 LD_CORE=ld.lld-18 OBJCOPY=llvm-objcopy-18 NM=llvm-nm-18
```

The recorded suites passed 309 base, 92 loader, 8 alternate-route, 498 full-menu
C++ tests and 11 Python tests (918 total); C++ tests use ASan/UBSan. See
`VALIDATION.txt`. A source/binary rebuild and host tests do not establish success
on another firmware, title or game version.
