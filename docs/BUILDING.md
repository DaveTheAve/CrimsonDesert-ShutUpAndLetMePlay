# Building and testing

## Build

Requirements: x64 LLVM `clang-cl` and `lld-link`, plus Python 3.10 or newer.
The build uses its own minimal Windows declarations; no game executable or
Windows SDK is needed to compile the ASI.

On Windows run `build.cmd`. On Linux x86-64 run:

```bash
bash build.sh
python3 tools/verify_binary.py ShutUpAndLetMePlay.asi
```

The output is `ShutUpAndLetMePlay.asi`; intermediates stay in `.build/`.
The approved 2.0.5 release binary was built with LLVM 21.1.5; GitHub-hosted build checks use LLVM 18. Repeat-build comparisons use one fixed toolchain; different LLVM releases are not assumed to produce identical bytes. The Windows batch script
was not executed on Windows in this validation environment.

## Game-file-free checks

With g++ and GNU binutils (`objdump`) installed:

```bash
bash tools/ci.sh
```

This checks the source inventory, builds twice, compares the ASIs, verifies PE
metadata, runs Python/tooling tests (including the instruction-mask audit), compiles native harnesses and checks
the generated archives. It also executes synthetic PE/multi-section scanner tests without game files. It does not execute the game or publish anything.

## Local native execution tests

Use Linux x86-64, g++, Python and your own exact reference executable listed in `tests/reference.json`:

```bash
bash tests/run_tests.sh "/outside/the/source/CrimsonDesert.exe"
```

The script verifies the executable hash before executing isolated reviewed
routines. It never calls the game's entry point. Reference file version:
**1.0.0.2944**, **1.0.0.2949**, **1.0.0.3479**, **1.0.0.3663**, **1.0.0.3850**, or **1.0.0.4014**. The original reference SHA-256 is:

`6d348be9d52f81bd35cf7c55e73a5dbfc96cc8268438387c91f7f62c82381fa7`

Do not supply an unknown/untrusted executable. Keep game binaries and captured
logs outside the source tree. The executable is never included in generated archives.

These tests use explicit fixtures and mocks, not Windows or the complete game.
See `VALIDATION.md` for the exact boundaries, especially sequence completion,
choice rendering, audio and gameplay-event recipients.

## Source layout

`Image.h` handles bounded PE parsing, executable-section discovery, and read-access validation without matching section names. `Behavior.h`, `Resolver.h` and `VerifiedSignatures.h` implement the normal
cutscene path. `Dialogue.h`, `DialogueResolver.h` and `DialogueSignatures.h`
implement interaction-dialogue offers, bounded progression and native choice
boundaries. `Sequencer.h` and `SequencerSignatures.h` add the distinct native
sequence Skip route and its validation.

`ShutUpAndLetMePlay.cpp` owns startup, core and independently enabled optional hooks and callbacks.
`Diagnostics.h` formats copied observations; it does not follow game object
pointers from the reporting worker. `Version.h` supplies the mod version.

The sequence extension uses the existing cinematic/input hooks. It does not
add a sequence-update hook, alter the dialogue-advance routine, or directly
call an arbitrary completion method. The original native input handler owns
actor lookup and the sequence Skip dispatch.

## Local packages

```bash
python3 tools/package_release.py
```

This creates player, source, repository, and Nexus-publishing archives with checksums in `dist/`. It has no upload or publication step. Only the ASI from the player
ZIP goes into the game directory.

## Modern executable regression coverage

The 3479, 3663, 3850 and 4014 references run the scenario list in `tests/modern_scenarios.json` through `updated_compiled_harness.cpp`. Keyguides are initialized by the executable's native binding/cache methods. The modern fixture executes native cutscene input and appearance, dialogue progression, and choice-wait paths; final rendering, voice and actor/quest recipients remain mocks. The two older references use the existing isolation suite.

`New3479Signatures.h`, `New3663Signatures.h` and `New3850Signatures.h` contain reviewed native patterns. Modern cutscene startup validates the native Skip action and its owning function rather than requiring unrelated input-handler branches to remain byte-identical. Shared input-hook validation and the interaction-update resolver are separate. `Resolver.h` derives limited keyguide field shifts only when the matching native setter and reader agree. No fuzzy matching or runtime instruction guessing is used.

The 3663 dialogue-update trampoline copies 16 complete instruction bytes; the 3479, 3850 and 4014 entries use the independently checked 15-byte argument-home prelude. Each registers the appropriate unwind record. Unit tests model register/stack recovery; a real Windows `RtlVirtualUnwind` execution remains outside this Linux suite.

## Maintaining modern signatures

Run `python3 tools/check_signature_masks.py` after editing reviewed modern function patterns. The audit disassembles the stored reference bytes, checks complete external relocation operands, preserves internal branches and fields, and fails on undecodable or ambiguous operands. It never scans or executes the game, generates a runtime patch, or certifies an unknown native routine. New shapes still require native semantic, cross-reference, boundary and unwind review and isolated execution tests.

### Inspect an updated executable without executing it

On Linux x86-64, the maintenance inspector reuses the exact read-only runtime resolvers:

```bash
g++ -std=c++17 -O2 tools/inspect_compatibility.cpp -o .build/inspect_compatibility
.build/inspect_compatibility "/path/to/CrimsonDesert.exe"
```

It prints the cutscene, shared input, NPC and sequence contract statuses, the recovered dialogue record-table offset, and individual modern core-anchor failures if needed. It reads PE headers and sections into bounded non-executable memory and never loads or calls game code. Exit codes: 0 = all routes verified statically, 1 = at least one route unverified, 2 = input rejected. Static verification is not an in-game result; changed ABI or unsafe memory must still fail closed in the mod.

## Maintaining adaptive native contracts

The hooked NPC update retains its full reviewed instruction shape, exact copied prologue and unwind contract. Its complete current-entry method is also checked. Record-table fields are recovered only when the relevant native readers agree. The two explicit scale-one base/index alternatives represent the same effective address, including their REX bits; they are not arbitrary instruction wildcards.

Nonhooked native advancement and completion are identified through this verified caller and its argument setup. Their entry/frame/epilogue contracts, directly consumed context and record fields, and cache relationships remain checked, while unrelated native body insertions may vary. Do not replace these constraints with a version-number bypass or an unchecked function address.

The synthetic sequence and dialogue contract tests run through the real resolver using controlled images. They exercise supported layout movement and rejected disagreement, wrong instructions, invalid bounds, broken links and unwind changes without requiring proprietary game files. The compiled-ASI suite additionally executes selected native routines from authenticated reference executables.
