# Building LOCAL for FM-1

The compiler of this build is [jvitkauskas/pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm) at the tag `pi32v2-23.1.6-2` (LLVM 23.1.6), with these changes applied in this order:

1. `tools/llvm/0001-PI32V2-A-virtual-register-pair-is-spilled-and-reload.patch`: a register pair is spilled and reloaded as one instruction.
2. `tools/llvm/0002-PI32V2-A-pair-shift-by-a-constant-writes-psr.patch`: 64-bit shifts by a constant are marked as writing the flags.
3. The upstream commit `486713085e` of pi32v2-llvm, "Reserve super-register pair when R7 is frame pointer".
4. `tools/llvm/0003-PI32V2-A-half-of-a-pair-spill-keeps-the-pair-read-an.patch`: when a pair spill is split into two word stores, each keeps the read of the whole pair and its undef flag, so later passes do not drop a copy that is still needed.

Use the exact revisions above for this build. `tools/llvm/isa-0001-LLVM-flags-pair-shifts-by-a-constant-write-psr.patch` is the change that matches the second in [jvitkauskas/pi32v2-isa](https://github.com/jvitkauskas/pi32v2-isa), from which pi32v2-llvm's instruction files are generated. Build clang as pi32v2-llvm's own instructions describe. The linker and binary tools (`ld.lld`, `llvm-ar`, `llvm-nm`, `llvm-objcopy`, `llvm-objdump`) are those of the pi32v2-llvm 23.1.6-2 release.

`tools/build.py` expects the compiler in a folder of its own layout: a `PI32V2_LLVM` file at the top, `pi32v2/bin/clang`, `pi32v2/bin/ld`, `common/bin/objcopy` and `common/bin/objdump`, the C library headers in `pi32v2/include`, and two libraries in `pi32v2/lib/r3`. `tools/make-llvm-toolchain.sh` makes that folder from an LLVM install prefix (with the clang above, the release's linker and tools, and clang's own `lib/clang/23`), the newlib C library headers of JieLi's pi32v2 toolchain (its `pi32v2/include`), and the release's `lib/clang/23/lib/pi32v2/libclang_rt.builtins.a`:

```sh
tools/make-llvm-toolchain.sh ../pi32v2-toolchain /path/to/llvm-prefix /path/to/newlib/include \
  /path/to/pi32v2-llvm-23.1.6-2/lib/clang/23/lib/pi32v2/libclang_rt.builtins.a
```

The tools are short shell wrappers over the LLVM ones (`objdump` adds `--mcpu=r3`, so the core's float instructions are decoded). `libm.a` holds one member, `sqrtf`, compiled from `tools/runtime/sqrtf.c` (its host check over every input is `tools/runtime/test_sqrtf.c`); `libcompiler-rt.a` is a copy of the release's builtins, from which the link takes no member. The headers are declarations only: the firmware links no C library.

See [the build instructions](../BUILD-REPRODUCIBILITY.txt) for the SDK, flags and checksums.
